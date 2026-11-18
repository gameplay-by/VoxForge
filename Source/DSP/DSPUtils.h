#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <complex>
#include <vector>
#include <algorithm>

namespace vf
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

// coeficiente de un filtro de 1 polo para una constante de tiempo en ms
inline float timeCoef (float ms, double sr)
{
    return std::exp (-1.0f / (0.001f * std::max (ms, 0.001f) * (float) sr));
}

// ------------------------------------------------------------------ Biquad (RBJ)
struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    static BiquadCoeffs make (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }
    static BiquadCoeffs lowpass (double sr, double f, double Q)
    {
        f = std::min (f, sr * 0.49);
        auto w = 2 * kPi * f / sr; auto c = std::cos (w); auto al = std::sin (w) / (2 * Q);
        return make ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    static BiquadCoeffs highpass (double sr, double f, double Q)
    {
        f = std::min (f, sr * 0.49);
        auto w = 2 * kPi * f / sr; auto c = std::cos (w); auto al = std::sin (w) / (2 * Q);
        return make ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    static BiquadCoeffs bandpass (double sr, double f, double Q)
    {
        f = std::min (f, sr * 0.49);
        auto w = 2 * kPi * f / sr; auto c = std::cos (w); auto al = std::sin (w) / (2 * Q);
        return make (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    static BiquadCoeffs peaking (double sr, double f, double Q, double gainDb)
    {
        f = std::min (f, sr * 0.49);
        auto A = std::pow (10.0, gainDb / 40.0);
        auto w = 2 * kPi * f / sr; auto c = std::cos (w); auto al = std::sin (w) / (2 * Q);
        return make (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    static BiquadCoeffs lowShelf (double sr, double f, double Q, double gainDb)
    {
        f = std::min (f, sr * 0.49);
        auto A = std::pow (10.0, gainDb / 40.0);
        auto w = 2 * kPi * f / sr; auto c = std::cos (w); auto al = std::sin (w) / (2 * Q);
        auto t = 2 * std::sqrt (A) * al;
        return make (A * ((A + 1) - (A - 1) * c + t), 2 * A * ((A - 1) - (A + 1) * c),
                     A * ((A + 1) - (A - 1) * c - t), (A + 1) + (A - 1) * c + t,
                     -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - t);
    }
    static BiquadCoeffs highShelf (double sr, double f, double Q, double gainDb)
    {
        f = std::min (f, sr * 0.49);
        auto A = std::pow (10.0, gainDb / 40.0);
        auto w = 2 * kPi * f / sr; auto c = std::cos (w); auto al = std::sin (w) / (2 * Q);
        auto t = 2 * std::sqrt (A) * al;
        return make (A * ((A + 1) + (A - 1) * c + t), -2 * A * ((A - 1) + (A + 1) * c),
                     A * ((A + 1) + (A - 1) * c - t), (A + 1) - (A - 1) * c + t,
                     2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - t);
    }

    // respuesta en magnitud (lineal) a una frecuencia, para dibujar curvas
    double magnitude (double freq, double sr) const
    {
        auto w = 2 * kPi * freq / sr;
        std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2 * w);
        auto num = b0 + b1 * z1 + b2 * z2;
        auto den = 1.0 + a1 * z1 + a2 * z2;
        return std::abs (num / den);
    }
};

struct Biquad
{
    BiquadCoeffs c;
    double z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    void set (const BiquadCoeffs& n) { c = n; }
    inline float process (float xf)
    {
        const double x = xf;
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return (float) y;
    }
};

// ------------------------------------------------------------------ Linea de retardo con interpolacion Hermite
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;

    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 8) n <<= 1;
        buf.assign ((size_t) n, 0.f);
        mask = n - 1; w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.f); }
    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // lee 'd' muestras atras (d >= 1 ya que se lee despues de push)
    inline float read (float d) const
    {
        d = std::max (d, 1.0f);
        int   i = (int) d;
        float f = d - (float) i;
        auto at = [&] (int k) { return buf[(size_t) ((w - k) & mask)]; };
        float xm1 = at (i - 1 < 1 ? 1 : i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        float c = (x1 - xm1) * 0.5f;
        float v = x0 - x1;
        float ww = c + v;
        float a = ww + v + (x2 - x0) * 0.5f;
        float bn = ww + a;
        return ((a * f - bn) * f + c) * f + x0;
    }
    inline float readInt (int d) const { return buf[(size_t) ((w - d) & mask)]; }
};

// ------------------------------------------------------------------ Seguidor de pico simple (ataque/release)
struct PeakFollower
{
    float y = 0.f, a = 0.f, r = 0.f;
    void set (float attMs, float relMs, double sr) { a = timeCoef (attMs, sr); r = timeCoef (relMs, sr); }
    inline float process (float x)
    {
        x = std::abs (x);
        y = x > y ? a * y + (1 - a) * x : r * y + (1 - r) * x;
        return y;
    }
};

// Convierte un rango de enteros de pasos de smoothing
struct Smoothed
{
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> v;
    void prepare (double sr, double ms, float init) { v.reset (sr, ms * 0.001); v.setCurrentAndTargetValue (init); }
    void set (float t) { v.setTargetValue (t); }
    inline float next() { return v.getNextValue(); }
};
} // namespace vf
