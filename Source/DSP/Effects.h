#pragma once
#include "DSPUtils.h"
#include "../Params.h"

namespace vf
{
// ------------------------------------------------------------------ Saturacion (Tube / Tape / Diode)
class Saturator
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& b : tone) b.reset(); for (auto& b : dc) b.reset(); }
    void setParams (int t, float drivePct, float toneHz, float mixPct)
    {
        type = t;
        pre = dbToGain (drivePct * 0.3f);           // 0..30 dB
        comp = 1.f / std::sqrt (pre);
        mix = mixPct * 0.01f;
        auto lp = BiquadCoeffs::lowpass (sr, t == 1 ? std::min (toneHz, 14000.f) : toneHz, 0.7071);
        auto hp = BiquadCoeffs::highpass (sr, 12.0, 0.7071);
        for (auto& b : tone) b.set (lp);
        for (auto& b : dc) b.set (hp);
    }
    void process (float* d, int n, int ch)
    {
        auto& tf = tone[(size_t) ch]; auto& df = dc[(size_t) ch];
        for (int i = 0; i < n; ++i)
        {
            float x = d[i], v = x * pre, y;
            switch (type)
            {
                case 0:  y = std::tanh (v + 0.25f) - std::tanh (0.25f); break;               // tubo asimetrico (armonicos pares)
                case 1:  y = std::tanh (v); break;                                          // cinta, simetrica y suave
                default: y = v / (1.f + std::abs (v)); break;                               // diodo / soft clip
            }
            y = df.process (y) * comp;
            y = tf.process (y);
            d[i] = x + (y - x) * mix;
        }
    }
private:
    double sr = 44100; int type = 0; float pre = 1, comp = 1, mix = 0.5f;
    Biquad tone[2], dc[2];
};

// ------------------------------------------------------------------ Doubler / dimension (voces moduladas)
class Doubler
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& d : line) d.prepare ((int) (0.12 * sr));
        for (int i = 0; i < 4; ++i) phase[i] = 0.25f * (float) i;
        reset();
    }
    void reset() { for (auto& d : line) d.clear(); }
    void setParams (float delayMs, float depthPct, float widthPct, float mixPct)
    {
        base = delayMs; depth = depthPct * 0.01f * 2.5f; width = widthPct * 0.01f; mix = mixPct * 0.01f;
    }
    // l/r in-place; suma las voces dobladas a la senal original
    void process (float* l, float* r, int n)
    {
        static const float rates[4] { 0.31f, 0.43f, 0.57f, 0.71f };
        static const float offs[4]  { 0.80f, 1.00f, 1.25f, 1.50f };
        for (int i = 0; i < n; ++i)
        {
            float m = r ? 0.5f * (l[i] + r[i]) : l[i];
            float wl = 0, wr = 0;
            for (int v = 0; v < 4; ++v)
            {
                line[v].push (m);
                phase[v] += rates[v] / (float) sr; if (phase[v] >= 1.f) phase[v] -= 1.f;
                float dMs = base * offs[v] + depth * std::sin (6.2831853f * phase[v]);
                float s = line[v].read (dMs * 0.001f * (float) sr);
                if (v & 1) { wr += s * (0.5f + 0.5f * width); wl += s * (0.5f - 0.5f * width); }
                else       { wl += s * (0.5f + 0.5f * width); wr += s * (0.5f - 0.5f * width); }
            }
            l[i] += wl * 0.7f * mix;
            if (r) r[i] += wr * 0.7f * mix;
        }
    }
private:
    double sr = 44100; DelayLine line[4]; float phase[4] {}; float base = 20, depth = 1, width = 0.8f, mix = 0.3f;
};

