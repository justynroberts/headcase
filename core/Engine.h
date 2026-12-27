// MIT License - Copyright (c) fintonlabs.com
// The Headcase engine: splits a stereo signal into up to four sources and places each one around
// (or inside) a listener's head. No JUCE, no allocation after prepare().
//
// Per source:  bands -> tone cues (front/back/up) -> two emitters -> per-ear delay + head shadow
//                                                 \-> six wall reflections -> late room
//                    \-> inside the skull: mono, dull, small delay between the ears
#pragma once
#include "Motion.h"
#include <vector>

namespace headcase {

constexpr int kSources = 4;
constexpr int kBlock = 32;               // control rate, samples
constexpr float kSoundSpeed = 343.0f;
constexpr float kSplits[3] = { 200.0f, 1200.0f, 5000.0f };

enum Split { Whole, TwoWay, FourWay, kNumSplits };
inline int sourcesIn(Split s) { return s == Whole ? 1 : s == TwoWay ? 2 : 4; }

struct SourceSettings {
    Vec3 base { 0, 0.7f, 0 };
    float gain = 1, width = 0.35f, amount = 1;
    Motion motion = Still;
    double cyclesPerBeat = 1.0 / 16.0;
};

struct Settings {
    Split split = Whole;
    std::array<SourceSettings, kSources> source;
    float room = 0.25f, size = 0.4f, skull = 0.5f, doppler = 0.3f;
    float bassHz = 110, mix = 1, output = 1;
    double bpm = 120, beat = 0;
    bool playing = false;                // when false the motion free-runs at bpm
};

// ---- building blocks -----------------------------------------------------------------------
struct Ramp {                            // linear across one control block
    float v = 0, step = 0;
    void to(float target, int n) { step = (target - v) / (float)n; }
    void snap(float x) { v = x; step = 0; }
    float next() { return v += step; }
};

struct Svf {                             // Cytomic trapezoidal SVF: safe to retune while running
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0, s1 = 0, s2 = 0;
    void coef(float gg, float kk) { g = gg; k = kk; a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    static float warp(float hz, float sr) { return std::tan(kPi * std::min(hz, sr * 0.45f) / sr); }
    void low(float hz, float q, float sr)  { coef(warp(hz, sr), 1 / q); m0 = 0; m1 = 0; m2 = 1; }
    void high(float hz, float q, float sr) { coef(warp(hz, sr), 1 / q); m0 = 1; m1 = -k; m2 = -1; }
    void bell(float hz, float q, float db, float sr) {
        const float A = std::pow(10.0f, db / 40); coef(warp(hz, sr), 1 / (q * A)); m0 = 1; m1 = k * (A * A - 1); m2 = 0;
    }
    void shelfUp(float hz, float db, float sr) {
        const float A = std::pow(10.0f, db / 40); coef(warp(hz, sr) * std::sqrt(A), 1.41421f);
        m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A;
    }
    float operator()(float x) {
        const float v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2 * v1 - s1; s2 = 2 * v2 - s2;
        return m0 * x + m1 * v1 + m2 * v2;
    }
    void clear() { s1 = s2 = 0; }
};

struct Crossover {                       // Linkwitz-Riley, 24 dB/oct
    Svf l1, l2, h1, h2;
    void set(float hz, float sr) { l1.low(hz, .70711f, sr); l2.low(hz, .70711f, sr); h1.high(hz, .70711f, sr); h2.high(hz, .70711f, sr); }
    void split(float x, float& lo, float& hi) { lo = l2(l1(x)); hi = h2(h1(x)); }
    void clear() { l1.clear(); l2.clear(); h1.clear(); h2.clear(); }
};

struct Delay {
    std::vector<float> b; int mask = 0, w = 0;
    void prepare(int samples) { int n = 1; while (n < samples + 8) n <<= 1; b.assign((size_t)n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill(b.begin(), b.end(), 0.0f); }
    void push(float x) { w = (w + 1) & mask; b[(size_t)w] = x; }
    float at(int d) const { return b[(size_t)((w - d) & mask)]; }
    float linear(float d) const { const int i = (int)d; const float f = d - (float)i; return at(i) + f * (at(i + 1) - at(i)); }
    float cubic(float d) const {         // Hermite; d >= 1
        const int i = (int)d; const float f = d - (float)i;
        const float a = at(i - 1), b0 = at(i), c = at(i + 1), e = at(i + 2);
        const float c1 = .5f * (c - a), c2 = a - 2.5f * b0 + 2 * c - .5f * e, c3 = .5f * (e - a) + 1.5f * (b0 - c);
        return ((c3 * f + c2) * f + c1) * f + b0;
    }
};

// Brown & Duda's spherical head shadow: one pole, one zero, moving with the angle to the ear.
struct Shadow {
    float x1 = 0, y1 = 0; Ramp alpha;
    float operator()(float x, float w) { // w = tan-warped corner c/a
        const float al = alpha.next(), n = 1 / (1 + w);
        const float y = n * ((w + al) * x + (w - al) * x1 - (w - 1) * y1);
        x1 = x; y1 = y; return y;
    }
};
inline float shadowAlpha(float cosToEar) {
    const float th = std::acos(std::clamp(cosToEar, -1.0f, 1.0f));
    return 1.05f + 0.95f * std::cos(th / (150.0f / 180.0f * kPi) * kPi);
}
// Extra travel time to an ear in seconds, Woodworth's formula, always >= 0.
inline float earDelay(float cosToEar) {
    const float c = std::clamp(cosToEar, -1.0f, 1.0f), tau = kHeadRadius / kSoundSpeed;
    return c > 0 ? tau * (1 - c) : tau * (1 + std::acos(c) - 0.5f * kPi);
}

// ---- engine --------------------------------------------------------------------------------
class Engine {
public:
    void prepare(double sampleRate) {
        sr = (float)sampleRate;
        for (auto& ch : cross) { ch[0].set(kSplits[1], sr); ch[1].set(kSplits[0], sr); ch[2].set(kSplits[2], sr); }
        for (auto& s : src) {
            s.direct[0].prepare((int)(0.03f * sr)); s.direct[1].prepare((int)(0.03f * sr));
            s.early.prepare((int)(0.16f * sr)); s.bone.prepare((int)(0.01f * sr));
        }
        for (auto& d : bassLine) d.prepare((int)(0.03f * sr));
        static constexpr float ms[8] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f };
        for (size_t i = 0; i < 8; ++i) { late[i].prepare((int)(ms[i] * 2.0f * 0.001f * sr)); lateMs[i] = ms[i]; }
        shadowW = std::tan(kSoundSpeed / kHeadRadius / sr);
        reset();
    }

