#pragma once
// The two effects of snduser2.rpl this game starts: ReverbHi and Chorus, on 3 channels (left, right, surround) of 32 kHz
// samples. Own code: the parameters and their meaning are the game's, the delay lengths and the inner gains are not
// known from a reference and were chosen here, so a tail is close to the Wii U's but not the same sample for sample.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace axfx {
constexpr float kRate = 32000.0f;
constexpr int kChannels = 3;

struct Line {  // a delay line: tap(n) is the sample put n samples ago
    std::vector<float> d;
    size_t pos = 0;
    void size(size_t n) { d.assign(std::max<size_t>(n, 1), 0.0f); pos = 0; }
    float tap(size_t n) const {
        n = std::clamp<size_t>(n, 1, d.size());
        return d[pos >= n ? pos - n : pos + d.size() - n];
    }
    float oldest() const { return d[pos]; }
    void put(float v) {
        d[pos] = std::fabs(v) < 1e-6f ? 0.0f : v;  // a fading tail ends in zeros, not in denormals (slow) or NaN
        if (!(std::fabs(v) < 1e9f)) d[pos] = 0.0f;
        if (++pos == d.size()) pos = 0;
    }
};

struct ReverbParams {
    uint32_t earlyMode = 0;  // 0 to 7: first reflection after 5 to 40 ms
    float preDelay = 0;      // s
    uint32_t fusedMode = 0;  // 0 the old AXFX size, 1 to 6 rooms from large to small
    float fusedTime = 1;     // s until the tail is 60 dB down
    float coloration = 0.5f, damping = 0.5f, crosstalk = 0, earlyGain = 0, fusedGain = 1, outGain = 1;
};

class Reverb {
public:
    // delay lines for these lengths; the tail starts again
    void init(const ReverbParams& p) {
        static constexpr int kComb[3] = {1789, 1999, 2333}, kAll[2] = {433, 149}, kAllLast[kChannels] = {47, 73, 67};
        static constexpr float kRoom[7] = {1.0f, 1.25f, 1.1f, 0.9f, 0.75f, 0.6f, 0.45f};
        const float room = kRoom[std::min(p.fusedMode, 6u)];
        for (int c = 0; c < kChannels; c++) {
            Channel& s = ch[c];
            s = Channel{};
            s.pre.size(size_t(std::clamp(p.preDelay, 0.0f, 2.0f) * kRate) + 1);
            s.early.size(size_t(0.040f * kRate * 1.6f) + 1);
            for (int i = 0; i < 3; i++) s.comb[i].size(size_t(kComb[i] * room));
            for (int i = 0; i < 2; i++) s.all[i].size(size_t(kAll[i] * room));
            s.all[2].size(kAllLast[c]);
        }
        quiet = 0;
        set(p);
    }
    // gains only: what sounds goes on
    void set(const ReverbParams& p) {
        prm = p;
        prm.coloration = std::clamp(p.coloration, 0.0f, 0.95f);
        prm.crosstalk = std::clamp(p.crosstalk, 0.0f, 1.0f);
        lowpass = 0.05f + 0.8f * std::clamp(p.damping, 0.0f, 1.0f);
        const float time = std::max(p.fusedTime, 0.01f);
        for (int i = 0; i < 3; i++) combGain[i] = std::pow(10.0f, -3.0f * float(ch[0].comb[i].d.size()) / (kRate * time));
        const size_t first = size_t(0.005f * kRate) * (std::min(p.earlyMode, 7u) + 1);
        early[0] = first; early[1] = first * 5 / 4; early[2] = first * 8 / 5;
    }
    void run(float* const io[kChannels], int n) {
        bool sound = false;
        for (int c = 0; c < kChannels; c++)
            for (int i = 0; i < n; i++) sound |= io[c][i] != 0;
        if (sound) quiet = 0;
        else if (quiet > kQuiet) return;  // nothing to hear and nothing coming: silence stays silence, without the work
        float peak = 0;
        for (int i = 0; i < n; i++) {
            float out[kChannels];
            for (int c = 0; c < kChannels; c++) {
                Channel& s = ch[c];
                const float in = io[c][i];
                s.early.put(in);
                const float e = 0.6f * s.early.tap(early[0]) - 0.45f * s.early.tap(early[1]) + 0.3f * s.early.tap(early[2]);
                s.pre.put(in);
                const float x = s.pre.oldest();
                float v = 0;
                for (int k = 0; k < 3; k++) {
                    const float y = s.comb[k].oldest();
                    s.comb[k].put(x + combGain[k] * y);
                    v += y;
                }
                v = allpass(s.all[1], allpass(s.all[0], v * (1.0f / 3)));
                s.low = v + lowpass * (s.low - v);
                if (std::fabs(s.low) < 1e-6f) s.low = 0;
                out[c] = prm.outGain * (prm.earlyGain * e + prm.fusedGain * allpass(s.all[2], s.low));
            }
            const float side = 0.5f * prm.crosstalk;  // 1: left and right get the same
            io[0][i] = (1 - side) * out[0] + side * out[1];
            io[1][i] = (1 - side) * out[1] + side * out[0];
            io[2][i] = out[2];
            peak = std::max({peak, std::fabs(out[0]), std::fabs(out[1]), std::fabs(out[2])});
        }
        quiet = sound || peak >= 0.5f ? 0 : quiet + n;
    }

private:
    static constexpr int kQuiet = int(kRate) * 5 / 2;  // longer than the longest pre-delay
    int quiet = 0;
    struct Channel { Line early, pre, comb[3], all[3]; float low = 0; } ch[kChannels];
    ReverbParams prm;
    float combGain[3] = {}, lowpass = 0;
    size_t early[3] = {1, 1, 1};
    float allpass(Line& l, float in) {
        const float old = l.oldest(), v = in + prm.coloration * old;
        l.put(v);
        return old - prm.coloration * v;
    }
};

struct ChorusParams {
    float delayMs = 10, depth = 0.5f, rate = 1, feedback = 0, outGain = 1;  // 0.1 to 50 ms, 0 to 1, 0.1 to 2 Hz, 0 to 1
};

class Chorus {
public:
    void init(const ChorusParams& p) {
        for (Line& l : line) l.size(size_t(0.1f * kRate) + 3);
        phase = 0;
        set(p);
    }
    void set(const ChorusParams& p) { prm = p; }
    void run(float* const io[kChannels], int n) {
        const float base = std::clamp(prm.delayMs, 0.1f, 50.0f) * 0.001f * kRate, feedback = std::clamp(prm.feedback, 0.0f, 0.95f);
        const float swing = base * std::clamp(prm.depth, 0.0f, 1.0f), step = std::clamp(prm.rate, 0.1f, 2.0f) / kRate;
        for (int i = 0; i < n; i++) {
            const float at = std::max(base + swing * std::sin(phase * 6.2831853f), 1.0f);
            const size_t whole = size_t(at);
            const float part = at - float(whole);
            for (int c = 0; c < kChannels; c++) {
                const float v = line[c].tap(whole) * (1 - part) + line[c].tap(whole + 1) * part;
                line[c].put(io[c][i] + feedback * v);
                io[c][i] = prm.outGain * v;
            }
            phase += step;
            if (phase >= 1) phase -= 1;
        }
    }

private:
    Line line[kChannels];
    ChorusParams prm;
    float phase = 0;
};
}  // namespace axfx
