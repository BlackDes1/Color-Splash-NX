// the echo's parameters do what they say (runtime/src/hle/axfx_dsp.h)
#include <cassert>
#include <cstdio>

#include "../src/hle/axfx_dsp.h"

static std::vector<float> answer(axfx::Reverb& r, float seconds, int from = 0) {  // to one loud sample on channel `from`
    std::vector<float> left;
    for (int f = 0; f < int(seconds * 32000 / 96); f++) {
        float b[3][96] = {}, *io[3] = {b[0], b[1], b[2]};
        if (!f) b[from][0] = 1e6f;
        r.run(io, 96);
        left.insert(left.end(), b[0], b[0] + 96);
    }
    return left;
}
static double energy(const std::vector<float>& v, float a, float b) {
    double e = 0;
    for (size_t i = size_t(a * 32000); i < size_t(b * 32000) && i < v.size(); i++) { assert(std::isfinite(v[i])); e += double(v[i]) * v[i]; }
    return e;
}
int main() {
    for (float time : {0.5f, 1.5f, 3.0f})
        for (uint32_t room = 0; room < 7; room++) {
            axfx::ReverbParams p;
            p.fusedTime = time; p.fusedMode = room;
            axfx::Reverb r; r.init(p);
            const auto v = answer(r, time * 1.3f + 0.3f);
            const double db = 10 * std::log10(energy(v, 0.2f, 0.4f) / energy(v, 0.2f + time / 2, 0.4f + time / 2));
            printf("time %.1f room %u: %.1f dB in half of it\n", time, room, db);
            assert(db > 24 && db < 36);  // 30 dB in half the time: 60 in all of it
        }
    axfx::ReverbParams p;
    p.fusedGain = 0; p.earlyGain = 1; p.earlyMode = 3;
    axfx::Reverb r; r.init(p);
    auto v = answer(r, 0.2f);
    assert(energy(v, 0, 0.0199f) == 0 && energy(v, 0.0199f, 0.021f) > 0);  // the first reflection after 20 ms
    p = {}; p.preDelay = 0.1f; r.init(p); v = answer(r, 0.4f);
    assert(energy(v, 0, 0.1f) == 0 && energy(v, 0.1f, 0.3f) > 0);
    p = {}; r.init(p); assert(energy(answer(r, 0.5f, 1), 0, 0.5f) == 0);  // no crosstalk: left stays quiet
    p.crosstalk = 1; r.init(p); assert(energy(answer(r, 0.5f, 1), 0, 0.5f) > 0);
    p = {}; p.coloration = p.damping = 1; p.fusedTime = 0.2f; r.init(p); v = answer(r, 20);
    assert(energy(v, 19, 20) == 0);  // the tail ends
    v = answer(r, 0.5f);  // after the silence a new sound is heard again
    assert(energy(v, 0, 0.5f) > 0);
    axfx::Chorus c; axfx::ChorusParams q; q.delayMs = 50; q.depth = 1; q.feedback = 1; q.rate = 2; c.init(q);
    for (int f = 0; f < 4000; f++) {
        float b[3][96], *io[3] = {b[0], b[1], b[2]};
        for (auto& x : b) for (float& s : x) s = 30000;
        c.run(io, 96);
        for (auto& x : b) for (float s : x) assert(std::isfinite(s) && std::fabs(s) < 30000 * 21);
    }
    puts("axfx: passed");
}
