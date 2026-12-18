#pragma once
#include "PluginProcessor.h"

namespace flakito::ui
{
    inline const juce::Colour bg     { 0xff0e131c };
    inline const juce::Colour panel  { 0xff172133 };
    inline const juce::Colour plot   { 0xff0f2238 };
    inline const juce::Colour accent { 0xffff8a1f };
    inline const juce::Colour text   { 0xffd7e0ee };
    inline const juce::Colour dim    { 0xff7f8ea6 };
}

class FlakitoLookAndFeel : public juce::LookAndFeel_V4
{
public:
    FlakitoLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

// Muestra la curva del preset activo (ya afectada por Amount/Tension) y el cabezal de reproduccion.
class CurveDisplay : public juce::Component
{
public:
    enum class Kind { time, volume };
    CurveDisplay (FlakitoProcessor&, Kind);
    void paint (juce::Graphics&) override;

private:
    FlakitoProcessor& proc;
    Kind kind;
};

class FlakitoEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FlakitoEditor (FlakitoProcessor&);
    ~FlakitoEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    void timerCallback() override;
    void makeKnob (Knob&, const juce::String& paramId, const juce::String& title);
    void setIntParam (const juce::String& id, int value);
    void buildGrid (std::vector<std::unique_ptr<juce::TextButton>>& buttons,
                    const std::vector<std::string>& names, const juce::String& paramId);
    static void layoutGrid (juce::Rectangle<int> r, std::vector<std::unique_ptr<juce::TextButton>>& buttons);
    static void layoutKnob (juce::Rectangle<int> r, Knob& k);

    FlakitoProcessor& proc;
    FlakitoLookAndFeel laf;

    std::vector<std::unique_ptr<juce::TextButton>> timeButtons, volButtons;
    CurveDisplay timeCurve, volCurve;
    Knob timeAmount, volAmount, att, rel, tns, mix, out;

    juce::ComboBox syncBox;
    juce::Label syncLabel;
    juce::ToggleButton holdButton { "HOLD" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> syncAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> holdAttach;

    juce::Rectangle<int> leftPanel, rightPanel;
    int shownTime = -1, shownVol = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FlakitoEditor)
};