    void reset() {
        for (auto& ch : cross) for (auto& c : ch) c.clear();
        for (auto& c : bass) c.clear();
        for (auto& d : bassLine) d.clear();
        for (auto& s : src) s.clear();
        for (auto& d : late) d.clear();
        lateLp.fill(0); lateHp = {}; fresh = true; fade = 1; bassHzNow = -1; pos = 0;
    }

    void setPath(int source, const Path& p) { src[(size_t)source].path = p; }

    // In-place is fine. Any n.
    void process(const float* inL, const float* inR, float* outL, float* outR, int n, const Settings& s) {
        double beat = s.beat;
        for (int done = 0; done < n;) {
            if (pos == 0) control(s, s.playing ? beat : freeBeat);
            const int m = std::min(n - done, kBlock - pos);
            for (int i = 0; i < m; ++i) sample(inL[done + i], inR[done + i], outL[done + i], outR[done + i]);
            const double adv = m * s.bpm / 60.0 / sr;
            beat += adv; done += m; pos = (pos + m) % kBlock;
            freeBeat = s.playing ? beat : freeBeat + adv;   // carry on from here when the host stops
        }
    }

    Vec3 position(int i) const { return src[(size_t)i].at; }
    float earLevel(int ear) const { return meter[ear]; }
    double beatNow() const { return freeBeat; }

private:
    struct Tap { Ramp delay, gain; };
    struct Emitter { Tap ear[2]; Shadow shadow[2]; };
    struct Source {
        Path path; Vec3 at; bool placed = false;
        Delay direct[2], early, bone;
        Svf front[2], rear[2], top[2], air[2]; float airLp[2] {};
        Emitter em[2];
        Tap wall[6][2]; float wallLp[2] {};
        Svf boneLp, boneRing; Tap boneEar[2];
        Ramp gain, outside, inside, airCoef, lateSend;
        void clear() {
            for (auto& d : direct) d.clear();
            early.clear(); bone.clear();
            for (int c = 0; c < 2; ++c) {
                front[c].clear(); rear[c].clear(); top[c].clear(); air[c].clear(); airLp[c] = wallLp[c] = 0;
                for (auto& sh : em[c].shadow) sh.x1 = sh.y1 = 0;
            }
            boneLp.clear(); boneRing.clear(); placed = false;
        }
    };

