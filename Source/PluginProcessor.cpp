#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace vf;

VoxForgeProcessor::VoxForgeProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VOXFORGE", createParameterLayout())
{
}

bool VoxForgeProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto out = l.getMainOutputChannelSet(), in = l.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in == out) return true;
    return in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo();
}

void VoxForgeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; maxBlock = std::max (samplesPerBlock, 64);
    dry.setSize (2, maxBlock);
    gate.prepare (sr); lowCut.prepare (sr); deesser.prepare (sr); rider.prepare (sr); eq.prepare (sr);
    comp.prepare (sr); sat.prepare (sr); doubler.prepare (sr); delay.prepare (sr); reverb.prepare (sr);
    for (auto& a : air) a.reset();

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, 2 };
    limiter.prepare (spec); limiter.setRelease (80.f); limiter.reset();
    for (auto& o : prevOn) o = false;
}

void VoxForgeProcessor::updateEQ()
{
    for (int i = 0; i < 6; ++i)
    {
        float f = p (eqId (i, 1)), g = p (eqId (i, 2)), q = p (eqId (i, 3)); bool on = b (eqId (i, 0));
        eq.setBand (i, on, f, q, g);
    }
}

static float peakDb (const float* a, const float* b2, int n)
{
    float m = 0.f;
    for (int i = 0; i < n; ++i) { m = std::max (m, std::abs (a[i])); if (b2) m = std::max (m, std::abs (b2[i])); }
    return gainToDb (m);
}

void VoxForgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    if (outCh == 0 || total == 0) return;

    if (outCh >= 2 && inCh == 1) buffer.copyFrom (1, 0, buffer, 0, 0, total);   // mono -> estereo

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto t = pos->getBpm()) if (*t > 20.0) bpm = *t;

    float* L = buffer.getWritePointer (0);
    float* R = outCh >= 2 ? buffer.getWritePointer (1) : nullptr;

    for (int off = 0; off < total; off += maxBlock)
    {
        int n = std::min (maxBlock, total - off);
        dry.copyFrom (0, 0, L + off, n);
        if (R) dry.copyFrom (1, 0, R + off, n);
        processChunk (L + off, R ? R + off : nullptr, dry.getReadPointer (0), R ? dry.getReadPointer (1) : nullptr, n);
    }
}

