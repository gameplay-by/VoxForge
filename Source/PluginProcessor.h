#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include "DSP/DSPUtils.h"
#include "DSP/Gate.h"
#include "DSP/Compressor.h"
#include "DSP/Effects.h"
#include "DSP/EQ.h"

class VoxForgeProcessor : public juce::AudioProcessor
{
public:
    VoxForgeProcessor();
    ~VoxForgeProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VoxForge"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- presets (gestionados por el editor)
    static const juce::StringArray& presetNames();
    void loadPreset (int index);
    int currentPreset = 0;

    juce::AudioProcessorValueTreeState apvts;

    struct Meters
    {
        std::atomic<float> in { -100.f }, out { -100.f }, comp { 0.f }, deess { 0.f }, rider { 0.f };
        std::atomic<bool>  gateOpen { true };
    } meters;

private:
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    bool  b (const char* id) const { return p (id) > 0.5f; }
    void  processChunk (float* L, float* R, const float* dryL, const float* dryR, int n);
    void  updateEQ();

    double sr = 44100.0;
    int maxBlock = 512;
    juce::AudioBuffer<float> dry;

    vf::Gate gate; vf::LowCut lowCut; vf::DeEsser deesser; vf::VocalRider rider; vf::ParametricEQ eq;
    vf::Compressor comp; vf::Saturator sat; vf::Doubler doubler; vf::StereoDelay delay; vf::FDNReverb reverb;
    vf::Biquad air[2];
    juce::dsp::Limiter<float> limiter;

    bool prevOn[9] {};
    double bpm = 120.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxForgeProcessor)
};
