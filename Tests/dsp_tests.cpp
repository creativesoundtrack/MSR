// Minimal Simple Reverb by Creative Audio Tools - automated DSP tests (no JUCE, no external framework).
#include "../Source/DSP/MinimalReverb.h"
#include <cstdio>
#include <random>

static int gFailures = 0, gChecks = 0;
#define CHECK(cond, ...)                                                                         \
    do {                                                                                         \
        ++gChecks;                                                                               \
        if (! (cond)) { ++gFailures; std::printf ("  FAIL [%d] %s :: ", __LINE__, #cond);        \
                        std::printf (__VA_ARGS__); std::printf ("\n"); }                         \
    } while (0)
#define REPORT(...) do { std::printf ("  . "); std::printf (__VA_ARGS__); std::printf ("\n"); } while (0)

struct Out { std::vector<float> L, R; };

// Impulse response of the full plug-in core (wet = 1)
static Out impulse (msr::Params p, double sr, float seconds, int block = 512)
{
    p.wet = 1.0f;
    msr::MinimalReverb r;
    r.setParams (p);
    r.prepare (sr, block);
    r.setParams (p);
    r.reset();
    const int total = (int) (seconds * sr);
    Out o; o.L.assign ((size_t) total, 0.0f); o.R.assign ((size_t) total, 0.0f);
    o.L[0] = o.R[0] = 1.0f;
    // let the wet-gain smoother settle: run a silent warm-up first
    std::vector<float> zl (512, 0.0f), zr (512, 0.0f);
    for (int i = 0; i < (int) (0.5 * sr / 512); ++i) r.process (zl.data(), zr.data(), 512);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        r.process (&o.L[(size_t) pos], &o.R[(size_t) pos], n);
    }
    return o;
}

static double energy (const std::vector<float>& v, size_t a, size_t b)
{
    double e = 0;
    for (size_t i = a; i < std::min(b, v.size()); ++i) e += (double) v[i] * v[i];
    return e;
}

// time (s) when the backward-integrated energy has dropped 20 dB below its total (T20 x 3 ~ RT60)
static double rt60 (const std::vector<float>& v, double sr)
{
    std::vector<double> sch (v.size() + 1, 0.0);
    for (size_t i = v.size(); i-- > 0;) sch[i] = sch[i + 1] + (double) v[i] * v[i];
    const double tot = sch[0];
    double t5 = 0, t25 = 0;
    for (size_t i = 0; i < v.size(); ++i)
    {
        const double db = 10.0 * std::log10 (std::max (1e-30, sch[i] / tot));
        if (t5 == 0 && db <= -5.0) t5 = (double) i / sr;
        if (t25 == 0 && db <= -25.0) { t25 = (double) i / sr; break; }
    }
    return (t25 - t5) * 3.0;
}

