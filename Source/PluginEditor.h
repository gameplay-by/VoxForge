#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Help.h"

namespace ui
{
using juce::Colour;
const Colour bg      { 0xff14161a };
const Colour panel   { 0xff1d2026 };
const Colour panel2  { 0xff262a31 };
const Colour text    { 0xffe6e9ee };
const Colour dim     { 0xff8a92a0 };
const Colour cDyn    { 0xff4fc3f7 };
const Colour cEq     { 0xff81e6a3 };
const Colour cColor  { 0xffffb74d };
const Colour cSpace  { 0xffba8cff };
const Colour cMaster { 0xffff7a8a };

// ---------------------------------------------------------------- Look & Feel
class VFLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VFLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, bg);
        setColour (juce::Label::textColourId, text);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, Colour (0x00000000));
        setColour (juce::ComboBox::backgroundColourId, panel2);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::outlineColourId, Colour (0xff3a404a));
        setColour (juce::ComboBox::arrowColourId, dim);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Colour (0xff3a404a));
        setColour (juce::TextButton::buttonColourId, panel2);
        setColour (juce::TextButton::buttonOnColourId, Colour (0xff3a404a));
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, text);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.f);
        float radius = std::min (std::min (b.getWidth(), b.getHeight()) * 0.5f, 36.f);
        auto c = b.getCentre();
        const float lw = 4.f, arcR = radius - lw * 0.5f;

        juce::Path track; track.addCentredArc (c.x, c.y, arcR, arcR, 0.f, startAngle, endAngle, true);
        g.setColour (Colour (0xff2f343d));
        g.strokePath (track, juce::PathStrokeType (lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        float angle = startAngle + pos * (endAngle - startAngle);
        float from = startAngle;
        if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
            from = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);
        juce::Path v; v.addCentredArc (c.x, c.y, arcR, arcR, 0.f, std::min (from, angle), std::max (from, angle), true);
        g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (v, juce::PathStrokeType (lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (panel2);
        g.fillEllipse (c.x - (radius - 7.f), c.y - (radius - 7.f), 2.f * (radius - 7.f), 2.f * (radius - 7.f));
        juce::Path p; p.addRoundedRectangle (-1.5f, -(radius - 8.f), 3.f, 9.f, 1.5f);
        g.setColour (text);
        g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& bt, bool hl, bool) override
    {
        auto accent = bt.findColour (juce::ToggleButton::tickColourId);
        auto r = bt.getLocalBounds().toFloat();
        if (bt.getComponentID() == "power")
        {
            auto d = r.withSizeKeepingCentre (14.f, 14.f);
            g.setColour (bt.getToggleState() ? accent : Colour (0xff3a404a));
            g.fillEllipse (d);
            g.setColour (bt.getToggleState() ? accent.brighter (0.6f).withAlpha (0.5f) : Colour (0xff555c68));
            g.drawEllipse (d.expanded (2.f), 1.2f);
            return;
        }
        r = r.reduced (3.f, 4.f);
        g.setColour (bt.getToggleState() ? accent.withAlpha (0.85f) : panel2);
        g.fillRoundedRectangle (r, 6.f);
        g.setColour (hl ? accent : Colour (0xff3a404a));
        g.drawRoundedRectangle (r, 6.f, 1.f);
        g.setColour (bt.getToggleState() ? Colour (0xff101216) : text);
        g.setFont (juce::Font (juce::FontOptions (12.f, juce::Font::bold)));
        g.drawText (bt.getButtonText(), r.toNearestInt(), juce::Justification::centred);
    }
};

// ---------------------------------------------------------------- controles
using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

class KnobControl : public juce::Component, public juce::SettableTooltipClient
{
public:
    KnobControl (juce::AudioProcessorValueTreeState& s, const char* id, const juce::String& name, Colour accent)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        slider.setPopupDisplayEnabled (false, false, nullptr);
        label.setText (name, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::Font (juce::FontOptions (11.5f)));
        label.setColour (juce::Label::textColourId, dim);
        addAndMakeVisible (slider); addAndMakeVisible (label);
        att = std::make_unique<SliderAtt> (s, id, slider);
        auto tip = helpFor (id); if (tip.isEmpty()) tip = name;
        setTooltip (tip); slider.setTooltip (tip); label.setTooltip (tip);
    }
    // etiqueta + perilla + valor forman un bloque compacto centrado en la celda
    void resized() override
    {
        auto r = getLocalBounds();
        auto b = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), 120), juce::jmin (r.getHeight(), 116));
        label.setBounds (b.removeFromTop (15)); slider.setBounds (b);
    }