    float sr = 48000, shadowW = 0.05f;
    std::array<Source, kSources> src;
    std::array<std::array<Crossover, 3>, 2> cross;
    std::array<Crossover, 2> bass;
    std::array<Delay, 2> bassLine;
    std::array<Delay, 8> late; std::array<float, 8> lateMs {}, lateLp {}, lateLen {}, lateFb {};
    std::array<float, 2> lateHp {};
    Ramp bassDelay, mix, output, room, bassOn;
    Split split = Whole;
    bool fresh = true;
    float fade = 1, fadeStep = 0, bassHzNow = -1, meter[2] {}, lateDamp = 0.3f;
    int pos = 0;
    double freeBeat = 0;

    void set(Ramp& r, float v) { if (fresh) r.snap(v); else r.to(v, kBlock); }
    // Gains that follow position settle over a few blocks, so crossing the skull wall fast stays smooth.
    void ease(Ramp& r, float v) { if (fresh) r.snap(v); else r.step += 0.4f * ((v - r.v) / (5.0f * kBlock) - r.step); }
    // Delays may only slide so fast, and ease in and out of it: a jump becomes a short pitch glide, not a click.
    void slide(Ramp& r, float v) {
        if (fresh) { r.snap(v); return; }
        const float want = std::clamp((v - r.v) / (8.0f * kBlock), -0.25f, 0.25f);
        r.step += 0.25f * (want - r.step);
    }

    void control(const Settings& s, double beat) {
        // changing the split swaps every source's signal: duck, swap, come back
        if (fresh) { split = s.split; fadeStep = 0; fade = 1; }
        else if (split != s.split) { if (fade <= 0) split = s.split; fadeStep = -1.0f / (0.006f * sr); }
        if (split == s.split && !fresh) fadeStep = 1.0f / (0.006f * sr);

        if (std::abs(s.bassHz - bassHzNow) > 0.01f) { bassHzNow = s.bassHz; for (auto& c : bass) c.set(std::max(20.0f, s.bassHz), sr); }
        set(bassOn, s.bassHz > 20.5f ? 1.0f : 0.0f);
        set(mix, s.mix); set(output, s.output); set(room, s.room);

        const float glide = 1 - std::exp(-kBlock / (0.03f * sr));
        const int count = sourcesIn(split);
        float delaySum = 0;
        for (int i = 0; i < count; ++i) {
            Source& q = src[(size_t)i]; const SourceSettings& p = s.source[(size_t)i];
            const Vec3 want = motionPosition(p.motion, p.base, p.amount, beat * p.cyclesPerBeat, q.path, i + 1);
            q.at = (fresh || !q.placed) ? want : q.at + (want - q.at) * glide;
            q.placed = true;
            delaySum += place(q, p, s);
        }
        slide(bassDelay, 2 + delaySum / (float)count);

        const float t60 = 0.25f + 2.2f * s.size * s.size, scale = 0.45f + 0.95f * s.size;
        for (size_t i = 0; i < 8; ++i) {
            const float target = lateMs[i] * scale * 0.001f * sr;
            lateLen[i] = fresh ? target : lateLen[i] + std::clamp(target - lateLen[i], -4.0f, 4.0f);
            lateFb[i] = std::pow(10.0f, -3.0f * lateLen[i] / sr / t60);
        }
        lateDamp = std::exp(-2 * kPi * (6500.0f - 2500.0f * s.size) / sr);
        fresh = false;
    }

