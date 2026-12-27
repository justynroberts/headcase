// MIT License - Copyright (c) fintonlabs.com
// Measures what the engine does to sound. No JUCE. Runs in a second or two.
#include "Engine.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
using namespace headcase;

static int failures = 0;
static void check(bool ok, const char* what, double got) {
    if (!ok) ++failures;
    std::printf("%s %s (%.3f)\n", ok ? "ok:  " : "FAIL:", what, got);
}
struct Stereo { std::vector<float> l, r; };
static Stereo noise(int n, bool wide, unsigned seed = 1) {   // pinkish
    std::mt19937 g(seed); std::normal_distribution<float> d(0, 0.1f); Stereo s; float a = 0, b = 0, c = 0, e = 0;
    for (int i = 0; i < n; ++i) {
        const float x = d(g), y = wide ? 0.6f * x + 0.8f * d(g) : x;
        a = .97f * a + .15f * x; b = .7f * b + .3f * x; c = .97f * c + .15f * y; e = .7f * e + .3f * y;
        s.l.push_back(a + b + .15f * x); s.r.push_back(c + e + .15f * y);
    }
    return s;
}
static Stereo run(const Stereo& in, const Settings& s, double sr = 48000, int block = 256, const Path* path = nullptr) {
    Engine e; e.prepare(sr); if (path) e.setPath(0, *path);
    Stereo o { std::vector<float>(in.l.size()), std::vector<float>(in.l.size()) }; Settings t = s;
    for (size_t i = 0; i < in.l.size(); i += (size_t)block) {
        const int n = (int)std::min((size_t)block, in.l.size() - i);
        t.beat = s.beat + (double)i * s.bpm / 60 / sr;
        e.process(&in.l[i], &in.r[i], &o.l[i], &o.r[i], n, t);
    }
    return o;
}
static double rms(const std::vector<float>& v, size_t from = 9600) {
    double a = 0; for (size_t i = from; i < v.size(); ++i) a += (double)v[i] * v[i];
    return std::sqrt(a / (double)(v.size() - from));
}
static double dB(double r) { return 20 * std::log10(std::max(r, 1e-9)); }
static double power(const Stereo& s) { return std::sqrt(rms(s.l) * rms(s.l) + rms(s.r) * rms(s.r)); }
static double band(const std::vector<float>& v, float lo, float hi, float sr = 48000) {
    Crossover a, b; a.set(lo, sr); b.set(hi, sr); std::vector<float> o; float l, h, x;
    for (float y : v) { a.split(y, l, h); b.split(h, x, l); o.push_back(x); }
    return rms(o);
}
static int lag(const Stereo& s) {        // samples the right ear trails the left
    int best = 0; double top = -1e9;
    for (int k = -60; k <= 60; ++k) {
        double a = 0; for (size_t i = 10000; i < 40000; ++i) a += (double)s.l[i] * s.r[(size_t)((int)i + k)];
        if (a > top) { top = a; best = k; }
    }
    return best;
}
static Settings dry(Vec3 at) {
    Settings s; s.room = 0; s.bassHz = 20; s.doppler = 0; s.source[0].base = at; s.source[0].width = 0; return s;
}

