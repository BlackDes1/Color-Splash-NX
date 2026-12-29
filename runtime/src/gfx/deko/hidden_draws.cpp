// Color draws that cannot show a pixel, left to the GPU to skip. The game draws its scene twice: first the depth of everything,
// then the color with the depth test "less or equal". An object of which the depth pass drew no sample was, everywhere, behind
// what was there already, or outside the picture. Depth only gets nearer after that, so its color draw cannot pass either.
// In Fld_V1_Theater these were 212 of 354 draws and 5.4 of 36 ms.
//
// The depth draw is counted (a sample counter report before and after it), and the color draw of the same object is made on the
// condition that the two differ (conditional rendering). The GPU decides in the same frame: nothing is guessed.
// "The same object" is: the same indices, vertex buffers, viewport, scissor and culling, and every uniform the depth pass's
// vertex shader reads is one the color draw's reads too, from the same address, with the same value.
//
// Reports cost time. Counting all 600 depth draws cost more than it saved, so only the objects are counted that were hidden
// when they were counted last, and every 16th of the others in turn to find new ones. That choice is about speed only.
//
// A few shapes are drawn with the depth function "always" (in the Theater 11 floor tiles of one plane), in the depth pass and once
// more before most of the color draws. They can bring depth farther. The first time they end what was counted before them.
// The same shapes again, all of them, in any order (tiles do not lie on each other), put back what was there when the counting
// began: what hid an object since then is drawn again in the color pass and hides it again.
//
// WWHD_DK_HIDDEN_DRAWS=0 turns it off. 2 checks it: every such color draw is made and counted, and samples of those that would have been skipped
// are logged as lost.
#include "hidden_draws.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

#include "Cafe/HW/Latte/ISA/LatteReg.h"
#include "Cafe/HW/Latte/ISA/RegDefines.h"
#include "Cafe/HW/Latte/LegacyShaderDecompiler/LatteDecompiler.h"
#include "dk.h"
#include "dk_shaders.h"
#include "runtime.h"

using namespace Latte;

