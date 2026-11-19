#include "PluginEditor.h"

using namespace ui;

VoxForgeEditor::VoxForgeEditor (VoxForgeProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    auto& s = proc.apvts;

    // ---------------------------------------------------------- cabecera
    presetBox.addItemList (VoxForgeProcessor::presetNames(), 1);
    presetBox.setSelectedItemIndex (juce::jlimit (0, VoxForgeProcessor::presetNames().size() - 1, proc.currentPreset), juce::dontSendNotification);
    presetBox.onChange = [this] { proc.loadPreset (presetBox.getSelectedItemIndex()); };
    prevBtn.onClick = [this]
    {
        int n = presetBox.getNumItems(), i = (presetBox.getSelectedItemIndex() + n - 1) % n;
        presetBox.setSelectedItemIndex (i, juce::sendNotificationSync);
    };
    nextBtn.onClick = [this]
    {
        int n = presetBox.getNumItems(), i = (presetBox.getSelectedItemIndex() + 1) % n;
        presetBox.setSelectedItemIndex (i, juce::sendNotificationSync);
    };
    addAndMakeVisible (presetBox); addAndMakeVisible (prevBtn); addAndMakeVisible (nextBtn);

    const char* names[4] { "DYNAMICS", "EQ", "COLOR", "SPACE" };
    const juce::Colour accents[4] { cDyn, cEq, cColor, cSpace };
    for (int i = 0; i < 4; ++i)
    {
        pageBtn[i].setButtonText (names[i]);
        pageBtn[i].setClickingTogglesState (true);
        pageBtn[i].setRadioGroupId (101);
        pageBtn[i].setColour (juce::TextButton::buttonOnColourId, accents[i]);
        pageBtn[i].setColour (juce::TextButton::textColourOnId, juce::Colour (0xff101216));
        pageBtn[i].onClick = [this, i] { showPage (i); };
        addAndMakeVisible (pageBtn[i]);
        addChildComponent (pages[i]);
    }

    auto* ap = &proc.meters;
    mIn    = std::make_unique<LevelMeter> ([ap] { return ap->in.load(); },    LevelMeter::Level, "INPUT",  cDyn);
    mOut   = std::make_unique<LevelMeter> ([ap] { return ap->out.load(); },   LevelMeter::Level, "OUTPUT", cEq);
    mComp  = std::make_unique<LevelMeter> ([ap] { return ap->comp.load(); },  LevelMeter::Reduction, "COMP GR", cColor);
    mDeess = std::make_unique<LevelMeter> ([ap] { return ap->deess.load(); }, LevelMeter::Reduction, "DE-ESS",  cSpace);
    mRider = std::make_unique<LevelMeter> ([ap] { return ap->rider.load(); }, LevelMeter::Signed,    "RIDER",   cMaster);
    for (auto* m : { mIn.get(), mOut.get() }) addAndMakeVisible (m);
    mIn->setHelp (juce::String::fromUTF8 ("INPUT: nivel de entrada (pico) después de la ganancia de entrada. Intenta que no llegue al rojo."));
    mOut->setHelp (juce::String::fromUTF8 ("OUTPUT: nivel de salida final (pico). El limitador evita que pase del techo."));
    mComp->setHelp (juce::String::fromUTF8 ("COMP GR: cuántos dB está bajando el compresor en este momento (gain reduction). 3-6 dB suele ser un buen valor para voz."));
    mDeess->setHelp (juce::String::fromUTF8 ("DE-ESS: cuántos dB está reduciendo el de-esser en las sibilancias."));
    mRider->setHelp (juce::String::fromUTF8 ("RIDER: dB que el Vocal Rider está subiendo (derecha) o bajando (izquierda) el volumen."));
    presetBox.setTooltip (juce::String::fromUTF8 ("PRESETS: ajustes listos para distintos estilos de voz. Cargar uno reinicia los controles (conserva Input y Output)."));
    prevBtn.setTooltip (juce::String::fromUTF8 ("Preset anterior")); nextBtn.setTooltip (juce::String::fromUTF8 ("Preset siguiente"));
    pageBtn[0].setTooltip (juce::String::fromUTF8 ("DYNAMICS: Gate, De-Esser, Vocal Rider y Compressor (controlan el volumen y las sibilancias)."));
    pageBtn[1].setTooltip (juce::String::fromUTF8 ("EQ: ecualizador de 6 bandas y filtro Low Cut (controlan el tono)."));
    pageBtn[2].setTooltip (juce::String::fromUTF8 ("COLOR: Saturation, Air y Doubler (calidez, brillo y ancho)."));
    pageBtn[3].setTooltip (juce::String::fromUTF8 ("SPACE: Delay y Reverb (eco y espacio)."));

    hintLabel.setJustificationType (juce::Justification::centredLeft);
    hintLabel.setFont (juce::Font (juce::FontOptions (13.f)));
    hintLabel.setColour (juce::Label::textColourId, text);
    hintLabel.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (hintLabel);

    // ---------------------------------------------------------- pagina 0: dinamica
    gateP = std::make_unique<SectionPanel> (s, "Gate", cDyn, ID::gateOn, 5);
    gateP->addKnob (ID::gateThresh, "Threshold"); gateP->addKnob (ID::gateRange, "Range");
    gateP->addKnob (ID::gateAttack, "Attack");    gateP->addKnob (ID::gateHold, "Hold"); gateP->addKnob (ID::gateRelease, "Release");

    deessP = std::make_unique<SectionPanel> (s, "De-Esser", cDyn, ID::deessOn, 4);
    deessP->addKnob (ID::deessFreq, "Frequency"); deessP->addKnob (ID::deessThresh, "Threshold");
    deessP->addKnob (ID::deessRange, "Max Red."); deessP->addCombo (ID::deessMode, "Mode");

    riderP = std::make_unique<SectionPanel> (s, "Vocal Rider", cDyn, ID::riderOn, 3);
    riderP->addKnob (ID::riderTarget, "Target"); riderP->addKnob (ID::riderRange, "Range"); riderP->addKnob (ID::riderSpeed, "Speed");

    compP = std::make_unique<SectionPanel> (s, "Compressor", cDyn, ID::compOn, 10);
    compP->addCombo (ID::compMode, "Character"); compP->addKnob (ID::compThresh, "Threshold"); compP->addKnob (ID::compRatio, "Ratio");
    compP->addKnob (ID::compAttack, "Attack");   compP->addKnob (ID::compRelease, "Release"); compP->addKnob (ID::compKnee, "Knee");
    compP->addKnob (ID::compMakeup, "Makeup");   compP->addToggle (ID::compAuto, "Auto Gain"); compP->addKnob (ID::compScHpf, "SC HPF");
    compP->addKnob (ID::compMix, "Mix");

    for (auto* c : { gateP.get(), deessP.get(), riderP.get(), compP.get() }) pages[0].addAndMakeVisible (*c);

    // ---------------------------------------------------------- pagina 1: EQ
    eqDisplay = std::make_unique<EQDisplay> (proc);
    pages[1].addAndMakeVisible (*eqDisplay);
    eqPower.setButtonText ("EQ ON"); eqPower.setColour (juce::ToggleButton::tickColourId, cEq);
    eqPowerAtt = std::make_unique<ButtonAtt> (s, ID::eqOn, eqPower);
    pages[1].addAndMakeVisible (eqPower);
    eqHint.setText ("Arrastra los puntos: horizontal = frecuencia, vertical = ganancia.  Rueda = Q.  Doble clic = ganancia a 0.", juce::dontSendNotification);
    eqHint.setColour (juce::Label::textColourId, dim); eqHint.setFont (juce::Font (juce::FontOptions (12.f)));
    pages[1].addAndMakeVisible (eqHint);

    lowCutP = std::make_unique<SectionPanel> (s, "Low Cut", cEq, ID::hpfOn, 1);
    lowCutP->addKnob (ID::hpfFreq, "Freq"); lowCutP->addCombo (ID::hpfSlope, "Slope");
    pages[1].addAndMakeVisible (*lowCutP);
    const char* bn[6] { "1 Low Shelf", "2 Bell", "3 Bell", "4 Bell", "5 Bell", "6 High Shelf" };
    for (int i = 0; i < 6; ++i)
    {
        band[i] = std::make_unique<SectionPanel> (s, bn[i], cEq, vf::eqId (i, 0), 2);
        band[i]->addKnob (vf::eqId (i, 1), "Freq"); band[i]->addKnob (vf::eqId (i, 2), "Gain"); band[i]->addKnob (vf::eqId (i, 3), "Q");
        pages[1].addAndMakeVisible (*band[i]);
    }

    // ---------------------------------------------------------- pagina 2: color
    satP = std::make_unique<SectionPanel> (s, "Saturation", cColor, ID::satOn, 4);
    satP->addCombo (ID::satType, "Type"); satP->addKnob (ID::satDrive, "Drive"); satP->addKnob (ID::satTone, "Tone"); satP->addKnob (ID::satMix, "Mix");
    dblP = std::make_unique<SectionPanel> (s, "Doubler", cColor, ID::dblOn, 4);
    dblP->addKnob (ID::dblDelay, "Delay"); dblP->addKnob (ID::dblDepth, "Detune"); dblP->addKnob (ID::dblWidth, "Width"); dblP->addKnob (ID::dblMix, "Mix");
    airP = std::make_unique<SectionPanel> (s, "Air", cColor, ID::airOn, 2);
    airP->addKnob (ID::airGain, "Gain"); airP->addKnob (ID::airFreq, "Frequency");
    for (auto* c : { satP.get(), dblP.get(), airP.get() }) pages[2].addAndMakeVisible (*c);
    infoLabel.setText ("CADENA DE SENAL\n\nInput > Gate > Low Cut > De-Esser > Rider > EQ / Compresor (orden configurable) > Saturation > Air > Doubler > Delay + Reverb > Output > Width > Limiter > Dry/Wet",
                       juce::dontSendNotification);
    infoLabel.setColour (juce::Label::textColourId, dim); infoLabel.setFont (juce::Font (juce::FontOptions (13.f)));
    infoLabel.setJustificationType (juce::Justification::topLeft);
    pages[2].addAndMakeVisible (infoLabel);

    // ---------------------------------------------------------- pagina 3: espacio
    dlyP = std::make_unique<SectionPanel> (s, "Delay", cSpace, ID::dlyOn, 5);
    dlyP->addToggle (ID::dlySync, "Tempo Sync"); dlyP->addToggle (ID::dlyPingPong, "Ping-Pong");
    dlyNoteL = dlyP->addCombo (ID::dlyNoteL, "Note L");  dlyTimeL = dlyP->addKnob (ID::dlyTimeL, "Time L", true);
    dlyNoteR = dlyP->addCombo (ID::dlyNoteR, "Note R");  dlyTimeR = dlyP->addKnob (ID::dlyTimeR, "Time R", true);
    dlyP->addKnob (ID::dlyFeedback, "Feedback"); dlyP->addKnob (ID::dlyLowCut, "Low Cut"); dlyP->addKnob (ID::dlyHighCut, "High Cut");
    dlyP->addKnob (ID::dlyMod, "Mod"); dlyP->addKnob (ID::dlyDuck, "Duck"); dlyP->addKnob (ID::dlyMix, "Mix");

    revP = std::make_unique<SectionPanel> (s, "Reverb", cSpace, ID::revOn, 4);
    revP->addCombo (ID::revType, "Type"); revP->addKnob (ID::revPreDelay, "Pre-Delay"); revP->addKnob (ID::revSize, "Size"); revP->addKnob (ID::revDecay, "Decay");
    revP->addKnob (ID::revDamp, "Damping"); revP->addKnob (ID::revLowCut, "Low Cut"); revP->addKnob (ID::revHighCut, "High Cut"); revP->addKnob (ID::revWidth, "Width");
    revP->addKnob (ID::revMod, "Mod"); revP->addKnob (ID::revDuck, "Duck"); revP->addKnob (ID::revMix, "Mix");
    pages[3].addAndMakeVisible (*dlyP); pages[3].addAndMakeVisible (*revP);

    // ---------------------------------------------------------- barra master
    masterP = std::make_unique<SectionPanel> (s, "Master", cMaster, nullptr, 4);
    masterP->addKnob (ID::inGain, "Input"); masterP->addKnob (ID::outGain, "Output"); masterP->addKnob (ID::mix, "Dry/Wet"); masterP->addKnob (ID::width, "Width");
    limP = std::make_unique<SectionPanel> (s, "Limiter", cMaster, ID::limOn, 1);
    limP->addKnob (ID::limCeil, "Ceiling");
    orderCombo = std::make_unique<ComboControl> (s, ID::eqCompOrder, "EQ / Comp Order");
    addAndMakeVisible (*masterP); addAndMakeVisible (*limP); addAndMakeVisible (*orderCombo);
    for (auto* m : { mComp.get(), mDeess.get(), mRider.get() }) addAndMakeVisible (m);

    setResizable (true, true);
    setResizeLimits (840, 578, 1680, 1155);
    getConstrainer()->setFixedAspectRatio (1120.0 / 770.0);
    setSize (1120, 770);

    pageBtn[0].setToggleState (true, juce::dontSendNotification);
    showPage (0);
    updateDelayView();
    updateHint();
    startTimerHz (15);
}

