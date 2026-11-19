#define _USE_MATH_DEFINES
#include <cmath>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <chrono>
#include <random>

static int failures = 0;
#define CHECK(cond, msg) do { bool ok_ = (cond); printf("  [%s] %s\n", ok_ ? "OK " : "FAIL", msg); if (! ok_) ++failures; } while (0)

static void setP (VoxForgeProcessor& p, const char* id, float v)
{ auto* r = p.apvts.getParameter (id); r->setValueNotifyingHost (r->convertTo0to1 (v)); }

static void bareChain (VoxForgeProcessor& p)   // todo apagado
{
    p.loadPreset (0);
    for (auto* id : { ID::gateOn, ID::hpfOn, ID::deessOn, ID::riderOn, ID::eqOn, ID::compOn, ID::satOn, ID::airOn,
                      ID::dblOn, ID::dlyOn, ID::revOn, ID::limOn })
        setP (p, id, 0.f);
}

static double dbf (double x) { return 20.0 * std::log10 (std::max (x, 1e-9)); }

// procesa un buffer mono->estereo (misma senal en L y R) en bloques de 'blk'
static juce::AudioBuffer<float> run (VoxForgeProcessor& p, const std::vector<float>& in, int blk = 480)
{
    juce::AudioBuffer<float> out (2, (int) in.size());
    juce::MidiBuffer m;
    for (int o = 0; o < (int) in.size(); o += blk)
    {
        int n = std::min (blk, (int) in.size() - o);
        juce::AudioBuffer<float> b (2, n);
        for (int c = 0; c < 2; ++c) std::copy (in.begin() + o, in.begin() + o + n, b.getWritePointer (c));
        p.processBlock (b, m);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, o, b, c, 0, n);
    }
    return out;
}

static double rmsDb (const juce::AudioBuffer<float>& b, int from, int to)
{
    double s = 0; for (int i = from; i < to; ++i) s += b.getSample (0, i) * b.getSample (0, i);
    return dbf (std::sqrt (s / std::max (1, to - from)));
}
static bool finiteBuf (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i)
        if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}
