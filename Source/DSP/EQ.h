#pragma once
#include "DSPUtils.h"
#include "../Params.h"

namespace vf
{
inline const char* const* eqBandIds (int band, int field) // field: 0=on 1=freq 2=gain 3=q
{
    static const char* ids[6][4] {
        { ID::b1On, ID::b1Freq, ID::b1Gain, ID::b1Q }, { ID::b2On, ID::b2Freq, ID::b2Gain, ID::b2Q },
        { ID::b3On, ID::b3Freq, ID::b3Gain, ID::b3Q }, { ID::b4On, ID::b4Freq, ID::b4Gain, ID::b4Q },
        { ID::b5On, ID::b5Freq, ID::b5Gain, ID::b5Q }, { ID::b6On, ID::b6Freq, ID::b6Gain, ID::b6Q } };
    return &ids[band][field];
}
inline const char* eqId (int band, int field) { return *eqBandIds (band, field); }

// banda 0 = low shelf, 1..4 = campana, 5 = high shelf
inline BiquadCoeffs eqBandCoeffs (int band, double sr, double f, double q, double gDb)
{
    if (band == 0) return BiquadCoeffs::lowShelf (sr, f, q, gDb);
    if (band == 5) return BiquadCoeffs::highShelf (sr, f, q, gDb);
    return BiquadCoeffs::peaking (sr, f, q, gDb);
}

class ParametricEQ
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& c : f) for (auto& b : c) b.reset(); }
    void setBand (int band, bool on, float freq, float q, float gainDb)
    {
        active[band] = on && std::abs (gainDb) > 0.01f;
        auto c = eqBandCoeffs (band, sr, freq, q, gainDb);
        for (auto& ch : f) ch[(size_t) band].set (c);
    }
    void process (float* d, int n, int ch)
    {
        for (int b = 0; b < 6; ++b)
        {
            if (! active[b]) continue;
            auto& bq = f[(size_t) ch][(size_t) b];
            for (int i = 0; i < n; ++i) d[i] = bq.process (d[i]);
        }
    }
private:
    double sr = 44100; bool active[6] {}; Biquad f[2][6];
};
} // namespace vf