    // Works out one source's delays, gains and tone. Returns its travel time in samples.
    float place(Source& q, const SourceSettings& p, const Settings& s) {
        const Vec3 at = q.at;
        const float r = length(at), d = std::max(mapToMetres(r), kHeadRadius), in = insideAmount(r);
        const Vec3 dir = r > 1e-4f ? at * (1 / r) : Vec3 { 0, 0, 0 };
        const float travel = s.doppler * (d - kHeadRadius) / kSoundSpeed * sr;
        const float loud = std::pow(1.0f / std::max(d, 0.3f), 0.4f);      // gentler than real life

        set(q.gain, p.gain);
        ease(q.outside, std::cos(0.5f * kPi * in)); ease(q.inside, std::sin(0.5f * kPi * in));
        set(q.airCoef, std::exp(-2 * kPi * std::min(19000.0f / (1 + 0.45f * d), sr * 0.45f) / sr));

        // Tone cues after Blauert's directional bands: a model, not a measured ear.
        const float fwd = dir.y, up = dir.z, back = std::max(0.0f, -fwd);
        for (int c = 0; c < 2; ++c) {
            q.front[c].bell(3800, 0.8f, 3.0f * fwd, sr);
            q.rear[c].bell(1000, 0.8f, 2.5f * back, sr);
            q.top[c].bell(8000, 1.6f, up > 0 ? 6.0f * up : 5.0f * up, sr);
            q.air[c].shelfUp(7500, -6.0f * back - 3.0f * std::max(0.0f, -up), sr);
        }

        const float near = std::clamp((0.6f - d) / 0.5f, 0.0f, 1.0f);       // close sources lean harder on one ear
        for (int c = 0; c < 2; ++c) {
            const Vec3 e = turn(dir, (c == 0 ? -1.0f : 1.0f) * p.width * (kPi / 3));
            for (int ear = 0; ear < 2; ++ear) {
                const float toEar = ear == 0 ? -e.x : e.x;
                slide(q.em[c].ear[ear].delay, 2 + travel + earDelay(toEar) * sr);
                ease(q.em[c].ear[ear].gain, loud * std::pow(10.0f, (toEar > 0 ? 1.5f : 9.0f) * near * toEar / 20));
                set(q.em[c].shadow[ear].alpha, shadowAlpha(toEar));
            }
        }

        // six walls of a box around the listener
        const float hx = 3.7f + 2.6f * s.size, hy = 4.1f + 3.4f * s.size, hz = 1.5f + 1.6f * s.size;
        const Vec3 m = dir * d;
        const float mz = std::clamp(m.z, -hz * 0.9f, hz * 0.9f);
        const Vec3 image[6] = { { -2 * hx - m.x, m.y, mz }, { 2 * hx - m.x, m.y, mz }, { m.x, 2 * hy - m.y, mz },
                                { m.x, -2 * hy - m.y, mz }, { m.x, m.y, -2 * hz - mz }, { m.x, m.y, 2 * hz - mz } };
        for (int w = 0; w < 6; ++w) {
            const float len = length(image[w]), x = image[w].x / len;
            for (int ear = 0; ear < 2; ++ear) {
                const float toEar = ear == 0 ? -x : x;
                slide(q.wall[w][ear].delay, 2 + travel + ((len - d) / kSoundSpeed + earDelay(toEar)) * sr);
                ease(q.wall[w][ear].gain, 1.5f / len * (0.62f + 0.38f * toEar) * (1 - in));
            }
        }
        ease(q.lateSend, (0.5f + 0.5f * std::min(d / 2.0f, 1.0f)) * (1 - in));

        // inside: bone carries the middle, loses the top, rings a little near 900 Hz
        q.boneLp.low(9000 * std::pow(0.13f, s.skull), 0.6f, sr);
        q.boneRing.bell(900, 1.4f, 7.0f * s.skull, sr);
        const float lean = std::clamp(at.x / kSkull, -1.0f, 1.0f);
        for (int ear = 0; ear < 2; ++ear) {
            const float side = ear == 0 ? -lean : lean;
            slide(q.boneEar[ear].delay, 2 + 0.00018f * sr * (1 - side));
            ease(q.boneEar[ear].gain, 1.95f * std::pow(10.0f, 3.0f * side / 20));
        }
        return travel;
    }