int main()
{
    std::printf ("Minimal Simple Reverb - DSP tests\n");
    const double sr = 48000.0;

    // 1. Wet = 0 passes the dry signal bit-exact
    {
        msr::Params p; p.wet = 0.0f;
        msr::MinimalReverb r; r.setParams (p); r.prepare (sr, 512); r.setParams (p); r.reset();
        std::mt19937 rng (1); std::uniform_real_distribution<float> d (-1, 1);
        std::vector<float> a (4096), b (4096), a0, b0;
        for (auto& x : a) x = d (rng);
        for (auto& x : b) x = d (rng);
        a0 = a; b0 = b;
        for (int pos = 0; pos < 4096; pos += 512) r.process (&a[(size_t) pos], &b[(size_t) pos], 512);
        double maxErr = 0;
        for (size_t i = 0; i < a.size(); ++i) maxErr = std::max ({ maxErr, (double) std::fabs (a[i] - a0[i]), (double) std::fabs (b[i] - b0[i]) });
        CHECK (maxErr < 1e-6, "dry passthrough error %g", maxErr);
        REPORT ("wet = 0 -> max dry error %.2e", maxErr);
    }

    // 2. Stability: all corners, noise burst, no NaN / no blow-up, tail decays to silence
    for (float room : { 0.0f, 1.0f })
        for (float st : { 0.0f, 1.0f })
            for (float dm : { 0.0f, 1.0f })
            {
                msr::Params p { room, st, dm, 1.0f };
                msr::MinimalReverb r; r.setParams (p); r.prepare (sr, 512); r.setParams (p); r.reset();
                std::mt19937 rng (7); std::uniform_real_distribution<float> d (-1, 1);
                bool ok = true; float peak = 0;
                for (int blk = 0; blk < 400; ++blk)
                {
                    std::vector<float> l (512), rr (512);
                    for (int i = 0; i < 512; ++i) { l[(size_t) i] = blk < 100 ? d (rng) : 0.0f; rr[(size_t) i] = blk < 100 ? d (rng) : 0.0f; }
                    r.process (l.data(), rr.data(), 512);
                    for (int i = 0; i < 512; ++i)
                    {
                        if (! std::isfinite (l[(size_t) i]) || ! std::isfinite (rr[(size_t) i])) ok = false;
                        peak = std::max ({ peak, std::fabs (l[(size_t) i]), std::fabs (rr[(size_t) i]) });
                    }
                }
                CHECK (ok && peak < 8.0f, "room %.0f stereo %.0f damp %.0f: finite=%d peak=%f", room, st, dm, (int) ok, peak);
            }
    REPORT ("stability at all 8 corners OK");

    // 3. Room: bigger room -> longer tail (monotonic)
    {
        double prev = 0;
        for (float room : { 0.1f, 0.3f, 0.5f, 0.7f, 0.9f })
        {
            msr::Params p; p.room = room;
            const double t = rt60 (impulse (p, sr, 12.0f).L, sr);
            REPORT ("room %.1f -> RT60 ~ %.2f s", room, t);
            CHECK (t > prev, "RT60 not increasing at room %.1f (%.2f <= %.2f)", room, t, prev);
            prev = t;
        }
    }

    // 4. Damping: more damping -> less high-frequency energy in the tail
    {
        auto hfShare = [&] (float damp) {
            msr::Params p; p.damping = damp; p.room = 0.5f;
            auto o = impulse (p, sr, 4.0f);
            // crude HF measure: energy of first difference vs energy
            std::vector<float> d (o.L.size());
            for (size_t i = 1; i < d.size(); ++i) d[i] = o.L[i] - o.L[i - 1];
            return energy (d, 4800, d.size()) / std::max (1e-30, energy (o.L, 4800, o.L.size()));
        };
        const double lo = hfShare (0.0f), hi = hfShare (1.0f);
        REPORT ("HF share damping 0: %.3f, damping 1: %.3f", lo, hi);
        CHECK (hi < lo * 0.6, "damping does not darken the tail");
    }

    // 5. Stereo: 0 -> mono tail (L == R), 1 -> clearly decorrelated
    {
        auto corr = [&] (float st) {
            msr::Params p; p.stereo = st;
            auto o = impulse (p, sr, 3.0f);
            double ll = 0, rr = 0, lr = 0;
            for (size_t i = 4800; i < o.L.size(); ++i) { ll += (double) o.L[i] * o.L[i]; rr += (double) o.R[i] * o.R[i]; lr += (double) o.L[i] * o.R[i]; }
            return lr / std::sqrt (std::max (1e-30, ll * rr));
        };
        const double c0 = corr (0.0f), c5 = corr (0.8f), c1 = corr (1.0f);
        REPORT ("L/R correlation: stereo 0 = %.3f, 0.8 = %.3f, 1 = %.3f", c0, c5, c1);
        CHECK (c0 > 0.98, "stereo 0 is not mono (%.3f)", c0);
        CHECK (c1 < c5 && c5 < c0, "correlation not monotonic");
    }

    // 6. Wet: equal-power law and monotonic wet level
    {
        float d, w;
        msr::mixGains (0.0f, d, w); CHECK (std::fabs (d - 1.0f) < 1e-6f && std::fabs (w) < 1e-6f, "wet 0 gains");
        msr::mixGains (1.0f, d, w); CHECK (std::fabs (d) < 1e-6f && std::fabs (w - 1.0f) < 1e-6f, "wet 1 gains");
        msr::mixGains (0.5f, d, w); CHECK (std::fabs (d * d + w * w - 1.0f) < 1e-5f, "equal power");
    }

    // 7. Block-size independence (64 vs 512 vs 1000-sample blocks give the same output)
    {
        msr::Params p;
        auto a = impulse (p, sr, 1.0f, 64), b = impulse (p, sr, 1.0f, 512), c = impulse (p, sr, 1.0f, 1000);
        double e1 = 0, e2 = 0;
        for (size_t i = 0; i < a.L.size(); ++i) { e1 = std::max (e1, (double) std::fabs (a.L[i] - b.L[i])); e2 = std::max (e2, (double) std::fabs (a.L[i] - c.L[i])); }
        CHECK (e1 < 1e-4 && e2 < 1e-4, "block size dependence %g %g", e1, e2);
        REPORT ("block-size max difference: %.2e / %.2e", e1, e2);
    }

    // 8. Host blocks larger than prepare() size are handled without allocation/overrun
    {
        msr::Params p; msr::MinimalReverb r; r.setParams (p); r.prepare (sr, 128); r.setParams (p); r.reset();
        std::vector<float> l (8192, 0.1f), rr (8192, 0.1f);
        r.process (l.data(), rr.data(), 8192);
        bool ok = true; for (float v : l) if (! std::isfinite (v)) ok = false;
        CHECK (ok, "oversized block");
    }

    // 9. Parameter sweep while running: no NaN, no big jumps (zipper) from Wet changes
    {
        msr::MinimalReverb r; msr::Params p; r.setParams (p); r.prepare (sr, 512); r.setParams (p); r.reset();
        std::vector<float> l (512), rr (512); float last = 0; double maxStep = 0; bool ok = true;
        for (int blk = 0; blk < 200; ++blk)
        {
            p.wet = (blk % 2) ? 1.0f : 0.0f; p.room = (blk % 7) / 6.0f; p.damping = (blk % 5) / 4.0f; p.stereo = (blk % 3) / 2.0f;
            r.setParams (p);
            for (int i = 0; i < 512; ++i) { l[(size_t) i] = rr[(size_t) i] = 0.3f * std::sin ((float) (blk * 512 + i) * 0.05f); }
            r.process (l.data(), rr.data(), 512);
            for (int i = 0; i < 512; ++i) { if (! std::isfinite (l[(size_t) i])) ok = false; maxStep = std::max (maxStep, (double) std::fabs (l[(size_t) i] - last)); last = l[(size_t) i]; }
        }
        CHECK (ok && maxStep < 0.5, "automation sweep: finite=%d maxStep=%f", (int) ok, maxStep);
        REPORT ("automation sweep max sample step %.3f", maxStep);
    }

    std::printf ("%d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
