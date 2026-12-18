#include "PluginEditor.h"

using namespace flakito;

// ============================================================================
//  Look and feel
// ============================================================================
FlakitoLookAndFeel::FlakitoLookAndFeel()
{
    using namespace ui;
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::TextButton::buttonColourId,    juce::Colour (0xff222f45));
    setColour (juce::TextButton::buttonOnColourId,  accent);
    setColour (juce::TextButton::textColourOffId,   text);
    setColour (juce::TextButton::textColourOnId,    juce::Colours::black);
    setColour (juce::Slider::rotarySliderFillColourId,    accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff2b3a55));
    setColour (juce::Slider::textBoxTextColourId,    text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff222f45));
    setColour (juce::ComboBox::textColourId,       text);
    setColour (juce::ComboBox::outlineColourId,    juce::Colour (0xff2b3a55));
    setColour (juce::ComboBox::arrowColourId,      accent);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1b2638));
    setColour (juce::PopupMenu::textColourId,       text);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ToggleButton::tickColourId, accent);
}

juce::Font FlakitoLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return juce::Font (juce::FontOptions (12.0f));
}

void FlakitoLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                           float startAngle, float endAngle, juce::Slider& s)
{
    auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre  = bounds.getCentre();
    const float angle  = startAngle + pos * (endAngle - startAngle);
    const auto fill    = s.findColour (juce::Slider::rotarySliderFillColourId);

    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
    const juce::PathStrokeType stroke (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (s.findColour (juce::Slider::rotarySliderOutlineColourId));
    g.strokePath (track, stroke);
    g.setColour (fill);
    g.strokePath (value, stroke);

    const float r2 = radius - 8.0f;
    g.setColour (juce::Colour (0xff0b1119));
    g.fillEllipse (centre.x - r2, centre.y - r2, r2 * 2.0f, r2 * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -r2, 3.0f, r2 * 0.55f, 1.5f);
    g.setColour (fill);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

// ============================================================================
//  Curve display
// ============================================================================
CurveDisplay::CurveDisplay (FlakitoProcessor& p, Kind k) : proc (p), kind (k) {}

void CurveDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (ui::plot);
    g.fillRoundedRectangle (r, 6.0f);

    // rejilla
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    for (int i = 1; i < 8; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / 8.0f;
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
    }
    for (int i = 1; i < 4; ++i)
    {
        const float y = r.getY() + r.getHeight() * (float) i / 4.0f;
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
    }

    const auto& apvts = proc.apvts;
    const int w = juce::jmax (1, (int) r.getWidth());
    juce::Path line;
    float phase = 0.0f, playGain = 1.0f;

    if (kind == Kind::time)
    {
        const auto& presets = getTimePresets();
        const int idx = juce::jlimit (0, (int) presets.size() - 1, (int) apvts.getRawParameterValue ("timePreset")->load());
        const float amount = apvts.getRawParameterValue ("timeAmount")->load();
        const auto& c = presets[(size_t) idx].curve;
        for (int x = 0; x <= w; ++x)
        {
            const float d = lookup (c, (double) x / (double) w) * amount;       // 0..2, hacia abajo
            const float px = r.getX() + (float) x;
            const float py = r.getY() + 4.0f + (r.getHeight() - 8.0f) * juce::jlimit (0.0f, 1.0f, d / 2.0f);
            if (x == 0) line.startNewSubPath (px, py); else line.lineTo (px, py);
        }
        phase = proc.uiTimePhase.load();
    }
    else
    {
        const auto& presets = getVolumePresets();
        const int idx = juce::jlimit (0, (int) presets.size() - 1, (int) apvts.getRawParameterValue ("volPreset")->load());
        const float amount = apvts.getRawParameterValue ("volAmount")->load();
        const float tnsExp = std::pow (2.0f, apvts.getRawParameterValue ("tns")->load() * 2.0f);
        const auto& c = presets[(size_t) idx].curve;
        for (int x = 0; x <= w; ++x)
        {
            float gain = std::pow (juce::jmax (0.0f, lookup (c, (double) x / (double) w)), tnsExp);
            gain = 1.0f + amount * (gain - 1.0f);
            const float px = r.getX() + (float) x;
            const float py = r.getBottom() - 4.0f - (r.getHeight() - 8.0f) * juce::jlimit (0.0f, 1.0f, gain);
            if (x == 0) line.startNewSubPath (px, py); else line.lineTo (px, py);
        }
        phase = proc.uiVolPhase.load();
        playGain = proc.uiGain.load();
    }

    // relleno + trazo
    juce::Path fillPath (line);
    if (kind == Kind::volume)
    {
        fillPath.lineTo (r.getRight(), r.getBottom());
        fillPath.lineTo (r.getX(), r.getBottom());
    }
    else
    {
        fillPath.lineTo (r.getRight(), r.getY());
        fillPath.lineTo (r.getX(), r.getY());
    }
    fillPath.closeSubPath();
    g.setColour (ui::accent.withAlpha (0.12f));
    g.fillPath (fillPath);
    g.setColour (ui::accent);
    g.strokePath (line, juce::PathStrokeType (2.0f));

    // cabezal
    const float hx = r.getX() + r.getWidth() * phase;
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawVerticalLine ((int) hx, r.getY(), r.getBottom());

    g.setColour (ui::dim);
    g.setFont (11.0f);
    if (kind == Kind::time)
        g.drawText ("delay v", getLocalBounds().reduced (6, 3), juce::Justification::bottomLeft);
    else
        g.drawText ("gain " + juce::String (playGain, 2), getLocalBounds().reduced (6, 3), juce::Justification::topRight);
}

// ============================================================================
//  Editor
// ============================================================================
FlakitoEditor::FlakitoEditor (FlakitoProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p),
      timeCurve (p, CurveDisplay::Kind::time), volCurve (p, CurveDisplay::Kind::volume)
{
    setLookAndFeel (&laf);
    setSize (1000, 700);

    std::vector<std::string> tNames, vNames;
    for (auto& t : getTimePresets())   tNames.push_back (t.name);
    for (auto& v : getVolumePresets()) vNames.push_back (v.name);
    buildGrid (timeButtons, tNames, "timePreset");
    buildGrid (volButtons,  vNames, "volPreset");

    addAndMakeVisible (timeCurve);
    addAndMakeVisible (volCurve);

    makeKnob (timeAmount, "timeAmount", "TIME");
    makeKnob (volAmount,  "volAmount",  "VOLUME");
    makeKnob (att, "att", "ATT");
    makeKnob (rel, "rel", "REL");
    makeKnob (tns, "tns", "TNS");
    makeKnob (mix, "mix", "MIX");
    makeKnob (out, "out", "OUT");

    syncBox.addItemList (juce::StringArray { "1/8 beat", "1/4 beat", "1/2 beat", "1 beat", "2 beats", "4 beats" }, 1);
    addAndMakeVisible (syncBox);
    syncAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "timeSync", syncBox);
    syncLabel.setText ("TRIG SYNC", juce::dontSendNotification);
    syncLabel.setJustificationType (juce::Justification::centred);
    syncLabel.setColour (juce::Label::textColourId, ui::dim);
    addAndMakeVisible (syncLabel);

    addAndMakeVisible (holdButton);
    holdAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "hold", holdButton);

    startTimerHz (30);
}