    void sample(float inL, float inR, float& outL, float& outR) {
        const float in[2] = { inL, inR };
        const int count = sourcesIn(split);
        float feed[kSources][2], out[2] = { 0, 0 }, walls[2] = { 0, 0 }, low[2], send = 0;
        const float bOn = bassOn.next(), bDel = bassDelay.next();
        for (int c = 0; c < 2; ++c) {
            float lo, hi; bass[(size_t)c].split(in[c], lo, hi);
            low[c] = lo * bOn; const float x = hi + lo * (1 - bOn);
            if (split == Whole) feed[0][c] = x;
            else {
                float a, b; auto& cr = cross[(size_t)c]; cr[0].split(x, a, b);
                if (split == TwoWay) { feed[0][c] = a; feed[1][c] = b; }
                else { cr[1].split(a, feed[0][c], feed[1][c]); cr[2].split(b, feed[2][c], feed[3][c]); }
            }
        }

        for (int i = 0; i < count; ++i) {
            Source& q = src[(size_t)i];
            const float g = q.gain.next(), og = q.outside.next(), ig = q.inside.next(), ac = q.airCoef.next();
            float mono = 0;
            for (int c = 0; c < 2; ++c) {
                const float x = feed[i][c] * g; mono += 0.5f * x;
                float y = q.air[c](q.top[c](q.rear[c](q.front[c](x))));
                y = q.airLp[c] = y + ac * (q.airLp[c] - y);
                q.direct[c].push(y);
                for (int e = 0; e < 2; ++e) {
                    Tap& t = q.em[c].ear[e];
                    out[e] += og * t.gain.next() * q.em[c].shadow[e](q.direct[c].cubic(t.delay.next()), shadowW);
                }
            }
            q.early.push(mono);
            for (int e = 0; e < 2; ++e) {
                float sum = 0;
                for (auto& w : q.wall) sum += w[e].gain.next() * q.early.linear(w[e].delay.next());
                q.wallLp[e] += 0.45f * (sum - q.wallLp[e]);
                walls[e] += q.wallLp[e];
            }
            send += q.lateSend.next() * mono;
            q.bone.push(q.boneRing(q.boneLp(mono)));
            for (int e = 0; e < 2; ++e) out[e] += ig * q.boneEar[e].gain.next() * q.bone.cubic(q.boneEar[e].delay.next());
        }

        // late room: eight delays through a Householder matrix
        float v[8], sum = 0;
        for (size_t k = 0; k < 8; ++k) {
            v[k] = late[k].linear(lateLen[k]);
            v[k] = lateLp[k] = v[k] + lateDamp * (lateLp[k] - v[k]);
            v[k] *= lateFb[k]; sum += v[k];
        }
        sum *= 0.25f;
        float tail[2] = { 0, 0 };
        for (size_t k = 0; k < 8; ++k) {
            late[k].push(v[k] - sum + 0.35f * ((k & 2) ? -1.0f : 1.0f) * (send + walls[k & 1]));
            tail[k & 1] += ((k & 4) ? -0.5f : 0.5f) * v[k];
        }

        const float rm = room.next(), mx = mix.next(), og = output.next();
        fade = std::clamp(fade + fadeStep, 0.0f, 1.0f);
        for (int e = 0; e < 2; ++e) {
            lateHp[(size_t)e] += (2 * kPi * 180 / sr) * (tail[e] - lateHp[(size_t)e]);
            bassLine[(size_t)e].push(low[e]);
            const float wet = kTrim * out[e] + rm * (1.1f * walls[e] + 0.8f * (tail[e] - lateHp[(size_t)e]))
                            + bassLine[(size_t)e].linear(bDel);
            const float y = og * fade * (in[e] + mx * (wet - in[e]));
            const float a = std::abs(y);
            meter[e] = a > meter[e] ? a : meter[e] * meterFall();
            (e == 0 ? outL : outR) = y;
        }
    }
    float meterFall() const { return 1 - 6.0f / sr; }

    static constexpr float kTrim = 0.56f;    // set by tests/engine_tests.cpp: default settings match bypass
};

} // namespace headcase