void VoxForgeProcessor::processChunk (float* L, float* R, const float* dryL, const float* dryR, int n)
{
    auto edge = [&] (int slot, bool on) { bool r = on && ! prevOn[slot]; prevOn[slot] = on; return r; };

    // --- ganancia de entrada
    const float inG = dbToGain (p (ID::inGain));
    for (int i = 0; i < n; ++i) { L[i] *= inG; if (R) R[i] *= inG; }
    meters.in = peakDb (L, R, n);

    // --- gate
    bool on = b (ID::gateOn);
    if (edge (0, on)) gate.reset();
    if (on) { gate.setParams (p (ID::gateThresh), p (ID::gateRange), p (ID::gateAttack), p (ID::gateHold), p (ID::gateRelease));
              gate.process (L, R, n); meters.gateOpen = gate.isOpen(); }
    else meters.gateOpen = true;

    // --- low cut
    on = b (ID::hpfOn);
    if (edge (1, on)) lowCut.reset();
    if (on) { lowCut.setParams (p (ID::hpfFreq), (int) p (ID::hpfSlope) == 1);
              lowCut.process (L, n, 0); if (R) lowCut.process (R, n, 1); }

    // --- de-esser
    on = b (ID::deessOn);
    if (edge (2, on)) deesser.reset();
    if (on) { deesser.setParams (p (ID::deessFreq), p (ID::deessThresh), p (ID::deessRange), (int) p (ID::deessMode) == 1);
              deesser.process (L, R, n); meters.deess = deesser.getReductionDb(); }
    else meters.deess = 0.f;

    // --- vocal rider
    on = b (ID::riderOn);
    if (edge (3, on)) rider.reset();
    if (on) { rider.setParams (p (ID::riderTarget), p (ID::riderRange), p (ID::riderSpeed));
              rider.process (L, R, n); meters.rider = rider.getGainDb(); }
    else meters.rider = 0.f;

    // --- EQ y compresor (orden seleccionable)
    auto doEQ = [&]
    {
        if (! b (ID::eqOn)) return;
        updateEQ();
        eq.process (L, n, 0); if (R) eq.process (R, n, 1);
    };
    auto doComp = [&]
    {
        bool c = b (ID::compOn);
        if (edge (4, c)) comp.reset();
        if (! c) { meters.comp = 0.f; return; }
        comp.setParams ((int) p (ID::compMode), p (ID::compThresh), p (ID::compRatio), p (ID::compAttack), p (ID::compRelease),
                        p (ID::compKnee), p (ID::compMakeup), b (ID::compAuto), p (ID::compScHpf), p (ID::compMix));
        comp.process (L, R, n);
        meters.comp = comp.getReductionDb();
    };
    if ((int) p (ID::eqCompOrder) == 1) { doComp(); doEQ(); } else { doEQ(); doComp(); }

    // --- saturacion
    on = b (ID::satOn);
    if (edge (5, on)) sat.reset();
    if (on) { sat.setParams ((int) p (ID::satType), p (ID::satDrive), p (ID::satTone), p (ID::satMix));
              sat.process (L, n, 0); if (R) sat.process (R, n, 1); }

    // --- air (high shelf)
    if (b (ID::airOn))
    {
        auto c = BiquadCoeffs::highShelf (sr, p (ID::airFreq), 0.6, p (ID::airGain));
        air[0].set (c); air[1].set (c);
        for (int i = 0; i < n; ++i) L[i] = air[0].process (L[i]);
        if (R) for (int i = 0; i < n; ++i) R[i] = air[1].process (R[i]);
    }

    // --- doubler
    on = b (ID::dblOn);
    if (edge (6, on)) doubler.reset();
    if (on) { doubler.setParams (p (ID::dblDelay), p (ID::dblDepth), p (ID::dblWidth), p (ID::dblMix));
              doubler.process (L, R, n); }

    // --- delay
    on = b (ID::dlyOn);
    if (edge (7, on)) delay.reset();
    if (on)
    {
        float tL = p (ID::dlyTimeL), tR = p (ID::dlyTimeR);
        if (b (ID::dlySync))
        {
            float msPerBeat = (float) (60000.0 / bpm);
            tL = delayNoteBeats ((int) p (ID::dlyNoteL)) * msPerBeat;
            tR = delayNoteBeats ((int) p (ID::dlyNoteR)) * msPerBeat;
        }
        tL = juce::jlimit (1.f, 2000.f, tL); tR = juce::jlimit (1.f, 2000.f, tR);
        delay.setParams (tL, tR, p (ID::dlyFeedback), b (ID::dlyPingPong), p (ID::dlyLowCut), p (ID::dlyHighCut),
                         p (ID::dlyMod), p (ID::dlyDuck), p (ID::dlyMix));
        delay.process (L, R, n);
    }

    // --- reverb
    on = b (ID::revOn);
    if (edge (8, on)) reverb.reset();
    if (on)
    {
        reverb.setParams ((int) p (ID::revType), p (ID::revPreDelay), p (ID::revSize), p (ID::revDecay), p (ID::revDamp),
                          p (ID::revLowCut), p (ID::revHighCut), p (ID::revWidth), p (ID::revMod), p (ID::revDuck), p (ID::revMix));
        reverb.process (L, R, n);
    }

    // --- salida: ganancia, ancho, limitador
    const float outG = dbToGain (p (ID::outGain));
    for (int i = 0; i < n; ++i) { L[i] *= outG; if (R) R[i] *= outG; }

    if (R)
    {
        float w = p (ID::width) * 0.01f;
        if (std::abs (w - 1.f) > 0.001f)
            for (int i = 0; i < n; ++i)
            {
                float M = 0.5f * (L[i] + R[i]), S = 0.5f * (L[i] - R[i]) * w;
                L[i] = M + S; R[i] = M - S;
            }
    }

    if (b (ID::limOn))
    {
        limiter.setThreshold (p (ID::limCeil));
        float* ptrs[2] { L, R };
        juce::dsp::AudioBlock<float> blk (ptrs, R ? 2u : 1u, (size_t) n);
        limiter.process (juce::dsp::ProcessContextReplacing<float> (blk));

        // tope duro de seguridad: el techo nunca se supera
        const float ceil = dbToGain (p (ID::limCeil));
        for (int i = 0; i < n; ++i) { L[i] = juce::jlimit (-ceil, ceil, L[i]); if (R) R[i] = juce::jlimit (-ceil, ceil, R[i]); }
    }

    // --- mezcla global dry/wet
    float mix = p (ID::mix) * 0.01f;
    if (mix < 0.999f)
        for (int i = 0; i < n; ++i)
        {
            L[i] = dryL[i] + (L[i] - dryL[i]) * mix;
            if (R) R[i] = dryR[i] + (R[i] - dryR[i]) * mix;
        }

    meters.out = peakDb (L, R, n);
}

