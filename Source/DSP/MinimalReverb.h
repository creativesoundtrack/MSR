// Minimal Simple Reverb by Creative Audio Tools - 4-knob wrapper around the shared reverb engine.
// No JUCE dependency: unit-testable stand-alone. Do not compile with -ffast-math.
//
//   Room    0..1  size of the space (tail length and delay-line size together)
//   Stereo  0..1  stereo spread of the reverb tail (0 = mono tail, 0.8 = natural, 1 = slightly extra wide)
//   Damping 0..1  how fast the high frequencies die away (0 = bright, 1 = dark)
//   Wet     0..1  equal-power dry/wet balance (0 = dry only, 1 = reverb only)
#pragma once

#include "ReverbEngine.h"

namespace msr
{
struct Params
{
    float room = 0.50f;
    float stereo = 0.80f;
    float damping = 0.40f;
    float wet = 0.25f;
};

// Maps the four knobs onto the full engine parameter set. Everything else is fixed to a good general-purpose value.
inline sst::ReverbParams toEngine (const Params& p)
{
    const float room = sst::safeClamp (p.room, 0.0f, 1.0f, 0.5f);
    const float stereo = sst::safeClamp (p.stereo, 0.0f, 1.0f, 0.8f);
    const float damp = sst::safeClamp (p.damping, 0.0f, 1.0f, 0.4f);

    sst::ReverbParams e;
    e.decaySec   = 0.3f * std::exp (room * std::log (25.0f));    // 0.3 s .. 7.5 s (room 0.5 = 1.5 s)
    e.size       = 0.15f + 0.85f * room;
    e.preDelayMs = 8.0f + 12.0f * room;
    e.earlyRef   = 0.55f - 0.25f * room;                          // small rooms: more early reflections
    e.diffusion  = 0.80f;
    e.density    = 0.80f;
    e.modulation = 0.15f;
    e.width      = 1.25f * stereo;                                // 100 % = 1.25 x natural width
    e.damping    = damp;
    e.lowCutHz   = 80.0f;
    e.highCutHz  = 18000.0f * std::pow (5000.0f / 18000.0f, damp); // 18 kHz .. 5 kHz
    e.lfDecayMul = 1.0f;
    e.hfDecayMul = 0.85f;
    return e;
}

// Equal-power dry/wet gains.
inline void mixGains (float wet, float& dry, float& wetG)
{
    wet = sst::safeClamp (wet, 0.0f, 1.0f, 0.25f);
    dry = std::cos (wet * 0.5f * sst::kPi);
    wetG = std::sin (wet * 0.5f * sst::kPi);
}

class MinimalReverb
{
public:
    // Allocates memory: call from prepareToPlay only.
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        engine.prepare (sampleRate, maxBlock);
        engine.setQuality (sst::Quality::Normal);
        wetL.assign ((size_t) std::max (1, maxBlock), 0.0f);
        wetR.assign ((size_t) std::max (1, maxBlock), 0.0f);
        dryL.assign ((size_t) std::max (1, maxBlock), 0.0f);
        dryR.assign ((size_t) std::max (1, maxBlock), 0.0f);
        setParams (params);
        mixGains (params.wet, curDry, curWet);
        tgtDry = curDry;
        tgtWet = curWet;
        smoothCoef = 1.0f - std::exp (-1.0f / (0.02f * (float) sampleRate));
        reset();
    }

    void reset() { engine.reset(); }

    void setParams (const Params& p)
    {
        params = p;
        engine.setParams (toEngine (p));
        mixGains (p.wet, tgtDry, tgtWet);
    }

    // In place, any block size (large blocks are processed in slices; no allocation).
    void process (float* l, float* r, int n)
    {
        const int cap = (int) wetL.size();
        int pos = 0;
        while (pos < n)
        {
            const int c = std::min (cap, n - pos);
            float* pl = l + pos;
            float* pr = r + pos;
            std::copy (pl, pl + c, dryL.begin());
            std::copy (pr, pr + c, dryR.begin());
            engine.processWet (dryL.data(), dryR.data(), wetL.data(), wetR.data(), c);
            for (int i = 0; i < c; ++i)
            {
                curDry += (tgtDry - curDry) * smoothCoef;
                curWet += (tgtWet - curWet) * smoothCoef;
                pl[i] = dryL[(size_t) i] * curDry + wetL[(size_t) i] * curWet;
                pr[i] = dryR[(size_t) i] * curDry + wetR[(size_t) i] * curWet;
            }
            pos += c;
        }
    }

    // Longest audible tail for the current Room setting (reported to the host).
    double tailSeconds() const { return (double) toEngine (params).decaySec + 0.3; }

private:
    sst::ReverbEngine engine;
    Params params;
    double sr = 44100.0;
    float curDry = 1.0f, curWet = 0.0f, tgtDry = 1.0f, tgtWet = 0.0f, smoothCoef = 0.01f;
    std::vector<float> wetL, wetR, dryL, dryR;
};
} // namespace msr