int main() {
    const auto mono = noise(96000, false), wide = noise(96000, true);

    // direction
    auto left = run(mono, dry({ -0.7f, 0, 0 })), right = run(mono, dry({ 0.7f, 0, 0 })), front = run(mono, dry({ 0, 0.7f, 0 }));
    check(dB(rms(left.l) / rms(left.r)) > 3, "a source on the left is louder in the left ear, dB", dB(rms(left.l) / rms(left.r)));
    check(std::abs(dB(rms(left.l) / rms(right.r))) < 0.05, "left and right mirror each other, dB", dB(rms(left.l) / rms(right.r)));
    check(lag(left) >= 20 && lag(left) <= 40, "and reaches it first, samples at 48k", lag(left));
    check(lag(right) == -lag(left), "the other way round on the right", lag(right));
    check(std::abs(dB(rms(front.l) / rms(front.r))) < 0.01 && lag(front) == 0, "in front, both ears agree", lag(front));
    const auto rear = run(mono, dry({ 0, -0.7f, 0 })), above = run(mono, dry({ 0, 0, 0.7f }));
    check(dB(band(front.l, 3000, 14000) / band(rear.l, 3000, 14000)) > 3, "behind is duller than in front, dB", dB(band(front.l, 3000, 14000) / band(rear.l, 3000, 14000)));
    check(dB(band(above.l, 6500, 10000) / band(front.l, 6500, 10000)) > 2, "overhead lifts 8 kHz, dB", dB(band(above.l, 6500, 10000) / band(front.l, 6500, 10000)));
    const auto close = run(mono, dry({ -1.17f * kSkull, 0, 0 })), far = run(mono, dry({ -1, 0, 0 }));
    check(rms(close.l) > 2 * rms(far.l), "close is louder than far, ratio", rms(close.l) / rms(far.l));
    check(dB(rms(close.l) / rms(close.r)) > dB(rms(far.l) / rms(far.r)) + 3, "close leans harder on one ear, dB", dB(rms(close.l) / rms(close.r)));

    // inside the skull
    const auto centre = run(mono, dry({ 0, 0, 0 })), innerLeft = run(mono, dry({ -0.43f * kSkull, 0, 0 }));
    check(lag(centre) == 0 && std::abs(dB(rms(centre.l) / rms(centre.r))) < 0.01, "in the middle of the head, both ears are the same", lag(centre));
    const double tilt = dB(band(front.l, 4000, 12000) / rms(front.l)) - dB(band(centre.l, 4000, 12000) / rms(centre.l));
    check(tilt > 8, "inside is much duller, dB", tilt);
    check(dB(rms(innerLeft.l) / rms(innerLeft.r)) > 0.5 && dB(rms(innerLeft.l) / rms(innerLeft.r)) < 4, "and still leans gently to a side, dB", dB(rms(innerLeft.l) / rms(innerLeft.r)));
    check(std::abs(dB(power(centre) / power(front))) < 5, "going inside does not jump in level, dB", dB(power(centre) / power(front)));

    // loudness at the default settings, all the way round
    Settings def; def.source[0].motion = Orbit; def.playing = true;
    const auto d = run(wide, def); const double change = dB(power(d) / power(wide));
    check(std::abs(change) < 1.5, "default settings match bypass, dB", change);
    for (int sp = 1; sp < kNumSplits; ++sp) {
        Settings f = def; f.split = (Split)sp; for (int i = 0; i < 4; ++i) f.source[(size_t)i].base = turn({ 0, .7f, 0 }, i * kPi / 2);
        const double c = dB(power(run(wide, f)) / power(wide));
        check(std::abs(c) < 3, sp == 1 ? "two sources stay near bypass, dB" : "four sources stay near bypass, dB", c);
    }

    // bass stays put
    Settings anchored = def; anchored.bassHz = 150; anchored.source[0].motion = Still; anchored.source[0].base = { -0.7f, 0, 0 }; anchored.room = 0;
    const auto an = run(mono, anchored);
    check(std::abs(dB(band(an.l, 25, 70) / band(an.r, 25, 70))) < 0.7, "bass is centred when the source is hard left, dB", dB(band(an.l, 25, 70) / band(an.r, 25, 70)));

    // bypass, silence
    Settings off = def; off.mix = 0; const auto o = run(wide, off); double diff = 0;
    for (size_t i = 0; i < o.l.size(); ++i) diff = std::max(diff, (double)std::abs(o.l[i] - wide.l[i]));
    check(diff < 1e-6, "mix at zero is the untouched input", diff);

    // block size makes no difference (settings constant, transport running)
    Settings fly = def; fly.source[0].cyclesPerBeat = 0.5; const auto a = run(wide, fly, 48000, 256), b = run(wide, fly, 48000, 37); diff = 0;
    for (size_t i = 0; i < a.l.size(); ++i) diff = std::max(diff, (double)std::abs(a.l[i] - b.l[i]));
    check(diff < 2e-3, "block size does not change the sound", diff);

    // clicks: a steady low tone, thrown about, must not grow sharp edges
    Stereo tone; for (int i = 0; i < 96000; ++i) { tone.l.push_back(0.5f * std::sin(2 * kPi * 220 * (float)i / 48000)); } tone.r = tone.l;
    {
        Engine e; e.prepare(48000); Settings s = dry({ -0.9f, 0, 0 }); s.doppler = 0.3f; Stereo r { tone.l, tone.r };
        for (int i = 0; i < 96000; i += 480) {
            if (i % 9600 == 0) s.source[0].base = s.source[0].base * -1.0f;
            if (i == 48000) s.split = FourWay;
            e.process(&r.l[(size_t)i], &r.r[(size_t)i], &r.l[(size_t)i], &r.r[(size_t)i], 480, s);
        }
        double worst = 0; for (size_t i = 4802; i < r.l.size(); ++i) worst = std::max(worst, (double)std::abs(r.l[i] - 2 * r.l[i - 1] + r.l[i - 2]));
        check(worst < 0.012, "jumping sides and changing the split does not click, curvature", worst);
    }

    // extremes: every motion, corner values, several sample rates. Must stay finite and bounded, and die away.
    double peak = 0, tail = 0; bool finite = true;
    Path loop; loop.valid = true; for (int i = 0; i < kPathPoints; ++i) loop.p[(size_t)i] = turn({ 0.4f, 0, 0 }, 2 * kPi * i / kPathPoints);
    for (double sr : { 22050.0, 44100.0, 96000.0, 192000.0 }) for (int m = 0; m < kNumMotions; ++m) {
        Settings s; s.split = FourWay; s.room = 1; s.size = m % 2 ? 1.0f : 0.0f; s.skull = 1; s.doppler = 1; s.bassHz = m % 3 ? 250.0f : 20.0f; s.playing = true;
        for (int i = 0; i < 4; ++i) { auto& q = s.source[(size_t)i]; q.base = keepOnMap({ i * .5f - .7f, .6f, i * .3f - .4f }); q.motion = (Motion)m; q.width = 1; q.cyclesPerBeat = 4; }
        Stereo in = noise((int)(sr * 0.5), true, 7); in.l.resize((size_t)(sr * 4)); in.r.resize(in.l.size());
        const auto r = run(in, s, sr, 512, &loop);
        for (float x : r.l) { finite = finite && std::isfinite(x); peak = std::max(peak, (double)std::abs(x)); }
        tail = std::max(tail, rms(r.l, r.l.size() - 2000));
    }
    check(finite, "extreme settings stay finite", finite); check(peak < 8, "and bounded, peak", peak); check(dB(tail) < -60, "and the room dies away, dB", dB(tail));

    // the drawing and the sound share one function: closed loops, always on the map
    double gap = 0, out = 0; Vec3 base { 0.6f, 0.5f, -0.3f };
    for (int m = 0; m < kNumMotions; ++m) {
        gap = std::max(gap, (double)length(motionPosition((Motion)m, base, 1, 0, loop, 1) - motionPosition((Motion)m, base, 1, m == Wander ? 7.99999 : 0.99999, loop, 1)));
        for (int i = 0; i < 400; ++i) out = std::max(out, (double)length(motionPosition((Motion)m, base, 1, i * .02, loop, 1)));
    }
    check(gap < 0.01, "every motion closes its loop", gap); check(out <= 1.0001, "and stays on the map", out);

    Settings busy = def; busy.split = FourWay; const auto t0 = std::chrono::steady_clock::now(); run(wide, busy, 48000, 128);
    const double load = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 2.0 * 100;
    check(load < 15, "four sources, % of one core at 48k", load);

    std::printf("%d failure(s)\n", failures); return failures != 0;
}