static std::vector<float> sine (double f, double dbfs, int n, double sr)
{ std::vector<float> v ((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = (float) (std::pow (10.0, dbfs / 20) * std::sin (2 * M_PI * f * i / sr)); return v; }

// senal tipo voz: armonicos con envolvente silabica + rafagas de "ssss" + ruido de fondo
static std::vector<float> voice (int n, double sr)
{
    std::vector<float> v ((size_t) n); std::mt19937 rng (1); std::normal_distribution<float> nd (0, 1);
    float hp = 0;
    for (int i = 0; i < n; ++i)
    {
        double t = i / sr, env = std::pow (std::max (0.0, std::sin (2 * M_PI * 1.5 * t)), 2.0);
        double f0 = 180 + 30 * std::sin (2 * M_PI * 0.7 * t), s = 0;
        for (int h = 1; h <= 12; ++h) s += std::sin (2 * M_PI * f0 * h * t) / h;
        float nz = nd (rng); float hpn = nz - hp; hp = nz;           // ruido agudo
        bool ess = std::fmod (t, 2.0) > 1.4 && std::fmod (t, 2.0) < 1.6;
        v[(size_t) i] = (float) (0.25 * env * s + (ess ? 0.12f * hpn : 0.f) + 0.0005f * nd (rng));
    }
    return v;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 48000;
    VoxForgeProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, 480);
    proc.prepareToPlay (sr, 480);

    printf("== 1. Todos los presets: sin NaN, sin clipping, niveles razonables\n");
    auto vox = voice ((int) (6 * sr), sr);
    double inRms = 0; { double s = 0; for (auto x : vox) s += x * x; inRms = dbf (std::sqrt (s / vox.size())); }
    for (int i = 0; i < VoxForgeProcessor::presetNames().size(); ++i)
    {
        proc.loadPreset (i); proc.prepareToPlay (sr, 480);
        auto o = run (proc, vox);
        float pk = o.getMagnitude (0, o.getNumSamples());
        double r = rmsDb (o, 0, o.getNumSamples());
        char msg[200]; snprintf (msg, sizeof msg, "%-28s in %.1f dBFS RMS -> out %.1f dBFS RMS, pico %.1f dBFS", VoxForgeProcessor::presetNames()[i].toRawUTF8(), inRms, r, dbf (pk));
        CHECK (finiteBuf (o) && pk < 1.05f && r > -60.0, msg);
    }

    printf("== 2. EQ: +12 dB en banda 3 (900 Hz)\n");
    bareChain (proc); setP (proc, ID::eqOn, 1); setP (proc, ID::b3Freq, 900); setP (proc, ID::b3Gain, 12); setP (proc, ID::b3Q, 1.0f);
    proc.prepareToPlay (sr, 480);
    { auto o = run (proc, sine (900, -30, (int) sr, sr)); double g = rmsDb (o, 24000, 48000) - rmsDb (o, 24000, 48000) + (rmsDb (o, 24000, 48000) - (-30 - 3.01));
      char m[100]; snprintf (m, sizeof m, "ganancia medida %.2f dB (esperado +12)", g); CHECK (std::abs (g - 12.0) < 0.5, m); }
    { auto o = run (proc, sine (100, -30, (int) sr, sr)); double g = rmsDb (o, 24000, 48000) - (-30 - 3.01);
      char m[100]; snprintf (m, sizeof m, "a 100 Hz casi sin efecto: %.2f dB", g); CHECK (std::abs (g) < 1.0, m); }

    printf("== 3. Compresor: 1 kHz a -6 dBFS, thr -20, 4:1, sin makeup => GR ~10.5 dB\n");
    bareChain (proc); setP (proc, ID::compOn, 1); setP (proc, ID::compMode, 0); setP (proc, ID::compThresh, -20); setP (proc, ID::compRatio, 4);
    setP (proc, ID::compAttack, 1); setP (proc, ID::compRelease, 100); setP (proc, ID::compKnee, 0); setP (proc, ID::compAuto, 0); setP (proc, ID::compScHpf, 20);
    proc.prepareToPlay (sr, 480);
    { auto o = run (proc, sine (1000, -6, (int) (2 * sr), sr)); double outR = rmsDb (o, 72000, 96000), expect = -6 - 3.01 - 10.5;
      char m[120]; snprintf (m, sizeof m, "nivel salida %.2f dBFS RMS (esperado %.2f), GR meter %.1f dB", outR, expect, proc.meters.comp.load());
      CHECK (std::abs (outR - expect) < 1.2, m); }

    printf("== 4. Gate: ruido a -70 dBFS con threshold -50 y range -24\n");
    bareChain (proc); setP (proc, ID::gateOn, 1); setP (proc, ID::gateThresh, -50); setP (proc, ID::gateRange, -24); proc.prepareToPlay (sr, 480);
    { std::mt19937 rng (3); std::normal_distribution<float> nd (0, 1); std::vector<float> n ((size_t) sr); for (auto& x : n) x = 0.000316f * nd (rng);
      auto o = run (proc, n); double a = rmsDb (o, 24000, 48000); double b = dbf (0.000316);
      char m[100]; snprintf (m, sizeof m, "atenuacion %.1f dB (esperado ~24)", b - a); CHECK (std::abs ((b - a) - 24.0) < 3.0, m); }

    printf("== 5. Delay sincronizado 1/4 a 120 BPM => eco a 500 ms\n");
    bareChain (proc); setP (proc, ID::dlyOn, 1); setP (proc, ID::dlySync, 1); setP (proc, ID::dlyNoteL, 8); setP (proc, ID::dlyNoteR, 8);
    setP (proc, ID::dlyFeedback, 0); setP (proc, ID::dlyMix, 100); setP (proc, ID::dlyLowCut, 20); setP (proc, ID::dlyHighCut, 20000); setP (proc, ID::dlyMod, 0);
    proc.prepareToPlay (sr, 480);
    { std::vector<float> imp ((int) sr, 0.f); imp[100] = 0.5f; auto o = run (proc, imp);
      int pos = 0; float best = 0; for (int i = 1000; i < o.getNumSamples(); ++i) if (std::abs (o.getSample (0, i)) > best) { best = std::abs (o.getSample (0, i)); pos = i; }
      double ms = (pos - 100) * 1000.0 / sr; char m[100]; snprintf (m, sizeof m, "eco a %.1f ms (esperado 500)", ms); CHECK (std::abs (ms - 500) < 3.0, m); }

    printf("== 6. Reverb: tiempo de decaimiento (decay param = 1.8 s) y estabilidad\n");
    bareChain (proc); setP (proc, ID::revOn, 1); setP (proc, ID::revType, 1); setP (proc, ID::revDecay, 1.8f); setP (proc, ID::revMix, 100); setP (proc, ID::revDuck, 0);
    setP (proc, ID::revDamp, 20000); setP (proc, ID::revHighCut, 20000); setP (proc, ID::revLowCut, 20); setP (proc, ID::revPreDelay, 0); setP (proc, ID::revMod, 0);
    proc.prepareToPlay (sr, 480);
    { int N = (int) (8 * sr); std::vector<float> imp ((size_t) N, 0.f); imp[0] = 0.5f; auto o = run (proc, imp);
      std::vector<double> e ((size_t) N); double acc = 0; for (int i = N - 1; i >= 0; --i) { double s = o.getSample (0, i); acc += s * s; e[(size_t) i] = acc; }
      auto tAt = [&] (double db) { for (int i = 0; i < N; ++i) if (dbf (std::sqrt (e[(size_t) i] / e[0])) < db) return i / sr; return 8.0; };
      double t60 = (tAt (-25) - tAt (-5)) * 3.0; double peak = o.getMagnitude (0, 0, N);
      char m[160]; snprintf (m, sizeof m, "RT60 estimado %.2f s (param 1.8), pico de salida %.2f", t60, peak);
      CHECK (t60 > 1.2 && t60 < 2.6 && finiteBuf (o), m);
      // estereo: L y R decorrelados
      double d = 0, s = 0; for (int i = 0; i < N; ++i) { double l = o.getSample (0, i), r = o.getSample (1, i); d += (l - r) * (l - r); s += l * l; }
      char m2[100]; snprintf (m2, sizeof m2, "cola estereo decorrelada (L-R / L = %.1f dB)", dbf (std::sqrt (d / s))); CHECK (d / s > 0.3, m2); }
    setP (proc, ID::revDecay, 10); setP (proc, ID::revSize, 100); setP (proc, ID::revType, 4); proc.prepareToPlay (sr, 480);
    { std::vector<float> n = voice ((int) (10 * sr), sr); auto o = run (proc, n); CHECK (finiteBuf (o) && o.getMagnitude (0, o.getNumSamples()) < 20.f, "decay 10 s + Cathedral 100% estable (sin explosion)"); }

    printf("== 7. Mono -> estereo y tamanos de bloque raros\n");
    { VoxForgeProcessor mono; mono.setPlayConfigDetails (1, 2, sr, 333); mono.prepareToPlay (sr, 333); mono.loadPreset (1);
      juce::AudioBuffer<float> b (2, 333); juce::MidiBuffer m; bool ok = true;
      for (int k = 0; k < 50; ++k) { for (int i = 0; i < 333; ++i) b.setSample (0, i, 0.1f * std::sin (0.05f * (float) (i + k * 333))); b.clear (1, 0, 333); mono.processBlock (b, m);
          for (int c = 0; c < 2; ++c) for (int i = 0; i < 333; ++i) if (! std::isfinite (b.getSample (c, i))) ok = false; }
      CHECK (ok && b.getMagnitude (1, 0, 333) > 0.f, "mono in / stereo out: ambos canales con senal valida"); }
    { VoxForgeProcessor big; big.setPlayConfigDetails (2, 2, sr, 128); big.prepareToPlay (sr, 128); big.loadPreset (1);
      auto o = run (big, vox, 1024); CHECK (finiteBuf (o), "bloque (1024) mayor que el prepareToPlay (128) funciona"); }

    printf("== 8. Rendimiento: preset 'Sueno de Estadio' (casi todo encendido), 44.1k-96k\n");
    for (double rate : { 44100.0, 96000.0 })
    {
        VoxForgeProcessor heavy; heavy.setPlayConfigDetails (2, 2, rate, 512); heavy.prepareToPlay (rate, 512); heavy.loadPreset (8);
        setP (heavy, ID::satOn, 1); setP (heavy, ID::riderOn, 1); setP (heavy, ID::gateOn, 1);
        auto v = voice ((int) (10 * rate), rate); auto t0 = std::chrono::steady_clock::now(); auto o = run (heavy, v, 512);
        double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        char m[120]; snprintf (m, sizeof m, "%.0f Hz: 10 s de audio en %.2f s  (CPU ~%.1f%% de un nucleo)", rate, secs, 10.0 * 0 + secs / 10.0 * 100.0);
        CHECK (finiteBuf (o) && secs < 10.0, m);
    }

    if (auto* dir = std::getenv ("VF_SNAPSHOT_DIR"))   // capturas de la interfaz (opcional)
    {
        VoxForgeProcessor ui; ui.setPlayConfigDetails (2, 2, sr, 480); ui.prepareToPlay (sr, 480); ui.loadPreset (1);
        std::unique_ptr<juce::AudioProcessorEditor> ed (ui.createEditor());
        auto* e = static_cast<VoxForgeEditor*> (ed.get());
        for (int pg = 0; pg < 4; ++pg)
        {
            e->showPage (pg);
            auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 1.0f);
            juce::File f = juce::File (dir).getChildFile ("page" + juce::String (pg) + ".png");
            juce::FileOutputStream os (f); os.setPosition (0); os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
    }

    printf("\n%s (%d fallos)\n", failures == 0 ? "TODO OK" : "HAY FALLOS", failures);
    return failures;
}
