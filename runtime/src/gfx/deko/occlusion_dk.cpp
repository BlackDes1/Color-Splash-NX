// Color Splash's occlusion queries (GX2QueryBegin / End around one draw): two sample counter reports per query in a
// CPU-visible block, answered once the GPU finished the frame. The game polls GX2QueryGetOcclusionResult until then.
#include "../../pmcs_query.h"
#include "dk.h"
#include "runtime.h"

namespace gfxdk {
namespace {
struct Report { uint64_t value, time; };  // deko3d's DkCounter report: 16 bytes
struct Query { uint32_t address = 0; uint64_t frame = 0; bool inFlight = false; float scale = 1; };
constexpr uint32_t kQueries = 128;
constexpr uint64_t kNotYet = ~0ull;
Query g_queries[kQueries];
DkMemBlock g_block = nullptr;
int g_open = -1;

DkGpuAddr report(int i, int end) { return dkMemBlockGetGpuAddr(g_block) + (i * 2 + end) * sizeof(Report); }

void answer_done() {
    const auto* r = static_cast<const volatile Report*>(dkMemBlockGetCpuAddr(g_block));
    std::lock_guard lock(pmcs::queryLock);
    for (uint32_t i = 0; i < kQueries; i++) {
        Query& q = g_queries[i];
        if (!q.inFlight || q.frame > R.frame || !frame_done(q.frame)) continue;
        // The emulator writes the reports some time after the frame's fence: the begin of this query with the end of an
        // older one is a negative count, which the game took for a sun as bright as 2^64 samples (a white sky).
        if (r[i * 2].value == kNotYet || r[i * 2 + 1].value == kNotYet) continue;
        q.inFlight = false;
        // the game makes the sun as bright as this count: in the Wii U's pixels, at any internal resolution
        const uint64_t n = uint64_t(double(r[i * 2 + 1].value - r[i * 2].value) / (double(q.scale) * q.scale) + 0.5);
        pmcs::samples[q.address] = n;
        static int logged = 0;
        if (logged < 10 || (n > 1u << 24 && logged < 60)) {  // an impossible count is always worth a line
            logged++;
            LOG("[dk] occlusion query %08X: %llu samples (%llX..%llX, frame %llu)", q.address, (unsigned long long)n,
                (unsigned long long)r[i * 2].value, (unsigned long long)r[i * 2 + 1].value, (unsigned long long)q.frame);
        }
    }
}
}  // namespace

void occlusion_frame() {
    if (g_block) answer_done();
}

void occlusion_begin(uint32_t address, float scale) {
    if (!g_block) {
        DkMemBlockMaker m;
        dkMemBlockMakerDefaults(&m, R.device, DK_MEMBLOCK_ALIGNMENT);
        m.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuUncached;
        g_block = dkMemBlockCreate(&m);
        if (!g_block) return;
    }
    g_open = -1;
    for (uint32_t i = 0; i < kQueries && g_open < 0; i++)
        if (!g_queries[i].inFlight) g_open = int(i);
    if (g_open < 0) return;  // no answer: the game asks again with its next query
    g_queries[g_open] = {address, R.frame + 1, true, scale};  // the frame being recorded; R.frame is the last ended one
    auto* r = static_cast<volatile Report*>(dkMemBlockGetCpuAddr(g_block)) + g_open * 2;
    r[0].value = r[1].value = kNotYet;
    dkCmdBufReportCounter(R.cmd, DkCounter_SamplesPassed, report(g_open, 0));
}

void occlusion_end() {
    if (g_open >= 0) dkCmdBufReportCounter(R.cmd, DkCounter_SamplesPassed, report(g_open, 1));
    g_open = -1;
}
}  // namespace gfxdk
