#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Presets.h"
#include <deque>
#include <memory>

struct LoadedSample
{
    sm::SampleData data;            // empty when the file could not be found
    juce::String name, path;
    juce::MemoryBlock embedded;     // FLAC copy stored inside the DAW project
    bool isDemo = false;
};
using SamplePtr = std::shared_ptr<const LoadedSample>;

class ShiverMillProcessor : public juce::AudioProcessor
{
public:
    static constexpr double kMaxLoadSeconds = 600.0, kMaxEmbedSeconds = 120.0;

    ShiverMillProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ShiverMill"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Message-thread helpers used by the editor.
    bool loadFile (const juce::File&, juce::String& error);
    SamplePtr getSample() const;
    juce::String wildcard() const { return formats.getWildcardForAllFormats(); }
    void randomise();
    void nudge();
    void undo();
    void redo();
    bool canUndo() const { return ! history.empty(); }
    bool canRedo() const { return ! redoSteps.empty(); }
    void noteUserActivity() { userTouched = true; }
    void captureTick (bool mouseDown);          // message thread, about every 100 ms
    void loadPreset (int index);

    // Preset files (.smpreset): parameter values only, never the sound source.
    static juce::File presetsFolder();
    juce::StringArray userPresetNames() const;
    bool loadPresetFile (const juce::File&);
    bool exportPresetFile (const juce::File&, const juce::String& name);
    int importPresetFiles (const juce::StringArray& paths, juce::String& message);
    void setParamWithGesture (int id, float value);
    float value (int id) const { return raw[(size_t) id]->load(); }

    juce::AudioProcessorValueTreeState apvts;
    sm::Engine engine;
    std::atomic<int> editorWidth { 0 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<int> sampleVersion { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::shared_ptr<LoadedSample> decode (std::unique_ptr<juce::AudioFormatReader>);
    void publish (SamplePtr);
    void embed (LoadedSample&);
    void snapshot (float*) const;
    void commit (const float* values);
    void pushUndo();

    juce::AudioFormatManager formats;
    std::array<std::atomic<float>*, sm::kNumParams> raw {};
    mutable juce::SpinLock sampleLock;
    SamplePtr current, audioSample;
    std::vector<SamplePtr> retired;         // keeps old samples alive so the audio thread never frees memory
    struct Step { std::array<float, sm::kNumParams> a; bool bulk; };
    std::deque<Step> history;
    std::vector<Step> redoSteps;
    std::array<float, sm::kNumParams> baseline {}, lastTick {};
    bool baselineSet = false, userTouched = false;
    int steadyTicks = 0;
    void markBaseline();
    sm::Rng uiRng;
};