// ------------------------------------------------------------------ estado
void VoxForgeProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void VoxForgeProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            currentPreset = (int) vt.getProperty ("preset", 0);
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* VoxForgeProcessor::createEditor() { return new VoxForgeEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VoxForgeProcessor(); }

// ------------------------------------------------------------------ presets
namespace
{
struct Preset { const char* name; std::vector<std::pair<const char*, float>> v; };

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> P {
        { "Init", {} },
        { "Lead Vocal - Pop Moderno", {
            { ID::hpfFreq, 90 }, { ID::deessThresh, -30 }, { ID::deessRange, 9 },
            { ID::riderOn, 1 }, { ID::riderTarget, -20 }, { ID::riderRange, 5 },
            { ID::b2Freq, 300 }, { ID::b2Gain, -2.5f }, { ID::b2Q, 1.2f },
            { ID::b4Freq, 3000 }, { ID::b4Gain, 2.0f }, { ID::b6Gain, 3.0f },
            { ID::compMode, 1 }, { ID::compThresh, -22 }, { ID::compRatio, 3.5f }, { ID::compAttack, 12 }, { ID::compRelease, 140 }, { ID::compKnee, 8 },
            { ID::satOn, 1 }, { ID::satType, 0 }, { ID::satDrive, 20 }, { ID::satMix, 35 }, { ID::airOn, 1 }, { ID::airGain, 3 },
            { ID::dlyOn, 1 }, { ID::dlyNoteL, 5 }, { ID::dlyNoteR, 5 }, { ID::dlyFeedback, 25 }, { ID::dlyMix, 12 }, { ID::dlyDuck, 60 }, { ID::dlyLowCut, 200 }, { ID::dlyHighCut, 5000 },
            { ID::revOn, 1 }, { ID::revType, 1 }, { ID::revDecay, 1.6f }, { ID::revPreDelay, 30 }, { ID::revMix, 14 } } },
        { "Rap - Apretado y Presente", {
            { ID::hpfFreq, 100 }, { ID::hpfSlope, 1 }, { ID::gateOn, 1 }, { ID::gateThresh, -48 },
            { ID::deessThresh, -26 }, { ID::deessRange, 10 },
            { ID::b2Freq, 250 }, { ID::b2Gain, -3 }, { ID::b4Freq, 4000 }, { ID::b4Gain, 3 }, { ID::b5Freq, 7500 }, { ID::b5Gain, 1.5f },
            { ID::compMode, 2 }, { ID::compThresh, -24 }, { ID::compRatio, 5 }, { ID::compAttack, 6 }, { ID::compRelease, 90 }, { ID::compKnee, 3 },
            { ID::satOn, 1 }, { ID::satType, 1 }, { ID::satDrive, 30 }, { ID::satMix, 40 },
            { ID::dlyOn, 1 }, { ID::dlyNoteL, 8 }, { ID::dlyNoteR, 8 }, { ID::dlyPingPong, 1 }, { ID::dlyFeedback, 20 }, { ID::dlyMix, 10 },
            { ID::revOn, 1 }, { ID::revType, 0 }, { ID::revDecay, 0.8f }, { ID::revMix, 8 } } },
        { "Rock - Crudo y Agresivo", {
            { ID::hpfFreq, 110 }, { ID::deessThresh, -27 },
            { ID::b3Freq, 900 }, { ID::b3Gain, -2 }, { ID::b4Freq, 2500 }, { ID::b4Gain, 3.5f }, { ID::b6Gain, 2 },
            { ID::compMode, 2 }, { ID::compThresh, -26 }, { ID::compRatio, 6 }, { ID::compAttack, 4 }, { ID::compRelease, 80 },
            { ID::satOn, 1 }, { ID::satType, 2 }, { ID::satDrive, 45 }, { ID::satMix, 45 },
            { ID::revOn, 1 }, { ID::revType, 2 }, { ID::revDecay, 1.2f }, { ID::revMix, 12 } } },
        { "Balada Calida", {
            { ID::hpfFreq, 70 }, { ID::b1Freq, 120 }, { ID::b1Gain, 2 }, { ID::b4Gain, 1 },
            { ID::compMode, 1 }, { ID::compThresh, -18 }, { ID::compRatio, 2.5f }, { ID::compRelease, 250 },
            { ID::satOn, 1 }, { ID::satType, 1 }, { ID::satDrive, 18 }, { ID::satMix, 30 }, { ID::airOn, 1 }, { ID::airGain, 2 },
            { ID::dlyOn, 1 }, { ID::dlyNoteL, 8 }, { ID::dlyNoteR, 8 }, { ID::dlyFeedback, 22 }, { ID::dlyMix, 10 },
            { ID::revOn, 1 }, { ID::revType, 3 }, { ID::revDecay, 2.8f }, { ID::revPreDelay, 40 }, { ID::revMix, 22 } } },
        { "Podcast / Locucion", {
            { ID::hpfFreq, 90 }, { ID::gateOn, 1 }, { ID::gateThresh, -45 }, { ID::gateRange, -18 },
            { ID::riderOn, 1 }, { ID::riderTarget, -18 }, { ID::riderRange, 6 },
            { ID::b1Freq, 100 }, { ID::b1Gain, 2 }, { ID::b2Freq, 250 }, { ID::b2Gain, -2 }, { ID::b4Freq, 4000 }, { ID::b4Gain, 2.5f },
            { ID::compMode, 1 }, { ID::compThresh, -20 }, { ID::compRatio, 3 } } },
        { "Close Mic Intimo", {
            { ID::hpfFreq, 80 }, { ID::deessThresh, -32 }, { ID::deessRange, 12 },
            { ID::compMode, 0 }, { ID::compThresh, -20 }, { ID::compRatio, 2 }, { ID::compAttack, 15 }, { ID::compRelease, 200 },
            { ID::airOn, 1 }, { ID::airGain, 4 }, { ID::revOn, 1 }, { ID::revType, 0 }, { ID::revDecay, 0.7f }, { ID::revMix, 6 } } },
        { "Bus Armonias / Coros", {
            { ID::hpfFreq, 120 }, { ID::compMode, 0 }, { ID::compThresh, -18 }, { ID::compRatio, 2 }, { ID::compAttack, 20 }, { ID::compRelease, 200 }, { ID::compMix, 70 },
            { ID::dblOn, 1 }, { ID::dblMix, 25 }, { ID::revOn, 1 }, { ID::revType, 1 }, { ID::revDecay, 2.2f }, { ID::revMix, 25 } } },
        { "Sueno de Estadio (Chorus)", {
            { ID::hpfFreq, 100 }, { ID::dblOn, 1 }, { ID::dblMix, 35 }, { ID::airOn, 1 },
            { ID::dlyOn, 1 }, { ID::dlyNoteL, 5 }, { ID::dlyNoteR, 6 }, { ID::dlyPingPong, 1 }, { ID::dlyFeedback, 35 }, { ID::dlyMix, 18 },
            { ID::revOn, 1 }, { ID::revType, 3 }, { ID::revDecay, 3.5f }, { ID::revSize, 70 }, { ID::revMix, 30 } } },
        { "Telefono / Lo-Fi", {
            { ID::hpfFreq, 400 }, { ID::hpfSlope, 1 }, { ID::b4Freq, 1500 }, { ID::b4Gain, 6 }, { ID::b6Freq, 3500 }, { ID::b6Gain, -18 },
            { ID::satOn, 1 }, { ID::satType, 2 }, { ID::satDrive, 60 }, { ID::satMix, 70 }, { ID::compMode, 2 }, { ID::compRatio, 8 } } },
    };
    return P;
}
}

const juce::StringArray& VoxForgeProcessor::presetNames()
{
    static juce::StringArray n = [] { juce::StringArray a; for (auto& p : presets()) a.add (p.name); return a; }();
    return n;
}

void VoxForgeProcessor::loadPreset (int index)
{
    index = juce::jlimit (0, (int) presets().size() - 1, index);
    currentPreset = index;
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            auto id = rp->paramID;
            if (id == ID::inGain || id == ID::outGain) continue;     // conserva tus niveles
            rp->setValueNotifyingHost (rp->getDefaultValue());
        }
    for (auto& kv : presets()[(size_t) index].v)
        if (auto* rp = apvts.getParameter (kv.first))
            rp->setValueNotifyingHost (rp->convertTo0to1 (kv.second));
}