private:
    juce::Slider slider; juce::Label label; std::unique_ptr<SliderAtt> att;
};

class ComboControl : public juce::Component, public juce::SettableTooltipClient
{
public:
    ComboControl (juce::AudioProcessorValueTreeState& s, const char* id, const juce::String& name)
    {
        label.setText (name, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::Font (juce::FontOptions (11.5f)));
        label.setColour (juce::Label::textColourId, dim);
        if (auto* pc = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id))) box.addItemList (pc->choices, 1);
        addAndMakeVisible (label); addAndMakeVisible (box);
        att = std::make_unique<ComboAtt> (s, id, box);
        auto tip = helpFor (id); if (tip.isEmpty()) tip = name;
        setTooltip (tip); box.setTooltip (tip); label.setTooltip (tip);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (6, 0);
        int top = juce::jmax (0, (r.getHeight() - 116) / 2);          // misma altura de etiqueta que las perillas
        label.setBounds (r.getX(), r.getY() + top, r.getWidth(), 15);
        box.setBounds (r.getX(), juce::jmin (r.getY() + top + 44, r.getBottom() - 26), r.getWidth(), 26);
    }
private:
    juce::Label label; juce::ComboBox box; std::unique_ptr<ComboAtt> att;
};

class ToggleControl : public juce::Component, public juce::SettableTooltipClient
{
public:
    ToggleControl (juce::AudioProcessorValueTreeState& s, const char* id, const juce::String& name, Colour accent)
    {
        bt.setButtonText (name);
        bt.setColour (juce::ToggleButton::tickColourId, accent);
        addAndMakeVisible (bt);
        att = std::make_unique<ButtonAtt> (s, id, bt);
        auto tip = helpFor (id); if (tip.isEmpty()) tip = name;
        setTooltip (tip); bt.setTooltip (tip);
    }
    void resized() override
    {
        int top = juce::jmax (0, (getHeight() - 116) / 2);
        bt.setBounds (6, top + 15 + 42 - 17, getWidth() - 12, 34);
    }
private:
    juce::ToggleButton bt; std::unique_ptr<ButtonAtt> att;
};