VoxForgeEditor::~VoxForgeEditor() { setLookAndFeel (nullptr); }

void VoxForgeEditor::showPage (int i)
{
    currentPage = i;
    for (int k = 0; k < 4; ++k) pages[k].setVisible (k == i);
    pageBtn[i].setToggleState (true, juce::dontSendNotification);
}

void VoxForgeEditor::updateDelayView()
{
    int st = proc.apvts.getRawParameterValue (ID::dlySync)->load() > 0.5f ? 1 : 0;
    if (st == lastSyncState) return;
    lastSyncState = st;
    dlyNoteL->setVisible (st == 1); dlyNoteR->setVisible (st == 1);
    dlyTimeL->setVisible (st == 0); dlyTimeR->setVisible (st == 0);
}

void VoxForgeEditor::updateHint()
{
    juce::String t;
    auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    if (c != nullptr && (c == this || isParentOf (c)))
        for (; c != nullptr && c != this; c = c->getParentComponent())
            if (auto* tc = dynamic_cast<juce::TooltipClient*> (c))
            {
                auto s = tc->getTooltip();
                if (s.isNotEmpty()) { t = s; break; }
            }
    if (t.isEmpty()) t = juce::String::fromUTF8 ("Pasa el mouse sobre cualquier control para ver qué hace.");
    if (t != lastHint) { lastHint = t; hintLabel.setText (t, juce::dontSendNotification); }
}

