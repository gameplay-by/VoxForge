#pragma once
#include "DSPUtils.h"

namespace vf
{
// Puerta / expansor con threshold, range, ataque, hold y release. Detector enlazado (stereo link).
class Gate
{
public:
    void prepare (double sampleRate) { sr = sampleRate; det.set (0.5f, 30.f, sr); reset(); }
    void reset() { det.y = 0.f; gain = 1.f; holdCount = 0; open = false; }

    void setParams (float threshDb, float rangeDb, float attMs, float holdMs, float relMs)
    {
        thresh = threshDb; range = dbToGain (rangeDb);
        attC = timeCoef (attMs, sr); relC = timeCoef (relMs, sr);
        holdSamples = (int) (holdMs * 0.001 * sr);
    }

    void process (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            float lvl = det.process (std::max (std::abs (l[i]), r ? std::abs (r[i]) : 0.f));
            float db = gainToDb (lvl);
            if (db > thresh)                { open = true; holdCount = holdSamples; }
            else if (db < thresh - 4.f)     { if (holdCount > 0) --holdCount; else open = false; }

            float target = open ? 1.f : range;
            float c = target > gain ? attC : relC;
            gain = c * gain + (1.f - c) * target;
            l[i] *= gain; if (r) r[i] *= gain;
        }
    }
    bool isOpen() const { return open; }

private:
    double sr = 44100;
    PeakFollower det;
    float thresh = -50.f, range = 0.06f, attC = 0.f, relC = 0.f, gain = 1.f;
    int holdSamples = 0, holdCount = 0;
    bool open = false;
};

// ------------------------------------------------------------------ Low cut (12/24 dB/oct)
class LowCut
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& c : f) for (auto& s : c) s.reset(); }
    void setParams (float freq, bool steep)
    {
        stages = steep ? 2 : 1;
        if (steep)
        {
            auto a = BiquadCoeffs::highpass (sr, freq, 0.5412); auto b = BiquadCoeffs::highpass (sr, freq, 1.3065);
            for (auto& c : f) { c[0].set (a); c[1].set (b); }
        }
        else
        {
            auto a = BiquadCoeffs::highpass (sr, freq, 0.7071);
            for (auto& c : f) c[0].set (a);
        }
    }
    void process (float* d, int n, int ch)
    {
        for (int i = 0; i < n; ++i)
        {
            float x = d[i];
            for (int s = 0; s < stages; ++s) x = f[(size_t) ch][(size_t) s].process (x);
            d[i] = x;
        }
    }
private:
    double sr = 44100; int stages = 1;
    Biquad f[2][2];
};

// ------------------------------------------------------------------ De-esser (split-band o wideband)
class DeEsser
{
public:
    void prepare (double sampleRate) { sr = sampleRate; env.set (0.3f, 25.f, sr); reset(); }
    void reset() { for (auto& b : bp) b.reset(); env.y = 0; gr = 0; }
    void setParams (float freq, float threshDb, float maxRedDb, bool wideband)
    {
        auto c = BiquadCoeffs::bandpass (sr, freq, 1.2);
        for (auto& b : bp) b.set (c);
        thresh = threshDb; maxRed = maxRedDb; wide = wideband;
    }
    void process (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            float bl = bp[0].process (l[i]);
            float br = r ? bp[1].process (r[i]) : 0.f;
            float lvl = env.process (std::max (std::abs (bl), std::abs (br)));
            float over = gainToDb (lvl) - thresh;
            float redDb = over > 0.f ? std::min (over * 0.8f, maxRed) : 0.f;
            gr = redDb;
            float g = dbToGain (-redDb);
            if (wide) { l[i] *= g; if (r) r[i] *= g; }
            else      { l[i] -= bl * (1.f - g); if (r) r[i] -= br * (1.f - g); }
        }
    }
    float getReductionDb() const { return gr; }
private:
    double sr = 44100; Biquad bp[2]; PeakFollower env;
    float thresh = -28.f, maxRed = 8.f, gr = 0.f; bool wide = false;
};

// ------------------------------------------------------------------ Vocal Rider (nivelacion automatica lenta)
class VocalRider
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); detC = timeCoef (250.f, sr); }
    void reset() { ms = 1.0e-6f; gDb = 0.f; }
    void setParams (float targetDb, float rangeDb, float speedPct)
    {
        target = targetDb; range = rangeDb;
        float t = 1.f - speedPct * 0.01f;                 // 0 = rapido, 1 = lento
        float tau = 80.f + t * t * 2200.f;                // ms
        upC = timeCoef (tau * 1.5f, sr);                  // subir mas lento que bajar
        dnC = timeCoef (tau * 0.5f, sr);
    }
    void process (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            float x = std::max (std::abs (l[i]), r ? std::abs (r[i]) : 0.f);
            ms = detC * ms + (1.f - detC) * x * x;
            float lvlDb = 10.f * std::log10 (ms + 1.0e-12f);
            float desired = gDb;
            if (lvlDb > -55.f)                              // no cabalgar el ruido de fondo
                desired = juce::jlimit (-range, range, target - lvlDb);
            float c = desired > gDb ? upC : dnC;
            gDb = c * gDb + (1.f - c) * desired;
            float g = dbToGain (gDb);
            l[i] *= g; if (r) r[i] *= g;
        }
    }
    float getGainDb() const { return gDb; }
private:
    double sr = 44100; float ms = 0, gDb = 0, target = -20, range = 6, upC = 0, dnC = 0, detC = 0;
};
} // namespace vf