namespace gfxdk {
namespace {
constexpr uint32_t kFrames = 4, kReports = 2048;  // a ring longer than the frames the GPU can be behind
constexpr uint32_t kMinCount = 300;               // fewer indices are not worth two reports
constexpr uint32_t kTryEvery = 16;                // of the objects not known as hidden, one in so many is counted
constexpr uint32_t kMaxWaits = 4;                 // the color pass waits once for the depth pass's reports
struct Report { uint64_t value, time; };          // deko3d's DkCounter report
struct Uniform {
    uint32_t address;
    uint32_t value[4];
    bool operator<(const Uniform& o) const { return address < o.address; }
};
constexpr uint32_t kStateRegs[] = {REGADDR::PA_SU_SC_MODE_CNTL, REGADDR::PA_CL_CLIP_CNTL, REGADDR::PA_CL_VPORT_XSCALE,
                                   REGADDR::PA_CL_VPORT_XOFFSET, REGADDR::PA_CL_VPORT_YSCALE, REGADDR::PA_CL_VPORT_YOFFSET,
                                   REGADDR::PA_CL_VPORT_ZSCALE, REGADDR::PA_CL_VPORT_ZOFFSET,
                                   REGADDR::PA_SC_GENERIC_SCISSOR_TL, REGADDR::PA_SC_GENERIC_SCISSOR_BR};
struct Counted {  // a draw of the depth pass
    uint32_t prim, count, indexType, indexAddr, baseVertex, instances;
    uint32_t state[std::size(kStateRegs)];
    uint32_t streams[8], strides[8], streamCount;
    uint32_t firstUniform, uniformCount;  // in g_uniforms
    uint32_t slot;                        // its reports: slot and slot + 1
};
DkMemBlock g_block = nullptr;
uint64_t g_frame = ~0ull;
uint32_t g_next = 0;  // the next free report of this frame
std::vector<Counted> g_counted;
std::vector<Uniform> g_uniforms;
std::unordered_multimap<uint32_t, uint32_t> g_byIndices;  // index address -> g_counted
const Surface* g_depth = nullptr;  // the depth buffer they were drawn into, and its state after the last draw that only
uint64_t g_seq = 0;                // brought depth nearer: another state means something else was written
bool g_counting = false, g_asking = false, g_unread = false;
uint32_t g_chain = ~0u;  // the last counted draw: the next one can share its report
uint32_t g_waits = 0;
struct Asked { uint32_t slot, check; };  // the condition's reports; check mode: those around the color draw
std::vector<Asked> g_asked[kFrames];
struct Tried { uint32_t slot; uint64_t object; };
std::vector<Tried> g_tried[kFrames];  // what was counted, to learn from
std::unordered_set<uint64_t> g_hidden;                   // the objects without a sample when they were counted last
std::unordered_map<uint64_t, uint32_t> g_seen;           // this frame: how often an object's mesh was in the depth pass
uint32_t g_ordinal = 0;                                  // depth draws worth a count so far
struct Always {
    std::vector<uint32_t> mesh;     // and the state; empty: equal to no other
    std::vector<Uniform> uniforms;  // the values place it (the second time from another address)
    bool again;
};
std::vector<Always> g_always;  // the "always" shapes since the depth buffer's clear, and how many of them were drawn again
size_t g_again = 0;
uint32_t g_check = 0;
struct { uint64_t frames, counted, asked, skipped, registers, blocks, waits, lost; } g_stats;

int mode() {
    static const int m = [] {
        const char* e = getenv("WWHD_DK_HIDDEN_DRAWS");
        return e && *e ? atoi(e) : 1;
    }();
    return m;
}
uint32_t frame_slot() { return uint32_t(g_frame % kFrames) * kReports; }
DkGpuAddr report(uint32_t slot) { return dkMemBlockGetGpuAddr(g_block) + (frame_slot() + slot) * sizeof(Report); }

void forget() {
    g_counted.clear();
    g_uniforms.clear();
    g_byIndices.clear();
    g_chain = ~0u;
}
void new_frame() {
    g_frame = R.frame;
    g_next = 0;
    g_waits = 0;
    g_ordinal = 0;
    g_seen.clear();
    g_always.clear();
    g_again = 0;
    g_depth = nullptr;
    forget();
    if (!g_block) {
        DkMemBlockMaker m;
        dkMemBlockMakerDefaults(&m, R.device, kFrames * kReports * sizeof(Report));
        m.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
        g_block = dkMemBlockCreate(&m);
        memset(dkMemBlockGetCpuAddr(g_block), 0, kFrames * kReports * sizeof(Report));
        LOG("[dk] hidden draws: %s (WWHD_DK_HIDDEN_DRAWS=%d)", mode() == 2 ? "all drawn and checked" : "skipped by the GPU", mode());
    }
    // what became of the draws of kFrames ago
    const auto* r = static_cast<const volatile Report*>(dkMemBlockGetCpuAddr(g_block)) + frame_slot();
    std::vector<Asked>& asked = g_asked[g_frame % kFrames];
    for (const Asked& a : asked)
        if (r[a.slot].value == r[a.slot + 1].value) {
            g_stats.skipped++;
            if (a.check) g_stats.lost += r[a.check + 1].value - r[a.check].value;
        }
    asked.clear();
    std::vector<Tried>& tried = g_tried[g_frame % kFrames];
    for (const Tried& t : tried)
        if (r[t.slot].value == r[t.slot + 1].value) g_hidden.insert(t.object);
        else g_hidden.erase(t.object);
    tried.clear();
    if (g_hidden.size() > 4096) g_hidden.clear();  // (maps left long ago)
    if (++g_stats.frames >= 150) {
        const double n = double(g_stats.frames);
        LOG("[dk] hidden draws per frame: %.0f depth draws counted, %.0f color draws made on condition, %.0f of them hidden; "
            "depth draws not counted: %.0f registers, %.0f uniform blocks; %.1f waits; %llu samples lost (check mode)", double(g_stats.counted) / n,
            double(g_stats.asked) / n, double(g_stats.skipped) / n, double(g_stats.registers) / n,
            double(g_stats.blocks) / n, double(g_stats.waits) / n, (unsigned long long)g_stats.lost);
        g_stats = {};
    }
}
LATTE_DB_DEPTH_CONTROL depth_control(const uint32_t* regs) {
    LATTE_DB_DEPTH_CONTROL dc;
    memcpy((void*)&dc, regs + REGADDR::DB_DEPTH_CONTROL, 4);
    return dc;
}
bool nearer(uint32_t func) { return func == 1 || func == 2 || func == 3; }  // less, equal, less or equal

// the uniforms a vertex shader reads one by one, by address; false: it reads others as well
bool uniforms_of(const HiddenDraw& d, std::vector<Uniform>& out, bool all) {
    const auto* dec = d.vs->dec;
    if (!dec) return false;
    if (all && !dec->list_remappedUniformEntries_register.empty()) return g_stats.registers++, false;
    if (all && d.vs->uboCount) return g_stats.blocks++, false;
    for (const auto& g : dec->list_remappedUniformEntries_bufferGroups) {
        const uint32_t base = d.regs[mmSQ_VTX_UNIFORM_BLOCK_START + g.kcacheBankIdOffset / 4];
        if (!base) return false;
        for (const auto& e : g.entries) {
            Uniform u{base + e.indexOffset, {}};
            memcpy(u.value, ppc_ptr(u.address), 16);
            out.push_back(u);
        }
    }
    return true;
}
// the bytes at address belong to a uniform block the shader reads as a whole
bool in_blocks(const HiddenDraw& d, uint32_t address) {
    for (uint32_t i = 0; i < d.vs->uboCount; i++) {
        const uint32_t* block = d.regs + mmSQ_VTX_UNIFORM_BLOCK_START + d.vs->uboList[i] * 7;
        if (block[0] && address >= block[0] && address + 16 <= block[0] + block[1] + 1) return true;
    }
    return false;
}

bool count_draw(const HiddenDraw& d) {
    const auto dc = depth_control(d.regs);
    if (!dc.get_Z_ENABLE() || !dc.get_Z_WRITE_ENABLE() || !nearer(uint32_t(dc.get_Z_FUNC())) || uint32_t(dc.get_Z_FUNC()) == 2)
        return false;
    // no sample can also mean the stencil test: only one that always passes
    if (dc.get_STENCIL_ENABLE() && (uint32_t(dc.get_STENCIL_FUNC_F()) != 7 ||
                                    (dc.get_BACK_STENCIL_ENABLE() && uint32_t(dc.get_STENCIL_FUNC_B()) != 7)))
        return false;
    LATTE_PA_SU_SC_MODE_CNTL pm;
    memcpy((void*)&pm, d.regs + REGADDR::PA_SU_SC_MODE_CNTL, 4);
    if (pm.get_OFFSET_FRONT_ENABLED() || g_next + 2 > kReports) return false;
    const uint64_t mesh = (uint64_t(d.indexAddr) << 32 | d.streams[0]) * 0x9E3779B97F4A7C15ull ^ (uint64_t(d.count) << 32 | d.baseVertex);
    const uint64_t object = mesh + g_seen[mesh]++;
    if (!g_hidden.count(object) && (g_ordinal++ + g_frame) % kTryEvery) return false;
    if (g_depth != d.depth || g_seq != d.depth->depthSeq) {
        forget();
        g_always.clear();
        g_again = 0;
        g_depth = d.depth;
        g_seq = d.depth->depthSeq;
    }
    if (g_again) return false;
    Counted c{d.prim, d.count, d.indexType, d.indexAddr, d.baseVertex, d.instances, {}, {}, {}, d.streamCount, 0, 0, 0};
    c.firstUniform = uint32_t(g_uniforms.size());
    if (!uniforms_of(d, g_uniforms, true)) {
        g_uniforms.resize(c.firstUniform);
        return false;
    }
    c.uniformCount = uint32_t(g_uniforms.size()) - c.firstUniform;
    for (size_t i = 0; i < std::size(kStateRegs); i++) c.state[i] = d.regs[kStateRegs[i]];
    memcpy(c.streams, d.streams, sizeof c.streams);
    memcpy(c.strides, d.strides, sizeof c.strides);
    if (g_chain == ~0u || g_chain + 1 != d.drawIndex) dkCmdBufReportCounter(R.cmd, DkCounter_SamplesPassed, report(g_next++));
    c.slot = g_next - 1;
    g_byIndices.emplace(d.indexAddr, uint32_t(g_counted.size()));
    g_counted.push_back(c);
    g_chain = d.drawIndex;
    g_tried[g_frame % kFrames].push_back({c.slot, object});
    g_stats.counted++;
    return true;
}

const Counted* counted_before(const HiddenDraw& d) {
    if (g_depth != d.depth || g_seq != d.depth->depthSeq || g_again) return nullptr;
    const auto [first, last] = g_byIndices.equal_range(d.indexAddr);
    static std::vector<Uniform> mine;
    bool read = false;
    for (auto it = first; it != last; ++it) {
        const Counted& c = g_counted[it->second];
        if (c.prim != d.prim || c.count != d.count || c.indexType != d.indexType || c.baseVertex != d.baseVertex ||
            c.instances != d.instances)
            continue;
        bool same = true;
        for (size_t i = 0; same && i < std::size(kStateRegs); i++) same = c.state[i] == d.regs[kStateRegs[i]];
        for (uint32_t i = 0; same && i < c.streamCount; i++) {
            bool found = false;
            for (uint32_t k = 0; !found && k < d.streamCount; k++)
                found = d.streams[k] == c.streams[i] && d.strides[k] == c.strides[i];
            same = found;
        }
        if (!same) continue;
        if (!read) {
            mine.clear();
            if (!uniforms_of(d, mine, false)) return nullptr;
            std::sort(mine.begin(), mine.end());
            read = true;
        }
        for (uint32_t i = 0; same && i < c.uniformCount; i++) {
            const Uniform& u = g_uniforms[c.firstUniform + i];
            const auto at = std::lower_bound(mine.begin(), mine.end(), u);
            same = (at != mine.end() && at->address == u.address) || in_blocks(d, u.address);
            same = same && !memcmp(ppc_ptr(u.address), u.value, 16);
        }
        if (same) return &c;
    }
    return nullptr;
}

bool ask(const HiddenDraw& d) {
    const auto dc = depth_control(d.regs);
    if (!dc.get_Z_ENABLE() || !nearer(uint32_t(dc.get_Z_FUNC()))) return false;
    // a hidden draw can still change the stencil buffer, unless a failed test keeps it
    if (dc.get_STENCIL_ENABLE() &&
        (uint32_t(dc.get_STENCIL_FAIL_F()) || uint32_t(dc.get_STENCIL_ZFAIL_F()) ||
         (dc.get_BACK_STENCIL_ENABLE() && (uint32_t(dc.get_STENCIL_FAIL_B()) || uint32_t(dc.get_STENCIL_ZFAIL_B())))))
        return false;
    const Counted* c = counted_before(d);
    if (!c) return false;
    if (g_unread) {  // the reports are in memory once the depth pass is done
        if (g_waits >= kMaxWaits) return false;
        g_waits++;
        g_stats.waits++;
        dkCmdBufBarrier(R.cmd, DkBarrier_Primitives, 0);
        g_unread = false;
    }
    if (mode() == 2) {
        if (g_next + 2 > kReports) return false;
        g_check = g_next;
        g_next += 2;
        g_chain = ~0u;
        dkCmdBufReportCounter(R.cmd, DkCounter_SamplesPassed, report(g_check));
    } else
        dkCmdBufSetRenderCondition(R.cmd, report(c->slot));
    g_asked[g_frame % kFrames].push_back({c->slot, g_check});
    g_stats.asked++;
    return true;
}
}  // namespace

bool hidden_draws_on() { return mode() != 0; }
bool hidden_draw_begin(const HiddenDraw& d) {
    if (g_frame != R.frame) new_frame();
    if (!d.indexAddr || d.count < kMinCount || d.streamCount > 8) return false;
    g_counting = d.depthOnly && count_draw(d);
    g_asking = !d.depthOnly && !g_counted.empty() && ask(d);
    return g_counting || g_asking;
}
void hidden_draw_end() {
    if (g_counting) {
        dkCmdBufReportCounter(R.cmd, DkCounter_SamplesPassed, report(g_next++));
        g_unread = true;
    }
    if (g_asking && g_check) dkCmdBufReportCounter(R.cmd, DkCounter_SamplesPassed, report(g_check + 1));
    else if (g_asking) dkCmdBufSetRenderCondition(R.cmd, DK_GPU_ADDR_INVALID);
    g_check = 0;
    g_counting = g_asking = false;
}
void hidden_depth_written(const HiddenDraw& d, uint64_t seqBefore) {
    const auto dc = depth_control(d.regs);
    const bool writes = dc.get_Z_ENABLE() && dc.get_Z_WRITE_ENABLE();
    if (!writes || nearer(uint32_t(dc.get_Z_FUNC()))) {
        if (d.depth == g_depth && g_seq == seqBefore) g_seq = d.depth->depthSeq;
        return;
    }
    // a shape that can bring depth farther: what it is
    Always shape{{d.prim, d.count, d.indexType, d.indexAddr, d.baseVertex, d.instances, uint32_t(dc.get_Z_FUNC())}, {}, false};
    if (d.streamCount) shape.mesh.insert(shape.mesh.end(), {d.streams[0], d.strides[0]});  // (the positions)
    for (uint32_t reg : kStateRegs) shape.mesh.push_back(d.regs[reg]);
    const bool whole = d.streamCount <= 8 && uniforms_of(d, shape.uniforms, true);  // all it reads is known
    if (!whole) shape.uniforms.clear();
    const bool known = whole || (d.streamCount <= 8 && uniforms_of(d, shape.uniforms, false));
    if (d.depth != g_depth || g_seq != seqBefore) {  // the first draw that counts in this depth buffer
        g_always.clear();
        g_again = 0;
    } else if (known) {
        for (Always& a : g_always) {
            if (a.again || a.mesh != shape.mesh) continue;
            const bool same = std::all_of(a.uniforms.begin(), a.uniforms.end(), [&](const Uniform& u) {
                return std::any_of(shape.uniforms.begin(), shape.uniforms.end(),
                                   [&](const Uniform& v) { return !memcmp(u.value, v.value, 16); });
            });
            if (!same) continue;
            a.again = true;
            if (++g_again == g_always.size()) {  // all again
                g_again = 0;
                for (Always& b : g_always) b.again = false;
            }
            g_seq = d.depth->depthSeq;
            return;
        }
    }
    if (g_again) g_always.clear();  // others than before
    g_again = 0;
    forget();
    if (!whole || !d.depthOnly) shape.mesh.clear();  // (with holes: the next one may have others)
    g_always.push_back(std::move(shape));
    g_depth = d.depth;
    g_seq = d.depth->depthSeq;
}
}  // namespace gfxdk