// ------------------------------------------------------------------ Delay estereo (sync, ping-pong, filtros, mod, ducking)
class StereoDelay
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& d : line) d.prepare ((int) (2.2 * sr));
        for (auto& s : timeSm) s.prepare (sr, 80.0, 250.f * 0.001f * (float) sr);
        duck.set (5.f, 180.f, sr);
        reset();
    }
    void reset()
    {
        for (auto& d : line) d.clear();
        for (auto& b : hp) b.reset();
        for (auto& b : lp) b.reset();
        fbState[0] = fbState[1] = 0.f; duck.y = 0.f;
    }
    void setParams (float timeLms, float timeRms, float feedbackPct, bool pingPong, float lowCut, float highCut,
                    float modPct, float duckPct, float mixPct)
    {
        timeSm[0].set (timeLms * 0.001f * (float) sr);
        timeSm[1].set (timeRms * 0.001f * (float) sr);
        fb = std::min (feedbackPct * 0.01f, 0.95f); pp = pingPong; modDepth = modPct * 0.01f * 0.004f * (float) sr;
        duckAmt = duckPct * 0.01f; mix = mixPct * 0.01f;
        auto h = BiquadCoeffs::highpass (sr, lowCut, 0.7071), l = BiquadCoeffs::lowpass (sr, highCut, 0.7071);
        for (auto& b : hp) b.set (h);
        for (auto& b : lp) b.set (l);
    }
    void process (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            float inL = l[i], inR = r ? r[i] : l[i];
            float mono = 0.5f * (inL + inR);
            lfo += 0.6f / (float) sr; if (lfo >= 1.f) lfo -= 1.f;
            float m = modDepth * std::sin (6.2831853f * lfo);

            float dL = line[0].read (std::max (2.f, timeSm[0].next() + m));
            float dR = line[1].read (std::max (2.f, timeSm[1].next() - m));

            float wL, wR;
            if (pp) { wL = mono + fb * dR; wR = fb * dL; }
            else    { wL = inL + fb * dL;  wR = inR + fb * dR; }
            wL = lp[0].process (hp[0].process (wL));
            wR = lp[1].process (hp[1].process (wR));
            line[0].push (std::tanh (wL));   // tanh limita la realimentacion
            line[1].push (std::tanh (wR));

            float env = duck.process (mono);
            float dg = 1.f - duckAmt * juce::jlimit (0.f, 1.f, env * 4.f);
            l[i] += dL * dg * mix;
            if (r) r[i] += dR * dg * mix;
        }
    }
private:
    double sr = 44100; DelayLine line[2]; Smoothed timeSm[2]; Biquad hp[2], lp[2]; PeakFollower duck;
    float fb = 0.3f, modDepth = 0, duckAmt = 0.5f, mix = 0.2f, lfo = 0, fbState[2] {}; bool pp = false;
};

