// snduser2.rpl's aux effects ("Exp" API) as far as this game uses them: the reverb of its caves, halls and houses, and a
// chorus. The guest's structs hold the parameters (the offsets are where the game's nw::snd classes write them, 026EE928 and
// 026EDD9C); the delay lines are the host's, so the game has to give no memory for them. AXFXReverbStd and AXFXDelay were
// never called in any run and stay unimplemented.
#include "../runtime.h"

#include <mutex>
#include <unordered_map>

#include "axfx_dsp.h"

namespace {
constexpr int kFrame = 96;  // samples of an AX frame at 32 kHz (ax.cpp)
std::mutex g_lock;          // set up by the game's threads, run by the AX frame
std::unordered_map<uint32_t, axfx::Reverb> g_reverbs;
std::unordered_map<uint32_t, axfx::Chorus> g_choruses;
uint32_t g_alloc = 0, g_free = 0;

axfx::ReverbParams reverb_params(uint32_t s) {
    axfx::ReverbParams p;
    p.earlyMode = ld32(s + 0x110);
    p.preDelay = float(ldf32(s + 0x118));
    p.fusedMode = ld32(s + 0x11C);
    p.fusedTime = float(ldf32(s + 0x120));
    p.coloration = float(ldf32(s + 0x124));
    p.damping = float(ldf32(s + 0x128));
    p.crosstalk = float(ldf32(s + 0x12C));
    p.earlyGain = float(ldf32(s + 0x130));
    p.fusedGain = float(ldf32(s + 0x134));
    p.outGain = float(ldf32(s + 0x140));
    return p;
}
axfx::ChorusParams chorus_params(uint32_t s) {
    axfx::ChorusParams p;
    p.delayMs = float(ldf32(s + 0x80));
    p.depth = float(ldf32(s + 0x84));
    p.rate = float(ldf32(s + 0x88));
    p.feedback = float(ldf32(s + 0x8C));
    p.outGain = float(ldf32(s + 0x98));
    return p;
}

void start_reverb(Cpu* c) {  // Init and Settings: the lengths may be others
    const axfx::ReverbParams p = reverb_params(arg(c, 0));
    LOG("[axfx] reverb %08X: early %u, room %u, pre-delay %.3f s, time %.2f s, coloration %.2f, damping %.2f, crosstalk %.2f, "
        "gains early %.2f fused %.2f out %.2f", arg(c, 0), p.earlyMode, p.fusedMode, p.preDelay, p.fusedTime, p.coloration,
        p.damping, p.crosstalk, p.earlyGain, p.fusedGain, p.outGain);
    axfx::Reverb fresh;
    fresh.init(p);
    std::lock_guard<std::mutex> l(g_lock);
    g_reverbs[arg(c, 0)] = std::move(fresh);
    ret(c, 1);
}
void start_chorus(Cpu* c) {
    axfx::Chorus fresh;
    fresh.init(chorus_params(arg(c, 0)));
    std::lock_guard<std::mutex> l(g_lock);
    g_choruses[arg(c, 0)] = std::move(fresh);
    ret(c, 1);
}

// (three pointers to big-endian s32 samples, the effect's struct): the samples become the effect's
template <class E> void run(Cpu* c, std::unordered_map<uint32_t, E>& all) {
    std::lock_guard<std::mutex> l(g_lock);
    const auto it = all.find(arg(c, 1));
    if (it == all.end()) return;  // after a save state
    float buf[axfx::kChannels][kFrame], *io[axfx::kChannels];
    uint32_t guest[axfx::kChannels];
    for (int ch = 0; ch < axfx::kChannels; ch++) {
        guest[ch] = ld32(arg(c, 0) + 4 * ch);
        io[ch] = buf[ch];
        for (int i = 0; i < kFrame; i++) buf[ch][i] = guest[ch] ? float(int32_t(ld32(guest[ch] + 4 * i))) : 0.0f;
    }
    it->second.run(io, kFrame);
    for (int ch = 0; ch < axfx::kChannels; ch++)
        if (guest[ch])
            for (int i = 0; i < kFrame; i++) st32(guest[ch] + 4 * i, uint32_t(int32_t(std::clamp(buf[ch][i], -8388608.0f, 8388607.0f))));
}
}  // namespace

HLE(snduser2, AXFXSetHooks) { g_alloc = arg(c, 0); g_free = arg(c, 1); }
HLE(snduser2, AXFXGetHooks) { st32(arg(c, 0), g_alloc); st32(arg(c, 1), g_free); }

HLE(snduser2, AXFXReverbHiExpGetMemSize) { ret(c, 0); }
HLE(snduser2, AXFXReverbHiExpInit) { start_reverb(c); }
HLE(snduser2, AXFXReverbHiExpSettings) { start_reverb(c); }
HLE(snduser2, AXFXReverbHiExpSettingsUpdate) {
    std::lock_guard<std::mutex> l(g_lock);
    if (const auto it = g_reverbs.find(arg(c, 0)); it != g_reverbs.end()) it->second.set(reverb_params(arg(c, 0)));
    ret(c, 1);
}
HLE(snduser2, AXFXReverbHiExpShutdown) { std::lock_guard<std::mutex> l(g_lock); g_reverbs.erase(arg(c, 0)); }
HLE(snduser2, AXFXReverbHiExpCallback) { run(c, g_reverbs); }

HLE(snduser2, AXFXChorusExpGetMemSize) { ret(c, 0); }
HLE(snduser2, AXFXChorusExpInit) { start_chorus(c); }
HLE(snduser2, AXFXChorusExpSettingsUpdate) {
    std::lock_guard<std::mutex> l(g_lock);
    if (const auto it = g_choruses.find(arg(c, 0)); it != g_choruses.end()) it->second.set(chorus_params(arg(c, 0)));
    ret(c, 1);
}
HLE(snduser2, AXFXChorusExpShutdown) { std::lock_guard<std::mutex> l(g_lock); g_choruses.erase(arg(c, 0)); }
HLE(snduser2, AXFXChorusExpCallback) { run(c, g_choruses); }