// Panel con titulo, boton de encendido opcional y cuadricula de controles
class SectionPanel : public juce::Component, public juce::SettableTooltipClient
{
public:
    SectionPanel (juce::AudioProcessorValueTreeState& s, const juce::String& t, Colour c, const char* powerId = nullptr, int columns = 3)
        : apvts (s), title (t), accent (c), cols (columns)
    {
        if (powerId != nullptr)
        {
            power = std::make_unique<juce::ToggleButton>();
            power->setComponentID ("power");
            power->setColour (juce::ToggleButton::tickColourId, accent);
            addAndMakeVisible (*power);
            powerAtt = std::make_unique<ButtonAtt> (apvts, powerId, *power);
            auto tip = helpFor (powerId);
            if (tip.isNotEmpty()) { setTooltip (tip); power->setTooltip (tip); }
        }
    }
    juce::Component* addKnob (const char* id, const juce::String& name, bool sharePrev = false)
    { return add (std::make_unique<KnobControl> (apvts, id, name, accent), sharePrev); }
    juce::Component* addCombo (const char* id, const juce::String& name, bool sharePrev = false)
    { return add (std::make_unique<ComboControl> (apvts, id, name), sharePrev); }
    juce::Component* addToggle (const char* id, const juce::String& name, bool sharePrev = false)
    { return add (std::make_unique<ToggleControl> (apvts, id, name, accent), sharePrev); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (3.f);
        g.setColour (panel); g.fillRoundedRectangle (r, 8.f);
        g.setColour (accent.withAlpha (0.55f)); g.fillRoundedRectangle (r.removeFromTop (3.f), 2.f);
        g.setColour (text);
        g.setFont (juce::Font (juce::FontOptions (13.5f, juce::Font::bold)));
        g.drawText (title.toUpperCase(), 32, 8, getWidth() - 40, 20, juce::Justification::left);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (6);
        auto head = r.removeFromTop (28);
        if (power) power->setBounds (head.removeFromLeft (28).reduced (4));
        if (cells <= 0) return;
        int rows = (cells + cols - 1) / cols;
        float cw = (float) r.getWidth() / (float) cols, ch = (float) r.getHeight() / (float) rows;
        for (auto& it : items)
        {
            int col = it.cell % cols, row = it.cell / cols;
            it.comp->setBounds (juce::Rectangle<float> (r.getX() + col * cw, r.getY() + row * ch, cw, ch).toNearestInt());
        }
    }
private:
    struct Item { std::unique_ptr<juce::Component> comp; int cell; };
    juce::Component* add (std::unique_ptr<juce::Component> c, bool sharePrev)
    {
        int cell = sharePrev && cells > 0 ? cells - 1 : cells++;
        auto* raw = c.get(); addAndMakeVisible (*raw);
        items.push_back ({ std::move (c), cell });
        return raw;
    }
    juce::AudioProcessorValueTreeState& apvts;
    juce::String title; Colour accent; int cols; int cells = 0;
    std::unique_ptr<juce::ToggleButton> power; std::unique_ptr<ButtonAtt> powerAtt;
    std::vector<Item> items;
};

// ---------------------------------------------------------------- medidores
class LevelMeter : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    enum Type { Level, Reduction, Signed };
    LevelMeter (std::function<float()> src, Type t, const juce::String& n, Colour c)
        : source (std::move (src)), type (t), name (n), colour (c) { shown = (t == Level ? -100.f : 0.f); startTimerHz (30); }
    void setHelp (const juce::String& h) { setTooltip (h); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (dim); g.setFont (juce::Font (juce::FontOptions (11.f)));
        g.drawText (name, r.removeFromLeft (58.f), juce::Justification::centredLeft);
        r = r.reduced (0.f, 3.f);
        g.setColour (Colour (0xff2a2f38)); g.fillRoundedRectangle (r, 3.f);
        g.setColour (colour);
        if (type == Level)
        {
            float f = juce::jlimit (0.f, 1.f, (shown + 60.f) / 60.f);
            g.setColour (shown > -1.f ? Colour (0xffff5252) : colour);
            g.fillRoundedRectangle (r.withWidth (r.getWidth() * f), 3.f);
        }
        else if (type == Reduction)
        {
            float f = juce::jlimit (0.f, 1.f, std::abs (shown) / 18.f);
            g.fillRoundedRectangle (r.withWidth (r.getWidth() * f), 3.f);
        }
        else
        {
            float f = juce::jlimit (-1.f, 1.f, shown / 12.f), cx = r.getCentreX();
            float w = std::abs (f) * r.getWidth() * 0.5f;
            g.fillRoundedRectangle (f >= 0 ? juce::Rectangle<float> (cx, r.getY(), w, r.getHeight())
                                           : juce::Rectangle<float> (cx - w, r.getY(), w, r.getHeight()), 2.f);
            g.setColour (dim); g.drawVerticalLine ((int) cx, r.getY(), r.getBottom());
        }
    }
private:
    void timerCallback() override
    {
        float v = source();
        if (type == Level) shown = v > shown ? v : std::max (v, shown - 1.8f);
        else               shown = shown * 0.7f + v * 0.3f;
        repaint();
    }
    std::function<float()> source; Type type; juce::String name; Colour colour; float shown = 0.f;
};