// ------------------------------------------------------------------ Reverb FDN de 8 lineas (Room/Plate/Chamber/Hall/Cathedral)
class FDNReverb
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        int maxLen = (int) (0.5 * sr);
        for (auto& d : line) d.prepare (maxLen);
        pre[0].prepare ((int) (0.3 * sr)); pre[1].prepare ((int) (0.3 * sr));
        static const int ap[4] { 142, 107, 379, 277 };
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k)
            {
                int len = (int) std::round ((ap[k] + c * 13) * sr / 44100.0);
                apBuf[c][k].assign ((size_t) len, 0.f); apPos[c][k] = 0;
            }
        for (int i = 0; i < 8; ++i) { lenSm[i].prepare (sr, 120.0, 1000.f); lfoPh[i] = 0.125f * (float) i; }
        duck.set (5.f, 200.f, sr);
        reset();
    }
    void reset()
    {
        for (auto& d : line) d.clear();
        for (auto& d : pre) d.clear();
        for (auto& c : apBuf) for (auto& b : c) std::fill (b.begin(), b.end(), 0.f);
        for (auto& f : dampState) f = 0.f;
        for (auto& b : wetHp) b.reset(); for (auto& b : wetLp) b.reset();
        duck.y = 0.f;
    }

    void setParams (int type, float preMs, float sizePct, float decaySec, float dampHz, float lowCut, float highCut,
                    float widthPct, float modPct, float duckPct, float mixPct)
    {
        // por tipo: escala de longitudes, difusion, sesgo de amortiguacion, multiplicador de decay
        static const float scale[5] { 0.55f, 0.85f, 0.95f, 1.35f, 1.90f };
        static const float diff[5]  { 0.55f, 0.75f, 0.65f, 0.70f, 0.72f };
        static const float damp[5]  { 0.70f, 1.20f, 0.90f, 0.85f, 0.75f };
        static const float base[8]  { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 61.9f, 71.3f, 79.1f };
        type = juce::jlimit (0, 4, type);
        float sz = 0.5f + sizePct * 0.01f * 1.5f;             // 0.5x .. 2.0x
        for (int i = 0; i < 8; ++i)
        {
            float len = base[i] * 0.001f * (float) sr * scale[type] * sz;
            len = std::min (len, 0.40f * (float) sr);
            lenSm[i].set (len);
            targetLen[i] = len;
        }
        rt60 = decaySec; diffusion = diff[type];
        dampFc = std::min (dampHz * damp[type], 20000.f);
        dampA = std::exp (-2.f * (float) kPi * dampFc / (float) sr);
        preSamples = preMs * 0.001f * (float) sr;
        width = widthPct * 0.01f; modDepth = modPct * 0.01f * 0.0004f * (float) sr;
        duckAmt = duckPct * 0.01f; mix = mixPct * 0.01f;
        auto h = BiquadCoeffs::highpass (sr, lowCut, 0.7071), l = BiquadCoeffs::lowpass (sr, highCut, 0.7071);
        for (auto& b : wetHp) b.set (h);
        for (auto& b : wetLp) b.set (l);
    }

    void process (float* l, float* r, int n)
    {
        static const float outL[8] { 1, -1, 1, -1, 1, -1, 1, -1 };
        static const float outR[8] { 1, 1, -1, -1, 1, 1, -1, -1 };
        static const float rates[8] { 0.11f, 0.17f, 0.23f, 0.29f, 0.13f, 0.19f, 0.31f, 0.37f };

        // ganancia de realimentacion por linea (RT60), calculada una vez por bloque
        float gk[8];
        for (int k = 0; k < 8; ++k)
            gk[k] = std::pow (10.f, -3.f * lenSm[k].v.getTargetValue() / ((float) sr * rt60));

        for (int i = 0; i < n; ++i)
        {
            float inL = l[i], inR = r ? r[i] : l[i];
            pre[0].push (inL); pre[1].push (inR);
            float xl = pre[0].read (std::max (1.f, preSamples + 1.f));
            float xr = pre[1].read (std::max (1.f, preSamples + 1.f));
            xl = allpass (0, xl); xr = allpass (1, xr);

            float d[8], v[8];
            for (int k = 0; k < 8; ++k)
            {
                lfoPh[k] += rates[k] / (float) sr; if (lfoPh[k] >= 1.f) lfoPh[k] -= 1.f;
                float len = lenSm[k].next() + modDepth * std::sin (6.2831853f * lfoPh[k]);
                d[k] = line[k].read (std::max (4.f, len));
                dampState[k] = (1.f - dampA) * d[k] + dampA * dampState[k];
                v[k] = dampState[k] * gk[k];
            }
            // Hadamard 8x8 (ortogonal => realimentacion sin perdidas, el decay lo da 'g')
            for (int s = 1; s < 8; s <<= 1)
                for (int a = 0; a < 8; a += s * 2)
                    for (int j = a; j < a + s; ++j) { float p = v[j], q = v[j + s]; v[j] = p + q; v[j + s] = p - q; }
            const float norm = 0.35355339f;
            for (int k = 0; k < 8; ++k)
            {
                float in = (k & 1) ? xr : xl;
                line[k].push (v[k] * norm + in * 0.5f);
            }

            float wl = 0, wr = 0;
            for (int k = 0; k < 8; ++k) { wl += d[k] * outL[k]; wr += d[k] * outR[k]; }
            wl *= 0.35f; wr *= 0.35f;
            // ancho (M/S)
            float M = 0.5f * (wl + wr), S = 0.5f * (wl - wr) * width;
            wl = wetLp[0].process (wetHp[0].process (M + S));
            wr = wetLp[1].process (wetHp[1].process (M - S));

            float env = duck.process (0.5f * (inL + inR));
            float dg = 1.f - duckAmt * juce::jlimit (0.f, 1.f, env * 4.f);
            l[i] += wl * dg * mix * 2.f;
            if (r) r[i] += wr * dg * mix * 2.f;
        }
    }

private:
    float allpass (int c, float x)
    {
        for (int k = 0; k < 4; ++k)
        {
            auto& b = apBuf[c][k]; int& p = apPos[c][k];
            float v = b[(size_t) p];
            float y = v - diffusion * x;
            b[(size_t) p] = x + diffusion * v;
            if (++p >= (int) b.size()) p = 0;
            x = y;
        }
        return x;
    }

    double sr = 44100; int type = 1;
    DelayLine line[8], pre[2]; Smoothed lenSm[8]; float targetLen[8] {}; float dampState[8] {}; float lfoPh[8] {};
    std::vector<float> apBuf[2][4]; int apPos[2][4] {};
    Biquad wetHp[2], wetLp[2]; PeakFollower duck;
    float rt60 = 1.8f, diffusion = 0.7f, dampFc = 7000.f, dampA = 0.f, preSamples = 0.f, width = 1.f, modDepth = 0.f,
          duckAmt = 0.3f, mix = 0.18f;
};
} // namespace vf
