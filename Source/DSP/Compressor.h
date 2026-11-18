#pragma once
#include "DSPUtils.h"

namespace vf
{
// Compresor stereo-linked con 3 personalidades: Clean (pico), Opto (RMS + release dependiente del programa), FET (rapido + color)
class Compressor
{
public:
    enum Mode { Clean = 0, Opto = 1, FET = 2 };

    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { grDb = 0.f; rms = 0.f; for (auto& b : sc) b.reset(); }

    void setParams (int m, float threshDb, float ratioIn, float attMs, float relMs, float kneeDb,
                    float makeupDb, bool autoMk, float scHpfHz, float mixPct)
    {
        mode = m; thresh = threshDb; ratio = ratioIn; knee = kneeDb; relBase = relMs;
        if (mode == FET) attMs = std::max (0.05f, attMs * 0.2f);
        attC = timeCoef (attMs, sr);
        relC = timeCoef (relMs, sr);
        float mk = makeupDb;
        if (autoMk) mk += -threshDb * (1.f - 1.f / ratio) * 0.5f;
        makeup = dbToGain (mk);
        mix = mixPct * 0.01f;
        auto c = BiquadCoeffs::highpass (sr, scHpfHz, 0.7071);
        for (auto& b : sc) b.set (c);
        rmsC = timeCoef (8.f, sr);
    }

    void process (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            float dl = l[i], dr = r ? r[i] : 0.f;
            float sl = sc[0].process (dl), sr_ = r ? sc[1].process (dr) : 0.f;

            float level;
            if (mode == Opto)
            {
                float p = std::max (sl * sl, sr_ * sr_);
                rms = rmsC * rms + (1.f - rmsC) * p;
                level = std::sqrt (rms);
            }
            else level = std::max (std::abs (sl), std::abs (sr_));

            float lvlDb = gainToDb (level);
            float over = lvlDb - thresh;
            float outDb;
            if (2.f * over < -knee)              outDb = lvlDb;
            else if (2.f * std::abs (over) <= knee)
            {
                float t = over + knee * 0.5f;
                outDb = lvlDb + (1.f / ratio - 1.f) * t * t / (2.f * knee);
            }
            else                                 outDb = thresh + over / ratio;
            float wantGr = outDb - lvlDb;        // <= 0

            // ballistics sobre la reduccion en dB
            if (wantGr < grDb) grDb = attC * grDb + (1.f - attC) * wantGr;
            else
            {
                float c = relC;
                if (mode == Opto)                // mas reduccion acumulada => release mas lento
                    c = timeCoef (relBase * (0.4f + std::min (-grDb, 18.f) / 9.f), sr);
                grDb = c * grDb + (1.f - c) * wantGr;
            }

            float g = dbToGain (grDb) * makeup;
            float wl = dl * g, wr = dr * g;
            if (mode == FET) { wl = std::tanh (wl * 1.25f) / 1.25f; wr = std::tanh (wr * 1.25f) / 1.25f; }

            l[i] = dl + (wl - dl) * mix;
            if (r) r[i] = dr + (wr - dr) * mix;
        }
    }
    float getReductionDb() const { return grDb; }

private:
    double sr = 44100; int mode = Opto;
    float thresh = -20, ratio = 3, knee = 6, relBase = 150, attC = 0, relC = 0, makeup = 1, mix = 1, grDb = 0, rms = 0, rmsC = 0;
    Biquad sc[2];
};
} // namespace vf
