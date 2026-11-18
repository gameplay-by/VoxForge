#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// IDs de todos los parametros (una sola fuente de verdad)
namespace ID
{
#define VF_ID(name) inline constexpr const char* name = #name;
    // Globales
    VF_ID(inGain) VF_ID(outGain) VF_ID(mix) VF_ID(width) VF_ID(limOn) VF_ID(limCeil) VF_ID(eqCompOrder)
    // Gate
    VF_ID(gateOn) VF_ID(gateThresh) VF_ID(gateRange) VF_ID(gateAttack) VF_ID(gateHold) VF_ID(gateRelease)
    // Low cut
    VF_ID(hpfOn) VF_ID(hpfFreq) VF_ID(hpfSlope)
    // De-esser
    VF_ID(deessOn) VF_ID(deessFreq) VF_ID(deessThresh) VF_ID(deessRange) VF_ID(deessMode)
    // Vocal rider
    VF_ID(riderOn) VF_ID(riderTarget) VF_ID(riderRange) VF_ID(riderSpeed)
    // EQ (6 bandas: b1..b6)
    VF_ID(eqOn)
    VF_ID(b1On) VF_ID(b1Freq) VF_ID(b1Gain) VF_ID(b1Q)
    VF_ID(b2On) VF_ID(b2Freq) VF_ID(b2Gain) VF_ID(b2Q)
    VF_ID(b3On) VF_ID(b3Freq) VF_ID(b3Gain) VF_ID(b3Q)
    VF_ID(b4On) VF_ID(b4Freq) VF_ID(b4Gain) VF_ID(b4Q)
    VF_ID(b5On) VF_ID(b5Freq) VF_ID(b5Gain) VF_ID(b5Q)
    VF_ID(b6On) VF_ID(b6Freq) VF_ID(b6Gain) VF_ID(b6Q)
    // Compresor
    VF_ID(compOn) VF_ID(compMode) VF_ID(compThresh) VF_ID(compRatio) VF_ID(compAttack) VF_ID(compRelease)
    VF_ID(compKnee) VF_ID(compMakeup) VF_ID(compAuto) VF_ID(compScHpf) VF_ID(compMix)
    // Saturacion + Air
    VF_ID(satOn) VF_ID(satType) VF_ID(satDrive) VF_ID(satTone) VF_ID(satMix)
    VF_ID(airOn) VF_ID(airGain) VF_ID(airFreq)
    // Doubler
    VF_ID(dblOn) VF_ID(dblDelay) VF_ID(dblDepth) VF_ID(dblWidth) VF_ID(dblMix)
    // Delay
    VF_ID(dlyOn) VF_ID(dlySync) VF_ID(dlyTimeL) VF_ID(dlyTimeR) VF_ID(dlyNoteL) VF_ID(dlyNoteR)
    VF_ID(dlyFeedback) VF_ID(dlyPingPong) VF_ID(dlyLowCut) VF_ID(dlyHighCut) VF_ID(dlyMod) VF_ID(dlyDuck) VF_ID(dlyMix)
    // Reverb
    VF_ID(revOn) VF_ID(revType) VF_ID(revPreDelay) VF_ID(revSize) VF_ID(revDecay) VF_ID(revDamp)
    VF_ID(revLowCut) VF_ID(revHighCut) VF_ID(revWidth) VF_ID(revMod) VF_ID(revDuck) VF_ID(revMix)
#undef VF_ID
}