FlakitoEditor::~FlakitoEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void FlakitoEditor::setIntParam (const juce::String& id, int value)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) value));
        prm->endChangeGesture();
    }
}

void FlakitoEditor::buildGrid (std::vector<std::unique_ptr<juce::TextButton>>& buttons,
                               const std::vector<std::string>& names, const juce::String& paramId)
{
    for (size_t i = 0; i < names.size(); ++i)
    {
        auto b = std::make_unique<juce::TextButton> (names[i]);
        b->setClickingTogglesState (false);
        const int index = (int) i;
        b->onClick = [this, paramId, index] { setIntParam (paramId, index); };
        addAndMakeVisible (*b);
        buttons.push_back (std::move (b));
    }
}

void FlakitoEditor::makeKnob (Knob& k, const juce::String& id, const juce::String& title)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                  juce::MathConstants<float>::pi * 2.8f, true);
    k.slider.setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (
                                                  proc.apvts.getParameter (id)->getDefaultValue()));
    addAndMakeVisible (k.slider);

    k.label.setText (title, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, ui::dim);
    k.label.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    addAndMakeVisible (k.label);

    k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
}

void FlakitoEditor::layoutGrid (juce::Rectangle<int> r, std::vector<std::unique_ptr<juce::TextButton>>& buttons)
{
    const int cols = 4, gap = 4, rowH = 22;
    const int cw = (r.getWidth() - gap * (cols - 1)) / cols;
    for (size_t i = 0; i < buttons.size(); ++i)
    {
        const int col = (int) i % cols, row = (int) i / cols;
        buttons[i]->setBounds (r.getX() + col * (cw + gap), r.getY() + row * (rowH + gap), cw, rowH);
    }
}