// ---------------------------------------------------------------- Display de EQ interactivo
class EQDisplay : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit EQDisplay (VoxForgeProcessor& p) : proc (p)
    {
        setTooltip (juce::String::fromUTF8 ("CURVA DE EQ: arrastra cada punto (1 a 6). Horizontal = frecuencia, vertical = ganancia (sube/baja). Rueda del mouse = Q (ancho). Doble clic = ganancia a 0."));
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (Colour (0xff101216)); g.fillRoundedRectangle (b, 8.f);
        const float w = b.getWidth(), h = b.getHeight();

        g.setFont (juce::Font (juce::FontOptions (10.5f)));
        for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f })
        {
            float x = freqToX (f, w);
            g.setColour (Colour (0xff23272e)); g.drawVerticalLine ((int) x, 0.f, h);
            g.setColour (dim); g.drawText (f >= 1000.f ? juce::String (f / 1000.f) + "k" : juce::String ((int) f), (int) x + 3, (int) h - 16, 40, 14, juce::Justification::left);
        }
        for (int db : { -12, -6, 0, 6, 12 })
        {
            float y = dbToY ((float) db, h);
            g.setColour (db == 0 ? Colour (0xff3a404a) : Colour (0xff23272e)); g.drawHorizontalLine ((int) y, 0.f, w);
            g.setColour (dim); g.drawText (juce::String (db), 4, (int) y - 12, 30, 12, juce::Justification::left);
        }

        const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
        vf::BiquadCoeffs bc[6]; bool on[6];
        for (int i = 0; i < 6; ++i)
        {
            on[i] = val (vf::eqId (i, 0)) > 0.5f;
            bc[i] = vf::eqBandCoeffs (i, sr, val (vf::eqId (i, 1)), val (vf::eqId (i, 3)), val (vf::eqId (i, 2)));
        }
        const bool eqOn = val (ID::eqOn) > 0.5f, hpfOn = val (ID::hpfOn) > 0.5f, steep = val (ID::hpfSlope) > 0.5f;
        auto h1 = vf::BiquadCoeffs::highpass (sr, val (ID::hpfFreq), steep ? 0.5412 : 0.7071);
        auto h2 = vf::BiquadCoeffs::highpass (sr, val (ID::hpfFreq), 1.3065);

        juce::Path curve; curve.startNewSubPath (0.f, dbToY (0.f, h));
        for (int x = 0; x <= (int) w; x += 2)
        {
            double f = xToFreq ((float) x, w), mag = 1.0;
            if (eqOn) for (int i = 0; i < 6; ++i) if (on[i]) mag *= bc[i].magnitude (f, sr);
            if (hpfOn) { mag *= h1.magnitude (f, sr); if (steep) mag *= h2.magnitude (f, sr); }
            float db = juce::jlimit (-30.f, 30.f, (float) (20.0 * std::log10 (std::max (mag, 1.0e-6))));
            curve.lineTo ((float) x, dbToY (db, h));
        }
        juce::Path fill (curve); fill.lineTo (w, dbToY (0.f, h)); fill.closeSubPath();
        g.setColour (ui::cEq.withAlpha (0.12f)); g.fillPath (fill);
        g.setColour (ui::cEq); g.strokePath (curve, juce::PathStrokeType (2.f));

        static const Colour cols[6] { Colour (0xffff8a80), Colour (0xffffd180), Colour (0xfffff176), Colour (0xff81e6a3), Colour (0xff80d8ff), Colour (0xffb39ddb) };
        for (int i = 0; i < 6; ++i)
        {
            auto pt = handlePos (i, w, h);
            float a = (on[i] && eqOn) ? 1.f : 0.35f;
            g.setColour (cols[i].withAlpha (a)); g.fillEllipse (pt.x - 8.f, pt.y - 8.f, 16.f, 16.f);
            if (i == dragBand) { g.setColour (juce::Colours::white); g.drawEllipse (pt.x - 10.f, pt.y - 10.f, 20.f, 20.f, 1.5f); }
            g.setColour (Colour (0xff101216)); g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
            g.drawText (juce::String (i + 1), juce::Rectangle<float> (pt.x - 8.f, pt.y - 8.f, 16.f, 16.f), juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragBand = hit (e.position);
        if (dragBand >= 0)
        {
            if (auto* a = proc.apvts.getParameter (vf::eqId (dragBand, 1))) a->beginChangeGesture();
            if (auto* a = proc.apvts.getParameter (vf::eqId (dragBand, 2))) a->beginChangeGesture();
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragBand < 0) return;
        const float w = (float) getWidth(), h = (float) getHeight();
        set (vf::eqId (dragBand, 1), xToFreq (juce::jlimit (0.f, w, e.position.x), w));
        set (vf::eqId (dragBand, 2), (h * 0.5f - e.position.y) / (h * 0.5f) * kRange);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragBand >= 0)
        {
            if (auto* a = proc.apvts.getParameter (vf::eqId (dragBand, 1))) a->endChangeGesture();
            if (auto* a = proc.apvts.getParameter (vf::eqId (dragBand, 2))) a->endChangeGesture();
        }
        dragBand = -1;
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        int i = hit (e.position);
        if (i >= 0) set (vf::eqId (i, 2), 0.f);
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& d) override
    {
        int i = hit (e.position);
        if (i >= 0) set (vf::eqId (i, 3), val (vf::eqId (i, 3)) * std::exp (d.deltaY * 0.8f));
    }