void VoxForgeEditor::timerCallback()
{
    updateDelayView();
    updateHint();
}

void VoxForgeEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    auto head = getLocalBounds().removeFromTop (58).toFloat();
    g.setColour (Colour (0xff101216)); g.fillRect (head);
    g.setColour (text);
    g.setFont (juce::Font (juce::FontOptions (26.f, juce::Font::bold)));
    g.drawText ("VOXFORGE", 18, 6, 220, 32, juce::Justification::left);
    g.setColour (dim); g.setFont (juce::Font (juce::FontOptions (11.f)));
    g.drawText ("VOCAL PRODUCTION SUITE", 20, 34, 220, 16, juce::Justification::left);
    g.setColour (Colour (0xff101216)); g.fillRect (0, getHeight() - 32, getWidth(), 32);
    g.setColour (cDyn.withAlpha (0.6f)); g.fillRect (0, getHeight() - 32, getWidth(), 1);
}

void VoxForgeEditor::resized()
{
    auto r = getLocalBounds();
    auto head = r.removeFromTop (58);
    auto hintArea = r.removeFromBottom (32);
    hintLabel.setBounds (hintArea.reduced (14, 3));
    auto master = r.removeFromBottom (118);
    auto tabs = r.removeFromTop (36);
    auto area = r.reduced (6, 2);

    // cabecera
    auto h = head.reduced (10, 14);
    auto meters = h.removeFromRight (230);
    mIn->setBounds (meters.removeFromTop (14)); meters.removeFromTop (4); mOut->setBounds (meters.removeFromTop (14));
    h.removeFromLeft (230);
    prevBtn.setBounds (h.removeFromLeft (30)); h.removeFromLeft (4);
    presetBox.setBounds (h.removeFromLeft (260)); h.removeFromLeft (4);
    nextBtn.setBounds (h.removeFromLeft (30));

    // pestanas
    auto t = tabs.reduced (10, 4);
    for (int i = 0; i < 4; ++i) { pageBtn[i].setBounds (t.removeFromLeft (110)); t.removeFromLeft (6); }

    for (auto& pg : pages) pg.setBounds (area);
    const int W = area.getWidth(), H = area.getHeight();

    auto row = [] (juce::Rectangle<int> a, std::initializer_list<std::pair<juce::Component*, float>> items)
    {
        float total = 0.f; for (auto& it : items) total += it.second;
        int x = a.getX(), w = a.getWidth();
        for (auto& it : items)
        {
            int cw = (int) std::round (w * it.second / total);
            it.first->setBounds (x, a.getY(), cw, a.getHeight()); x += cw;
        }
    };

    // dinamica
    {
        int h1 = (int) (H * 0.52f);
        row ({ 0, 0, W, h1 }, { { gateP.get(), 0.38f }, { deessP.get(), 0.30f }, { riderP.get(), 0.32f } });
        compP->setBounds (0, h1, W, H - h1);
    }
    // EQ
    {
        eqPower.setBounds (0, 0, 80, 28);
        eqHint.setBounds (90, 0, W - 90, 28);
        int dh = (int) (H * 0.52f);
        eqDisplay->setBounds (0, 30, W, dh - 30);
        row ({ 0, dh + 4, W, H - dh - 4 }, { { lowCutP.get(), 0.13f }, { band[0].get(), 0.145f }, { band[1].get(), 0.145f }, { band[2].get(), 0.145f },
                                            { band[3].get(), 0.145f }, { band[4].get(), 0.145f }, { band[5].get(), 0.145f } });
    }
    // color
    {
        int h1 = H / 2;
        row ({ 0, 0, W, h1 }, { { satP.get(), 0.5f }, { dblP.get(), 0.5f } });
        airP->setBounds (0, h1, W / 2, H - h1);
        infoLabel.setBounds (W / 2 + 20, h1 + 14, W / 2 - 40, H - h1 - 20);
    }
    // espacio
    row ({ 0, 0, W, H }, { { dlyP.get(), 0.5f }, { revP.get(), 0.5f } });

    // master
    auto m = master.reduced (6, 2);
    int mw = m.getWidth();
    masterP->setBounds (m.removeFromLeft ((int) (mw * 0.36f)));
    limP->setBounds (m.removeFromLeft ((int) (mw * 0.15f)));
    orderCombo->setBounds (m.removeFromLeft ((int) (mw * 0.17f)).reduced (4, 8));
    auto mt = m.reduced (14, 26);
    int rh = mt.getHeight() / 3;
    mComp->setBounds (mt.removeFromTop (rh)); mDeess->setBounds (mt.removeFromTop (rh)); mRider->setBounds (mt.removeFromTop (rh));
}