void FlakitoEditor::layoutKnob (juce::Rectangle<int> r, Knob& k)
{
    k.label.setBounds (r.removeFromTop (16));
    k.slider.setBounds (r);
}

void FlakitoEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::bg);

    g.setColour (ui::accent);
    g.setFont (juce::Font (juce::FontOptions (30.0f, juce::Font::bold)));
    g.drawText ("FLAKITO TIME FX", 20, 10, 420, 36, juce::Justification::centredLeft);
    g.setColour (ui::dim);
    g.setFont (12.0f);
    g.drawText ("Time Manipulation, Volume Shaping & Rhythmic Effects", 22, 42, 500, 18, juce::Justification::centredLeft);

    for (auto* r : { &leftPanel, &rightPanel })
    {
        g.setColour (ui::panel);
        g.fillRoundedRectangle (r->toFloat(), 8.0f);
    }
    g.setColour (ui::text);
    g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
    g.drawText ("TIME", leftPanel.reduced (12).removeFromTop (22), juce::Justification::centredLeft);
    g.drawText ("VOLUME", rightPanel.reduced (12).removeFromTop (22), juce::Justification::centredLeft);
}

void FlakitoEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (60);
    area.removeFromTop (8);
    leftPanel  = area.removeFromLeft ((area.getWidth() - 16) / 2);
    area.removeFromLeft (16);
    rightPanel = area;

    auto layoutPanel = [] (juce::Rectangle<int> panelArea, auto& buttons, CurveDisplay& curve)
    {
        auto p = panelArea.reduced (12);
        p.removeFromTop (26);
        const int gridH = 9 * 22 + 8 * 4;
        layoutGrid (p.removeFromTop (gridH), buttons);
        p.removeFromTop (10);
        curve.setBounds (p.removeFromTop (180));
        p.removeFromTop (10);
        return p;                       // zona de knobs
    };

    auto lk = layoutPanel (leftPanel,  timeButtons, timeCurve);
    auto rk = layoutPanel (rightPanel, volButtons,  volCurve);

    // Izquierda: TIME amount + sync + hold
    layoutKnob (lk.removeFromLeft (100), timeAmount);
    lk.removeFromLeft (20);
    syncLabel.setBounds (lk.removeFromTop (16));
    syncBox.setBounds (lk.removeFromTop (28).reduced (20, 0));
    lk.removeFromTop (10);
    holdButton.setBounds (lk.removeFromTop (28).reduced (20, 0));

    // Derecha: VOLUME amount, ATT, REL, TNS, MIX, OUT
    const int kw = rk.getWidth() / 6;
    for (Knob* k : { &volAmount, &att, &rel, &tns, &mix, &out })
        layoutKnob (rk.removeFromLeft (kw), *k);
}

void FlakitoEditor::timerCallback()
{
    const int t = (int) proc.apvts.getRawParameterValue ("timePreset")->load();
    const int v = (int) proc.apvts.getRawParameterValue ("volPreset")->load();
    if (t != shownTime)
    {
        shownTime = t;
        for (size_t i = 0; i < timeButtons.size(); ++i)
            timeButtons[i]->setToggleState ((int) i == t, juce::dontSendNotification);
    }
    if (v != shownVol)
    {
        shownVol = v;
        for (size_t i = 0; i < volButtons.size(); ++i)
            volButtons[i]->setToggleState ((int) i == v, juce::dontSendNotification);
    }
    timeCurve.repaint();
    volCurve.repaint();
}