inline const juce::StringArray& delayNoteNames()
{
    static const juce::StringArray n { "1/32", "1/16T", "1/16", "1/16.", "1/8T", "1/8", "1/8.",
                                       "1/4T", "1/4", "1/4.", "1/2", "1/2.", "1/1" };
    return n;
}
// duracion en negras (beats)
inline float delayNoteBeats (int i)
{
    static const float b[] { 0.125f, 1.f / 6.f, 0.25f, 0.375f, 1.f / 3.f, 0.5f, 0.75f,
                             2.f / 3.f, 1.f, 1.5f, 2.f, 3.f, 4.f };
    return b[juce::jlimit (0, 12, i)];
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout L;

    auto F = [&] (const char* id, const char* name, float lo, float hi, float def,
                  float step = 0.01f, float skew = 1.f, const char* unit = "")
    {
        L.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
               NormalisableRange<float> (lo, hi, step, skew), def,
               AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto B = [&] (const char* id, const char* name, bool def)
    { L.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto C = [&] (const char* id, const char* name, StringArray items, int def)
    { L.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    // ---- Globales
    F (ID::inGain, "Input Gain", -24.f, 24.f, 0.f, 0.1f, 1.f, " dB");
    F (ID::outGain, "Output Gain", -24.f, 24.f, 0.f, 0.1f, 1.f, " dB");
    F (ID::mix, "Mix", 0.f, 100.f, 100.f, 0.1f, 1.f, " %");
    F (ID::width, "Width", 0.f, 200.f, 100.f, 1.f, 1.f, " %");
    B (ID::limOn, "Limiter", true);
    F (ID::limCeil, "Ceiling", -12.f, 0.f, -0.3f, 0.1f, 1.f, " dB");
    C (ID::eqCompOrder, "EQ/Comp Order", { "EQ > Comp", "Comp > EQ" }, 0);

    // ---- Gate
    B (ID::gateOn, "Gate", false);
    F (ID::gateThresh, "Threshold", -80.f, 0.f, -50.f, 0.1f, 1.f, " dB");
    F (ID::gateRange, "Range", -80.f, 0.f, -24.f, 0.1f, 1.f, " dB");
    F (ID::gateAttack, "Attack", 0.1f, 50.f, 1.f, 0.01f, 0.4f, " ms");
    F (ID::gateHold, "Hold", 0.f, 500.f, 40.f, 1.f, 0.5f, " ms");
    F (ID::gateRelease, "Release", 5.f, 1000.f, 120.f, 1.f, 0.4f, " ms");

    // ---- Low cut
    B (ID::hpfOn, "Low Cut", true);
    F (ID::hpfFreq, "Freq", 20.f, 600.f, 80.f, 0.1f, 0.4f, " Hz");
    C (ID::hpfSlope, "Slope", { "12 dB/oct", "24 dB/oct" }, 0);

    // ---- De-esser
    B (ID::deessOn, "De-Esser", true);
    F (ID::deessFreq, "Freq", 2500.f, 12000.f, 6500.f, 1.f, 0.5f, " Hz");
    F (ID::deessThresh, "Threshold", -60.f, 0.f, -28.f, 0.1f, 1.f, " dB");
    F (ID::deessRange, "Max Reduction", 0.f, 24.f, 8.f, 0.1f, 1.f, " dB");
    C (ID::deessMode, "Mode", { "Split-band", "Wideband" }, 0);

    // ---- Vocal rider
    B (ID::riderOn, "Vocal Rider", false);
    F (ID::riderTarget, "Target", -40.f, -6.f, -20.f, 0.1f, 1.f, " dB");
    F (ID::riderRange, "Range", 0.f, 15.f, 6.f, 0.1f, 1.f, " dB");
    F (ID::riderSpeed, "Speed", 0.f, 100.f, 40.f, 1.f, 1.f, " %");

    // ---- EQ
    B (ID::eqOn, "EQ", true);
    struct BandDef { const char *on, *fr, *ga, *q; float f, q0; };
    const BandDef bands[] {
        { ID::b1On, ID::b1Freq, ID::b1Gain, ID::b1Q, 120.f, 0.7f },
        { ID::b2On, ID::b2Freq, ID::b2Gain, ID::b2Q, 300.f, 1.0f },
        { ID::b3On, ID::b3Freq, ID::b3Gain, ID::b3Q, 900.f, 1.0f },
        { ID::b4On, ID::b4Freq, ID::b4Gain, ID::b4Q, 3000.f, 1.0f },
        { ID::b5On, ID::b5Freq, ID::b5Gain, ID::b5Q, 6000.f, 1.0f },
        { ID::b6On, ID::b6Freq, ID::b6Gain, ID::b6Q, 10000.f, 0.7f } };
    int n = 1;
    for (auto& b : bands)
    {
        B (b.on, ("Band " + String (n) + " On").toRawUTF8(), true);
        F (b.fr, ("Band " + String (n) + " Freq").toRawUTF8(), 20.f, 20000.f, b.f, 1.f, 0.3f, " Hz");
        F (b.ga, ("Band " + String (n) + " Gain").toRawUTF8(), -18.f, 18.f, 0.f, 0.1f, 1.f, " dB");
        F (b.q, ("Band " + String (n) + " Q").toRawUTF8(), 0.2f, 10.f, b.q0, 0.01f, 0.5f, "");
        ++n;
    }

    // ---- Compresor
    B (ID::compOn, "Compressor", true);
    C (ID::compMode, "Mode", { "Clean", "Opto", "FET" }, 1);
    F (ID::compThresh, "Threshold", -60.f, 0.f, -20.f, 0.1f, 1.f, " dB");
    F (ID::compRatio, "Ratio", 1.f, 20.f, 3.f, 0.1f, 0.5f, " :1");
    F (ID::compAttack, "Attack", 0.1f, 100.f, 10.f, 0.01f, 0.4f, " ms");
    F (ID::compRelease, "Release", 10.f, 1500.f, 150.f, 1.f, 0.4f, " ms");
    F (ID::compKnee, "Knee", 0.f, 24.f, 6.f, 0.1f, 1.f, " dB");
    F (ID::compMakeup, "Makeup", 0.f, 24.f, 0.f, 0.1f, 1.f, " dB");
    B (ID::compAuto, "Auto Makeup", true);
    F (ID::compScHpf, "SC HPF", 20.f, 500.f, 80.f, 1.f, 0.4f, " Hz");
    F (ID::compMix, "Mix", 0.f, 100.f, 100.f, 0.1f, 1.f, " %");

    // ---- Saturacion / Air
    B (ID::satOn, "Saturation", false);
    C (ID::satType, "Type", { "Tube", "Tape", "Diode" }, 0);
    F (ID::satDrive, "Drive", 0.f, 100.f, 25.f, 0.1f, 1.f, " %");
    F (ID::satTone, "Tone", 1500.f, 20000.f, 12000.f, 1.f, 0.4f, " Hz");
    F (ID::satMix, "Mix", 0.f, 100.f, 50.f, 0.1f, 1.f, " %");
    B (ID::airOn, "Air", false);
    F (ID::airGain, "Gain", -6.f, 12.f, 3.f, 0.1f, 1.f, " dB");
    F (ID::airFreq, "Freq", 6000.f, 16000.f, 11000.f, 1.f, 0.5f, " Hz");

    // ---- Doubler
    B (ID::dblOn, "Doubler", false);
    F (ID::dblDelay, "Delay", 5.f, 45.f, 20.f, 0.1f, 1.f, " ms");
    F (ID::dblDepth, "Detune", 0.f, 100.f, 40.f, 0.1f, 1.f, " %");
    F (ID::dblWidth, "Width", 0.f, 100.f, 80.f, 0.1f, 1.f, " %");
    F (ID::dblMix, "Mix", 0.f, 100.f, 30.f, 0.1f, 1.f, " %");

    // ---- Delay
    B (ID::dlyOn, "Delay", false);
    B (ID::dlySync, "Sync", true);
    F (ID::dlyTimeL, "Time L", 1.f, 2000.f, 250.f, 1.f, 0.4f, " ms");
    F (ID::dlyTimeR, "Time R", 1.f, 2000.f, 375.f, 1.f, 0.4f, " ms");
    C (ID::dlyNoteL, "Note L", delayNoteNames(), 8);
    C (ID::dlyNoteR, "Note R", delayNoteNames(), 6);
    F (ID::dlyFeedback, "Feedback", 0.f, 95.f, 30.f, 0.1f, 1.f, " %");
    B (ID::dlyPingPong, "Ping-Pong", false);
    F (ID::dlyLowCut, "Low Cut", 20.f, 2000.f, 150.f, 1.f, 0.4f, " Hz");
    F (ID::dlyHighCut, "High Cut", 1000.f, 20000.f, 6000.f, 1.f, 0.4f, " Hz");
    F (ID::dlyMod, "Mod", 0.f, 100.f, 10.f, 0.1f, 1.f, " %");
    F (ID::dlyDuck, "Duck", 0.f, 100.f, 50.f, 0.1f, 1.f, " %");
    F (ID::dlyMix, "Mix", 0.f, 100.f, 20.f, 0.1f, 1.f, " %");

    // ---- Reverb
    B (ID::revOn, "Reverb", false);
    C (ID::revType, "Type", { "Room", "Plate", "Chamber", "Hall", "Cathedral" }, 1);
    F (ID::revPreDelay, "Pre-Delay", 0.f, 250.f, 20.f, 0.1f, 0.5f, " ms");
    F (ID::revSize, "Size", 0.f, 100.f, 50.f, 0.1f, 1.f, " %");
    F (ID::revDecay, "Decay", 0.1f, 10.f, 1.8f, 0.01f, 0.4f, " s");
    F (ID::revDamp, "Damping", 1000.f, 20000.f, 7000.f, 1.f, 0.4f, " Hz");
    F (ID::revLowCut, "Low Cut", 20.f, 1000.f, 120.f, 1.f, 0.4f, " Hz");
    F (ID::revHighCut, "High Cut", 1000.f, 20000.f, 12000.f, 1.f, 0.4f, " Hz");
    F (ID::revWidth, "Width", 0.f, 100.f, 100.f, 0.1f, 1.f, " %");
    F (ID::revMod, "Mod", 0.f, 100.f, 30.f, 0.1f, 1.f, " %");
    F (ID::revDuck, "Duck", 0.f, 100.f, 30.f, 0.1f, 1.f, " %");
    F (ID::revMix, "Mix", 0.f, 100.f, 18.f, 0.1f, 1.f, " %");

    return L;
}
