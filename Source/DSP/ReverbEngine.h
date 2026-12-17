// Minimal Simple Reverb by Creative Audio Tools - reverb engine (shared with Scoring Stage Reverb 2).
// Pre-delay -> early reflections + input diffusion -> modulated Feedback Delay Network (Householder matrix,
// per-line two-band decay, damping, in-loop all-pass for density) -> wet low/high cut -> M/S width.
//
// No JUCE dependency: this header can be unit-tested stand-alone.
// IMPORTANT: do not compile with -ffast-math (NaN/inf protection relies on IEEE semantics).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace sst
{
constexpr float kPi = 3.14159265358979323846f;
constexpr int kChunk = 16;     // control-rate block (samples)
constexpr int kMaxLines = 12;  // FDN lines at High quality
constexpr int kMaxErTaps = 16;
constexpr int kMaxInputAP = 4;

enum class Quality : int { Eco = 0, Normal = 1, High = 2 };

struct ReverbParams
{
    float decaySec = 2.5f;     // 0.2 .. 30
    float preDelayMs = 25.0f;  // 0 .. 250
    float size = 0.65f;        // 0 .. 1
    float diffusion = 0.75f;   // 0 .. 1
    float density = 0.80f;     // 0 .. 1
    float earlyRef = 0.50f;    // 0 .. 1
    float width = 1.0f;        // 0 .. 2
    float damping = 0.45f;     // 0 .. 1
    float lowCutHz = 100.0f;   // 20 .. 1000
    float highCutHz = 12000.0f;// 1000 .. 20000
    float lfDecayMul = 1.0f;   // 0.25 .. 2
    float hfDecayMul = 0.7f;   // 0.25 .. 2
    float modulation = 0.15f;  // 0 .. 1
};

inline float safeClamp (float v, float lo, float hi, float fallback)
{
    if (! std::isfinite (v))
        return fallback;
    return v < lo ? lo : (v > hi ? hi : v);
}

inline ReverbParams sanitise (const ReverbParams& p)
{
    const ReverbParams d;
    ReverbParams r;
    r.decaySec   = safeClamp (p.decaySec, 0.2f, 30.0f, d.decaySec);
    r.preDelayMs = safeClamp (p.preDelayMs, 0.0f, 250.0f, d.preDelayMs);
    r.size       = safeClamp (p.size, 0.0f, 1.0f, d.size);
    r.diffusion  = safeClamp (p.diffusion, 0.0f, 1.0f, d.diffusion);
    r.density    = safeClamp (p.density, 0.0f, 1.0f, d.density);
    r.earlyRef   = safeClamp (p.earlyRef, 0.0f, 1.0f, d.earlyRef);
    r.width      = safeClamp (p.width, 0.0f, 2.0f, d.width);
    r.damping    = safeClamp (p.damping, 0.0f, 1.0f, d.damping);
    r.lowCutHz   = safeClamp (p.lowCutHz, 20.0f, 1000.0f, d.lowCutHz);
    r.highCutHz  = safeClamp (p.highCutHz, 1000.0f, 20000.0f, d.highCutHz);
    r.lfDecayMul = safeClamp (p.lfDecayMul, 0.25f, 2.0f, d.lfDecayMul);
    r.hfDecayMul = safeClamp (p.hfDecayMul, 0.25f, 2.0f, d.hfDecayMul);
    r.modulation = safeClamp (p.modulation, 0.0f, 1.0f, d.modulation);
    return r;
}

namespace detail
{
// Circular delay with fractional read. tap(d): d = 0 is the most recently pushed sample.
class DelayBuffer
{
public:
    void allocate (int minSamples)
    {
        uint32_t s = 8;
        while (s < (uint32_t) minSamples + 8u)
            s <<= 1;
        buf.assign (s, 0.0f);
        mask = s - 1u;
        w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    inline void push (float x) { buf[w] = x; w = (w + 1u) & mask; }
    inline float tap (float d) const
    {
        const int di = (int) d;
        const float f = d - (float) di;
        const uint32_t i0 = (w - 1u - (uint32_t) di) & mask;
        const uint32_t i1 = (i0 - 1u) & mask;
        return buf[i0] + f * (buf[i1] - buf[i0]);
    }
    // 4-point Catmull-Rom; requires d >= 1
    inline float tapCubic (float d) const
    {
        const int di = (int) d;
        const float t = d - (float) di;
        const uint32_t i1 = (w - 1u - (uint32_t) di) & mask;
        const float y0 = buf[(i1 + 1u) & mask];
        const float y1 = buf[i1];
        const float y2 = buf[(i1 - 1u) & mask];
        const float y3 = buf[(i1 - 2u) & mask];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

private:
    std::vector<float> buf;
    uint32_t mask = 0, w = 0;
};

// Schroeder all-pass, fixed integer delay
struct Allpass
{
    std::vector<float> buf;
    uint32_t mask = 0, w = 0;
    uint32_t len = 1;
    void init (int length)
    {
        len = (uint32_t) std::max (1, length);
        uint32_t s = 8;
        while (s < len + 4u)
            s <<= 1;
        buf.assign (s, 0.0f);
        mask = s - 1u;
        w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    inline float process (float x, float g)
    {
        const float d = buf[(w - len) & mask];
        const float v = x - g * d;
        buf[w] = v;
        w = (w + 1u) & mask;
        return d + g * v;
    }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0.0f; }
    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void setLowpass (float fc, float sr, float q = 0.70710678f)
    {
        const float w0 = 2.0f * kPi * fc / sr;
        const float c = std::cos (w0), s = std::sin (w0);
        const float alpha = s / (2.0f * q);
        const float a0 = 1.0f + alpha;
        b0 = ((1.0f - c) * 0.5f) / a0;
        b1 = (1.0f - c) / a0;
        b2 = b0;
        a1 = (-2.0f * c) / a0;
        a2 = (1.0f - alpha) / a0;
    }
    void setHighpass (float fc, float sr, float q = 0.70710678f)
    {
        const float w0 = 2.0f * kPi * fc / sr;
        const float c = std::cos (w0), s = std::sin (w0);
        const float alpha = s / (2.0f * q);
        const float a0 = 1.0f + alpha;
        b0 = ((1.0f + c) * 0.5f) / a0;
        b1 = -(1.0f + c) / a0;
        b2 = b0;
        a1 = (-2.0f * c) / a0;
        a2 = (1.0f - alpha) / a0;
    }
};

struct Smoothed
{
    float cur = 0.0f, tgt = 0.0f;
    inline void advance (float a) { cur = tgt + (cur - tgt) * a; }
    void snap (float v) { cur = tgt = v; }
};

inline float flushDenormal (float v) { return std::fabs (v) < 1.0e-20f ? 0.0f : v; }
} // namespace detail

class ReverbEngine
{
public:
    // Allocates everything. Call from prepareToPlay (never from the audio thread).
    void prepare (double sampleRate, int /*maxBlock*/)
    {
        sr = (float) std::max (8000.0, sampleRate);
        const float margin = 1.0f;
        preL.allocate ((int) (0.26f * sr * margin));
        preR.allocate ((int) (0.26f * sr * margin));
        erL.allocate ((int) (0.21f * sr));
        erR.allocate ((int) (0.21f * sr));
        for (int i = 0; i < kMaxLines; ++i)
        {
            line[i].allocate ((int) (0.22f * sr) + 64);
            loopAP[i].init ((int) std::lround (kLoopApMs[i] * 0.001f * sr));
        }
        for (int i = 0; i < kMaxInputAP; ++i)
        {
            inApL[i].init ((int) std::lround (kInApMsL[i] * 0.001f * sr));
            inApR[i].init ((int) std::lround (kInApMsR[i] * 0.001f * sr));
        }

        auto coef = [this] (float tauMs) { return std::exp (-(float) kChunk / (tauMs * 0.001f * sr)); };
        aFast = coef (30.0f);
        aMid = coef (80.0f);
        aSlow = coef (250.0f);
        aDuck = coef (6.0f);
        aFreeze = coef (60.0f);
        xoverCoef = 1.0f - std::exp (-2.0f * kPi * 1000.0f / sr);
        preXfInc = 1.0f / (0.04f * sr);

        quality = pendingQuality = Quality::Normal;
        setParams (ReverbParams {});
        snapSmoothers();
        reset();
    }

    void reset()
    {
        gridPos = 0;
        holdChunks = 0;
        snapLens = true;
        preL.clear(); preR.clear(); erL.clear(); erR.clear();
        for (int i = 0; i < kMaxLines; ++i)
        {
            line[i].clear();
            loopAP[i].clear();
            lpS[i] = dmp[i] = 0.0f;
        }
        for (int i = 0; i < kMaxInputAP; ++i) { inApL[i].clear(); inApR[i].clear(); }
        erLpL = erLpR = 0.0f;
        for (auto* b : { &hpL, &hpR, &lpL, &lpR }) b->reset();
        duck.cur = 1.0f;
        duck.tgt = 1.0f;
    }

    void setParams (const ReverbParams& p)
    {
        const ReverbParams s = sanitise (p);
        sDecay.tgt = std::log (s.decaySec);
        sPre.tgt = s.preDelayMs;
        sSize.tgt = s.size;
        sDiff.tgt = s.diffusion;
        sDens.tgt = s.density;
        sEr.tgt = s.earlyRef;
        sWidth.tgt = s.width;
        sDamp.tgt = s.damping;
        sLc.tgt = std::log (s.lowCutHz);
        sHc.tgt = std::log (s.highCutHz);
        sLf.tgt = std::log (s.lfDecayMul);
        sHf.tgt = std::log (s.hfDecayMul);
        sMod.tgt = s.modulation;
    }

    // Freeze: input is muted, feedback gain goes to ~unity, damping/modulation are removed and the
    // delay lengths are latched to integer values (lossless reads). SIZE is therefore held while frozen.
    void setFreeze (bool f)
    {
        if (f && ! freezeOn)
            latchPending = true;
        freezeOn = f;
        sFreeze.tgt = f ? 1.0f : 0.0f;
        sHeld.tgt = f ? 1.0f : 0.0f;
    }

    // Quality change clears the tail (after a ~10 ms fade-out) because the network topology changes.
    void setQuality (Quality q) { pendingQuality = q; }
    Quality getQuality() const { return quality; }

    int activeLines() const { return linesFor (quality); }

    // Wet signal only. in/out buffers may not alias each other. Block size is arbitrary: control updates
    // happen on a fixed 16-sample grid, so the output does not depend on how the host splits the audio.
    void processWet (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        int pos = 0;
        while (pos < n)
        {
            if (gridPos == 0)
            {
                advanceSmoothers();
                updateChunk();
            }
            const int c = std::min (kChunk - gridPos, n - pos);
            renderChunk (inL + pos, inR + pos, outL + pos, outR + pos, gridPos, c);
            gridPos = (gridPos + c) % kChunk;
            pos += c;
        }

        bool bad = false;
        for (int i = 0; i < n; ++i)
            if (! std::isfinite (outL[i]) || ! std::isfinite (outR[i]) || std::fabs (outL[i]) > 1.0e4f
                || std::fabs (outR[i]) > 1.0e4f)
            {
                bad = true;
                break;
            }
        if (bad)
        {
            std::fill (outL, outL + n, 0.0f);
            std::fill (outR, outR + n, 0.0f);
            reset();
        }
    }

private:
    static constexpr float kLineBaseMs[kMaxLines] = { 31.1f, 36.7f, 41.9f, 47.3f, 53.9f, 59.3f,
                                                      67.1f, 73.7f, 79.1f, 85.3f, 91.9f, 98.3f };
    static constexpr float kLoopApMs[kMaxLines] = { 3.1f, 4.3f, 5.5f, 6.7f, 7.9f, 9.1f,
                                                    3.7f, 4.9f, 6.1f, 7.3f, 8.5f, 9.7f };
    static constexpr float kInApMsL[kMaxInputAP] = { 5.1f, 7.7f, 11.3f, 15.7f };
    static constexpr float kInApMsR[kMaxInputAP] = { 5.9f, 8.9f, 12.7f, 17.9f };
    static constexpr float kErMsL[kMaxErTaps] = { 4.3f, 9.1f, 13.7f, 19.9f, 26.3f, 33.1f, 41.7f, 52.9f,
                                                  64.3f, 77.9f, 91.1f, 107.3f, 121.9f, 139.7f, 157.3f, 173.1f };
    static constexpr float kErMsR[kMaxErTaps] = { 5.7f, 10.9f, 16.3f, 22.1f, 29.7f, 37.3f, 46.1f, 57.7f,
                                                  70.9f, 84.3f, 98.7f, 113.9f, 129.1f, 147.7f, 163.9f, 181.3f };
    static constexpr float kLfoHz[kMaxLines] = { 0.11f, 0.17f, 0.23f, 0.29f, 0.37f, 0.43f,
                                                 0.53f, 0.61f, 0.71f, 0.79f, 0.89f, 0.97f };
    static constexpr int kIdxEco[6] = { 0, 2, 5, 7, 9, 11 };
    static constexpr int kIdxNormal[8] = { 0, 2, 3, 5, 6, 8, 9, 11 };

    static int linesFor (Quality q) { return q == Quality::Eco ? 6 : (q == Quality::Normal ? 8 : 12); }
    static int erTapsFor (Quality q) { return q == Quality::Eco ? 6 : (q == Quality::Normal ? 10 : 16); }
    static int inStagesFor (Quality q) { return q == Quality::Eco ? 2 : (q == Quality::Normal ? 3 : 4); }
    static int baseIndex (Quality q, int i)
    {
        return q == Quality::Eco ? kIdxEco[i] : (q == Quality::Normal ? kIdxNormal[i] : i);
    }

    void snapSmoothers()
    {
        for (auto* s : { &sDecay, &sPre, &sSize, &sDiff, &sDens, &sEr, &sWidth, &sDamp, &sLc, &sHc, &sLf, &sHf,
                         &sMod, &sFreeze, &sHeld })
            s->snap (s->tgt);
    }

    void advanceSmoothers()
    {
        sDecay.advance (aMid); sPre.advance (aMid); sSize.advance (aSlow); sDiff.advance (aFast);
        sDens.advance (aFast); sEr.advance (aFast); sWidth.advance (aFast); sDamp.advance (aFast);
        sLc.advance (aFast); sHc.advance (aFast); sLf.advance (aMid); sHf.advance (aMid);
        sMod.advance (aFast); sFreeze.advance (aFreeze); sHeld.advance (aSlow);
        duckPrev = duck.cur;
        duck.advance (aDuck);
    }

    // Quality change: fade the wet signal out (~40 ms), switch topology and clear the buffers, keep the wet
    // muted while the new buffers refill with live input (~0.26 s), then fade back in. This avoids the hard
    // onsets that an empty delay network would otherwise produce.
    void applyPendingQuality()
    {
        if (pendingQuality == quality)
        {
            if (holdChunks > 0)
            {
                --holdChunks;
                duck.tgt = 0.0f;
            }
            else
                duck.tgt = 1.0f;
            return;
        }
        duck.tgt = 0.0f;
        if (duck.cur < 1.0e-5f)
        {
            quality = pendingQuality;
            snapLens = true;
            if (freezeOn) latchPending = true;
            for (int i = 0; i < kMaxLines; ++i) { line[i].clear(); loopAP[i].clear(); lpS[i] = dmp[i] = 0.0f; }
            for (int i = 0; i < kMaxInputAP; ++i) { inApL[i].clear(); inApR[i].clear(); }
            erL.clear(); erR.clear();
            holdChunks = (int) (0.26f * sr / (float) kChunk);
        }
    }

    void updateChunk()
    {
        const int c = kChunk;
        applyPendingQuality();
        const bool snapNow = snapLens;

        N = linesFor (quality);
        nEr = erTapsFor (quality);
        nStages = inStagesFor (quality);

        const float decay = std::exp (sDecay.cur);
        const float lfMul = std::exp (sLf.cur), hfMul = std::exp (sHf.cur);
        const float damp = sDamp.cur;
        const float fz = sFreeze.cur;

        const float tLo = std::max (0.05f, decay * lfMul);
        const float tHi = std::max (0.03f, decay * hfMul / (1.0f + 1.2f * damp));
        const float sizeScale = 0.35f + 1.65f * sSize.cur;

        float meanLoop = 0.0f;
        const float held = sHeld.cur;
        for (int i = 0; i < N; ++i)
        {
            const int bi = baseIndex (quality, i);
            const float D = std::max (24.0f, kLineBaseMs[bi] * sizeScale * 0.001f * sr);
            if (latchPending)
                heldLen[i] = std::round (D);
            lineLenPrev[i] = lineLen[i];
            lineLen[i] = D + (heldLen[i] - D) * held;
            const float loop = lineLen[i] + (float) loopAP[bi].len;
            meanLoop += loop;
            const float gl = std::pow (10.0f, -3.0f * loop / (tLo * sr));
            const float gh = std::pow (10.0f, -3.0f * loop / (tHi * sr));
            const float frozen = 0.9999f;
            gLo[i] = std::min (0.99995f, gl + (frozen - gl) * fz);
            gHi[i] = std::min (0.99995f, gh + (frozen - gh) * fz);
        }
        latchPending = false;
        meanLoop /= (float) N;
        const float gm = std::pow (10.0f, -3.0f * meanLoop / (decay * sr));
        const float comp = std::sqrt (std::max (1.0f - gm * gm, 1.0e-4f));
        wetGainPrev = wetGain;
        wetGain = kWetCalibration * comp;

        dampPole = 0.6f * std::pow (damp, 1.5f) * (1.0f - fz);
        loopApG = 0.6f * sDens.cur;
        inApG = 0.62f * sDiff.cur;

        // DENSITY also sets how widely the input is spread over the network: sparse injection (2 lines)
        // gives discrete early echoes, uniform injection gives an immediately dense field.
        const float dens = sDens.cur;
        const float u = 1.0f / std::sqrt ((float) N);
        for (int i = 0; i < N; ++i)
        {
            const float sp = (i < 2) ? 0.70710678f : 0.0f;
            injW[i] = (1.0f - fz) * std::sqrt ((1.0f - dens) * sp * sp + dens * u * u);
        }

        // modulation (depth in samples, linearly interpolated across the chunk)
        const float depth = sMod.cur * 0.0012f * sr * (1.0f - fz);
        for (int i = 0; i < N; ++i)
        {
            const int bi = baseIndex (quality, i);
            modStart[i] = depth * std::sin (lfoPhase[i]);
            lfoPhase[i] += 2.0f * kPi * kLfoHz[bi] * (float) c / sr;
            if (lfoPhase[i] > 2.0f * kPi) lfoPhase[i] -= 2.0f * kPi;
            modEnd[i] = depth * std::sin (lfoPhase[i]);
        }

        // Pre-delay changes are cross-faded between two read positions (no pitch glide, no zipper noise).
        const float preTarget = std::min (sPre.tgt * 0.001f * sr, 0.25f * sr);
        if (snapLens)
        {
            preD1 = preD2 = preTarget;
            preFading = false;
            preXf = 0.0f;
        }
        else if (! preFading && std::fabs (preTarget - preD1) > 0.5f)
        {
            preD2 = preTarget;
            preFading = true;
            preXf = 0.0f;
        }

        const float erScale = 0.3f + 0.7f * sSize.cur;
        for (int k = 0; k < nEr; ++k)
        {
            erTapLPrev[k] = erTapL[k];
            erTapRPrev[k] = erTapR[k];
            erTapL[k] = kErMsL[k] * erScale * 0.001f * sr;
            erTapR[k] = kErMsR[k] * erScale * 0.001f * sr;
            const float g = 0.9f * std::exp (-0.17f * (float) k);
            erGainK[k] = (k % 2 == 0 ? g : -g);
        }
        if (snapLens)
        {
            for (int i = 0; i < N; ++i) lineLenPrev[i] = lineLen[i];
            for (int k = 0; k < nEr; ++k) { erTapLPrev[k] = erTapL[k]; erTapRPrev[k] = erTapR[k]; }
            snapLens = false;
        }
        erLevelPrev = erLevel;
        erLevel = sEr.cur * 0.55f * kWetCalibration;
        erLpCoef = 1.0f - std::exp (-2.0f * kPi * (16000.0f - 11000.0f * damp) / sr);

        const float lc = std::exp (sLc.cur);
        const float hc = std::min (std::exp (sHc.cur), 0.45f * sr);
        hpL.setHighpass (lc, sr);
        hpR.b0 = hpL.b0; hpR.b1 = hpL.b1; hpR.b2 = hpL.b2; hpR.a1 = hpL.a1; hpR.a2 = hpL.a2;
        lpL.setLowpass (hc, sr);
        lpR.b0 = lpL.b0; lpR.b1 = lpL.b1; lpR.b2 = lpL.b2; lpR.a1 = lpL.a1; lpR.a2 = lpL.a2;
        widthPrev = widthNow;
        widthNow = sWidth.cur;
        if (snapNow)
        {
            wetGainPrev = wetGain;
            erLevelPrev = erLevel;
            widthPrev = widthNow;
            duckPrev = duck.cur;
        }
    }

    void renderChunk (const float* inL, const float* inR, float* outL, float* outR, int start, int c)
    {
        const bool cubic = (quality != Quality::Eco);
        const float invC = 1.0f / (float) kChunk;
        const float normOut = 1.0f / std::sqrt ((float) N);

        for (int s = 0; s < c; ++s)
        {
            preL.push (inL[s]);
            preR.push (inR[s]);
            const float t = (float) (start + s) * invC;
            float pl, pr;
            if (preFading)
            {
                preXf += preXfInc;
                if (preXf >= 1.0f)
                {
                    preD1 = preD2;
                    preFading = false;
                    preXf = 0.0f;
                    pl = preL.tap (preD1);
                    pr = preR.tap (preD1);
                }
                else
                {
                    pl = (1.0f - preXf) * preL.tap (preD1) + preXf * preL.tap (preD2);
                    pr = (1.0f - preXf) * preR.tap (preD1) + preXf * preR.tap (preD2);
                }
            }
            else
            {
                pl = preL.tap (preD1);
                pr = preR.tap (preD1);
            }

            // early reflections
            erL.push (pl);
            erR.push (pr);
            float eL = 0.0f, eR = 0.0f;
            for (int k = 0; k < nEr; ++k)
            {
                const bool even = (k % 2 == 0);
                const float tl = erTapLPrev[k] + (erTapL[k] - erTapLPrev[k]) * t;
                const float tr = erTapRPrev[k] + (erTapR[k] - erTapRPrev[k]) * t;
                eL += erGainK[k] * (even ? erL.tap (tl) : erR.tap (tl));
                eR += erGainK[k] * (even ? erR.tap (tr) : erL.tap (tr));
            }
            erLpL += erLpCoef * (eL - erLpL);
            erLpR += erLpCoef * (eR - erLpR);

            // input diffusion
            float dl = pl, dr = pr;
            for (int st = 0; st < nStages; ++st)
            {
                dl = inApL[st].process (dl, inApG);
                dr = inApR[st].process (dr, inApG);
            }

            // FDN
            float fb[kMaxLines];
            float sum = 0.0f, tailL = 0.0f, tailR = 0.0f;
            for (int i = 0; i < N; ++i)
            {
                const float dly = lineLenPrev[i] + (lineLen[i] - lineLenPrev[i]) * t + modStart[i] + (modEnd[i] - modStart[i]) * t;
                const float y = cubic ? line[i].tapCubic (dly - 1.0f) : line[i].tap (dly - 1.0f);
                lpS[i] += xoverCoef * (y - lpS[i]);
                const float z = gLo[i] * lpS[i] + gHi[i] * (y - lpS[i]);
                dmp[i] = z + dampPole * (dmp[i] - z);
                const float v = detail::flushDenormal (dmp[i]);
                dmp[i] = v;
                fb[i] = v;
                sum += v;
                const float sl = (i % 2 == 0) ? 1.0f : -1.0f;
                const float sr2 = ((i / 2) % 2 == 0) ? 1.0f : -1.0f;
                tailL += sl * v;
                tailR += sr2 * v;
            }
            const float k2 = 2.0f / (float) N * sum;
            for (int i = 0; i < N; ++i)
            {
                const int bi = baseIndex (quality, i);
                const float sl = (i % 2 == 0) ? 1.0f : -1.0f;
                const float sr2 = ((i / 2) % 2 == 0) ? 1.0f : -1.0f;
                float v = loopAP[bi].process (fb[i] - k2, loopApG);
                v += injW[i] * (sl * dl + sr2 * dr);
                line[i].push (detail::flushDenormal (v));
            }

            const float wg = wetGainPrev + (wetGain - wetGainPrev) * t;
            const float eg = erLevelPrev + (erLevel - erLevelPrev) * t;
            float wl = wg * normOut * tailL + eg * erLpL;
            float wr = wg * normOut * tailR + eg * erLpR;

            wl = lpL.process (hpL.process (wl));
            wr = lpR.process (hpR.process (wr));

            const float m = 0.5f * (wl + wr);
            const float sd = 0.5f * (wl - wr) * (widthPrev + (widthNow - widthPrev) * t);
            const float dk = duckPrev + (duck.cur - duckPrev) * t;
            outL[s] = (m + sd) * dk;
            outR[s] = (m - sd) * dk;
        }
    }

    // Overall wet level calibration (tuned with the test-suite loudness measurement)
    static constexpr float kWetCalibration = 2.2f;

    float sr = 48000.0f;
    Quality quality = Quality::Normal, pendingQuality = Quality::Normal;
    int N = 8, nEr = 10, nStages = 3;

    detail::DelayBuffer preL, preR, erL, erR, line[kMaxLines];
    detail::Allpass loopAP[kMaxLines], inApL[kMaxInputAP], inApR[kMaxInputAP];
    detail::Biquad hpL, hpR, lpL, lpR;

    detail::Smoothed sDecay, sPre, sSize, sDiff, sDens, sEr, sWidth, sDamp, sLc, sHc, sLf, sHf, sMod, sFreeze, sHeld, duck;
    int gridPos = 0;
    int holdChunks = 0;
    bool snapLens = true, preFading = false;
    float preD1 = 0, preD2 = 0, preXf = 0, preXfInc = 0.001f;
    float lineLenPrev[kMaxLines] = {}, erTapLPrev[kMaxErTaps] = {}, erTapRPrev[kMaxErTaps] = {};
    bool freezeOn = false, latchPending = false;
    float heldLen[kMaxLines] = {}, injW[kMaxLines] = {};
    float aFast = 0, aMid = 0, aSlow = 0, aDuck = 0, aFreeze = 0, xoverCoef = 0;

    float lineLen[kMaxLines] = {}, gLo[kMaxLines] = {}, gHi[kMaxLines] = {};
    float lpS[kMaxLines] = {}, dmp[kMaxLines] = {};
    float lfoPhase[kMaxLines] = { 0.0f, 0.9f, 1.7f, 2.4f, 3.1f, 3.9f, 4.6f, 5.2f, 0.5f, 1.3f, 2.8f, 5.8f };
    float modStart[kMaxLines] = {}, modEnd[kMaxLines] = {};
    float erTapL[kMaxErTaps] = {}, erTapR[kMaxErTaps] = {}, erGainK[kMaxErTaps] = {};
    float erLpL = 0, erLpR = 0, erLpCoef = 0.5f, erLevel = 0;
    float wetGainPrev = 1, erLevelPrev = 0, widthPrev = 1, duckPrev = 1;
    float wetGain = 1, dampPole = 0, loopApG = 0, inApG = 0, widthNow = 1;
};

} // namespace sst