private:
    static constexpr float kRange = 18.f;
    static float freqToX (float f, float w) { return w * std::log (f / 20.f) / std::log (1000.f); }
    static float xToFreq (float x, float w) { return 20.f * std::pow (1000.f, x / w); }
    static float dbToY (float db, float h)  { return h * 0.5f - db / kRange * h * 0.5f; }
    float val (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    void set (const char* id, float v)
    {
        if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    }
    juce::Point<float> handlePos (int i, float w, float h) const
    {
        return { freqToX (juce::jlimit (20.f, 20000.f, val (vf::eqId (i, 1))), w), dbToY (juce::jlimit (-kRange, kRange, val (vf::eqId (i, 2))), h) };
    }
    int hit (juce::Point<float> p) const
    {
        int best = -1; float bd = 18.f;
        for (int i = 0; i < 6; ++i)
        {
            float d = handlePos (i, (float) getWidth(), (float) getHeight()).getDistanceFrom (p);
            if (d < bd) { bd = d; best = i; }
        }
        return best;
    }
    void timerCallback() override { repaint(); }
    VoxForgeProcessor& proc; int dragBand = -1;
};
} // namespace ui

// ---------------------------------------------------------------- Editor principal
class VoxForgeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VoxForgeEditor (VoxForgeProcessor&);
    ~VoxForgeEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int);

private:
    void timerCallback() override;
    template <typename T> T* mk (std::unique_ptr<T>& slot, std::unique_ptr<T> v, juce::Component& parent)
    { slot = std::move (v); parent.addAndMakeVisible (*slot); return slot.get(); }

    VoxForgeProcessor& proc;
    ui::VFLookAndFeel laf;

    // cabecera
    juce::ComboBox presetBox; juce::TextButton prevBtn { "<" }, nextBtn { ">" };
    juce::TextButton pageBtn[4];
    std::unique_ptr<ui::LevelMeter> mIn, mOut, mComp, mDeess, mRider;

    // paginas
    juce::Component pages[4];
    std::unique_ptr<ui::SectionPanel> gateP, deessP, riderP, compP;                         // dinamica
    std::unique_ptr<ui::EQDisplay> eqDisplay; std::unique_ptr<ui::SectionPanel> band[6], lowCutP;
    juce::ToggleButton eqPower; std::unique_ptr<ui::ButtonAtt> eqPowerAtt; juce::Label eqHint;
    std::unique_ptr<ui::SectionPanel> satP, airP, dblP; juce::Label infoLabel;              // color
    std::unique_ptr<ui::SectionPanel> dlyP, revP;                                           // espacio
    juce::Component *dlyNoteL = nullptr, *dlyNoteR = nullptr, *dlyTimeL = nullptr, *dlyTimeR = nullptr;
    int lastSyncState = -1;
    juce::Label hintLabel; juce::String lastHint;
    void updateHint();
    void updateDelayView();

    // barra master
    std::unique_ptr<ui::SectionPanel> masterP, limP;
    std::unique_ptr<ui::ComboControl> orderCombo;

    int currentPage = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxForgeEditor)
};
