#pragma once
#include "PluginProcessor.h"

namespace ui
{
inline const juce::Colour bg      { 0xff0d0f12 }, panel { 0xff161a1f }, edge { 0xff272d35 }, text { 0xffe4e8ec }, dim { 0xff8a95a1 };
inline const juce::Colour grain   { 0xff63d8e8 }, mangle { 0xffe8a14b }, low { 0xff8fd07a }, lfo { 0xffb59cf5 }, post { 0xffef6461 }, pattern { 0xff6f9dfb };
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
};

struct Knob : juce::Component
{
    Knob (ShiverMillProcessor&, int id, const juce::String& title, juce::Colour, const juce::String& tip);
    void resized() override;
    juce::Label label;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
};

struct Toggle : juce::TextButton
{
    Toggle (ShiverMillProcessor&, int id, const juce::String& title, juce::Colour, const juce::String& tip);
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attach;
};

struct Choice : juce::ComboBox
{
    Choice (ShiverMillProcessor&, int id, const juce::String& tip);
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attach;
};

class Waveform : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Waveform (ShiverMillProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void zoomToSelection();
    void showAll();
    void refresh();

private:
    enum class Drag { none, start, end, move, create };
    double toNorm (float x) const { return viewStart + viewLen * x / juce::jmax (1, getWidth()); }
    float toX (double n) const { return (float) ((n - viewStart) / viewLen * getWidth()); }
    void rebuild();
    void gesture (bool begin);
    void set (int id, double v);

    ShiverMillProcessor& proc;
    SamplePtr sample;
    int version = -1;
    double viewStart = 0, viewLen = 1, anchor = 0, startAtDown = 0, endAtDown = 1;
    Drag drag = Drag::none;
    std::vector<std::pair<float, float>> peaks;
};

class ShiverMillEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    static constexpr int kW = 1100, kH = 980;

    explicit ShiverMillEditor (ShiverMillProcessor&);
    ~ShiverMillEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    struct Content : juce::Component
    {
        explicit Content (ShiverMillEditor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { owner.paintContent (g); }
        ShiverMillEditor& owner;
    };

    void timerCallback() override;
    void paintContent (juce::Graphics&);
    void layout();
    void chooseFile();
    void load (const juce::File&);
    void sizeMenu();

    ShiverMillProcessor& proc;
    Look look;
    Content content { *this };
    Waveform wave;
    juce::TooltipWindow tooltips { nullptr, 600 };

    juce::TextButton loadButton { "LOAD SOUND" }, randomButton { "RANDOMIZE" }, nudgeButton { "NUDGE" }, undoButton { "UNDO" },
                     sizeButton { "SIZE" }, zoomSelButton { "ZOOM SEL" }, zoomAllButton { "SHOW ALL" };
    juce::ComboBox presets;
    Toggle drone, keyTrack, monoLow, combLfoOn, scanLfoOn, patOn, glitchOn, bedOn;
    Choice gateRate, combLfoRate, combLfoShape, scanLfoRate, scanLfoShape, patSel, patRate, glitchStep, glitchSize, gate2Rate;
    juce::OwnedArray<Knob> knobs;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String message;
};
