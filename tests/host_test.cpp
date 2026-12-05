// Exercises the plugin the way a DAW would: processing, MIDI, file loading, state recall, editor scaling,
// and loading the built .vst3 binary through a real VST3 host.
#include "../Source/PluginEditor.h"
#include <cstdio>

static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("FAIL: %s\n", msg); ++fails; } } while (0)

static float run (juce::AudioProcessor& p, int block, int blocks, int channels, bool note)
{
    juce::AudioBuffer<float> b (channels, block); juce::MidiBuffer m; float peak = 0;
    for (int i = 0; i < blocks; ++i)
    {
        m.clear(); if (note && i == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), juce::jmin (5, block - 1));
        b.clear(); p.processBlock (b, m);
        for (int c = 0; c < channels; ++c) for (int s = 0; s < block; ++s) { const float v = b.getSample (c, s); if (! std::isfinite (v)) { ++fails; return -1; } peak = juce::jmax (peak, std::abs (v)); }
    }
    return peak;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 2 ? juce::String (argv[2]) : juce::File::getCurrentWorkingDirectory().getFullPathName());

    ShiverMillProcessor p; p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);
    CHECK (run (p, 512, 100, 2, true) > 0.05f, "note makes sound");

    // load a 30 s file, check long-file selection
    const auto wav = outDir.getChildFile ("test_tone.wav"); wav.deleteFile();
    {
        juce::WavAudioFormat f; juce::AudioBuffer<float> b (2, 44100 * 30);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, 0.6f * (float) std::sin (i * 0.03 * (c + 1) * (1.0 + i / 1.0e6)));
        std::unique_ptr<juce::AudioFormatWriter> w (f.createWriterFor (new juce::FileOutputStream (wav), 44100, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    juce::String err;
    CHECK (p.loadFile (wav, err), "load wav");
    CHECK (std::abs (p.value (sm::p_selEnd) - 4.0f / 30.0f) < 1.0e-3f, "long file gets 4 s selection");
    CHECK (! p.loadFile (outDir.getChildFile ("nope.wav"), err) && err.isNotEmpty(), "bad file reports error");
    CHECK (run (p, 512, 100, 2, true) > 0.02f, "loaded file makes sound");

    // state recall, with the original file deleted (embedded copy must carry it)
    p.setParamWithGesture (sm::p_combTune, 71.0f); p.setParamWithGesture (sm::p_combLfoOn, 1.0f); p.editorWidth = 1375;
    juce::MemoryBlock state; p.getStateInformation (state);
    wav.deleteFile();
    ShiverMillProcessor q; q.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (std::abs (q.value (sm::p_combTune) - 71.0f) < 0.02f, "param recalled");
    CHECK (q.value (sm::p_combLfoOn) > 0.5f, "toggle recalled");
    CHECK (q.editorWidth.load() == 1375, "window size recalled");
    CHECK (q.getSample()->data.length() == 44100 * 30, "embedded audio recalled");
    std::printf ("state size with 30 s sample: %.2f MB\n", (double) state.getSize() / 1.0e6);
    q.setStateInformation ("garbage", 7);
    {   // a long file that has since been moved: stays referenced, stays silent, no crash
        const auto big = outDir.getChildFile ("long.wav"); big.deleteFile();
        { juce::WavAudioFormat f; juce::AudioBuffer<float> b (1, 8000 * 130); b.clear(); std::unique_ptr<juce::AudioFormatWriter> w (f.createWriterFor (new juce::FileOutputStream (big), 8000, 1, 16, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
        ShiverMillProcessor a, c; juce::String e3; CHECK (a.loadFile (big, e3), "load long"); juce::MemoryBlock s1, s2; a.getStateInformation (s1); big.deleteFile();
        c.setStateInformation (s1.getData(), (int) s1.getSize()); c.prepareToPlay (48000, 256);
        CHECK (run (c, 256, 20, 2, true) < 1.0e-5f, "missing file is silent");
        c.getStateInformation (s2); ShiverMillProcessor d; d.setStateInformation (s2.getData(), (int) s2.getSize());
        CHECK (d.getSample()->name == "long.wav" && d.getSample()->path == big.getFullPathName(), "missing reference survives resave");
    }

    // randomise + undo
    const float before = q.value (sm::p_size), post = q.value (sm::p_harsh), sel = q.value (sm::p_selEnd);
    q.randomise(); CHECK (std::abs (q.value (sm::p_size) - before) > 0.01f, "randomise changes grain size");
    CHECK (q.value (sm::p_harsh) == post && q.value (sm::p_selEnd) == sel, "randomise keeps post + selection");
    q.nudge(); q.undo(); q.undo(); CHECK (std::abs (q.value (sm::p_size) - before) < 0.2f, "undo restores");

    // odd buffer shapes
    for (double sr : { 44100.0, 96000.0 }) for (int bs : { 1, 17, 512, 8192 }) { q.setRateAndBufferSizeDetails (sr, bs); q.prepareToPlay (sr, bs); CHECK (run (q, bs, bs == 1 ? 4000 : 20, 2, true) >= 0, "stereo block"); CHECK (run (q, bs, 10, 1, true) >= 0, "mono block"); }
    juce::AudioBuffer<float> empty (2, 0); juce::MidiBuffer mm; q.processBlock (empty, mm);

    // editor at several sizes, with snapshots
    {
        ShiverMillProcessor u; u.setRateAndBufferSizeDetails (48000, 512); u.prepareToPlay (48000, 512); u.setParamWithGesture (sm::p_selStart, 0.18f); u.setParamWithGesture (sm::p_selEnd, 0.72f); u.setParamWithGesture (sm::p_combLfoOn, 1); u.loadPreset (6);
        run (u, 512, 60, 2, true);
        u.editorWidth = 1375;
        { std::unique_ptr<juce::AudioProcessorEditor> r (u.createEditor()); CHECK (r->getWidth() == 1375 && r->getHeight() == 1060, "editor reopens at saved size"); }
        u.editorWidth = 0;
        std::unique_ptr<juce::AudioProcessorEditor> e (u.createEditor());
        CHECK (e->getWidth() > 560, "first open is not stuck at minimum size");
        std::printf ("first-open size %d x %d\n", e->getWidth(), e->getHeight());
        for (int w : { 550, 1100, 1650 })
        {
            e->setSize (w, juce::roundToInt (w * 848.0 / 1100.0));
            juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
            const auto img = e->createComponentSnapshot (e->getLocalBounds());
            const auto f = outDir.getChildFile ("ui_" + juce::String (w) + ".png"); f.deleteFile();
            juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        }
    }

    // the real binary through a VST3 host
    if (argc > 1)
    {
        juce::VST3PluginFormat fmt; juce::OwnedArray<juce::PluginDescription> found;
        fmt.findAllTypesForFile (found, argv[1]);
        CHECK (found.size() == 1, "vst3 scans");
        if (found.size() == 1)
        {
            std::printf ("host sees: %s, %s, instrument=%d\n", found[0]->name.toRawUTF8(), found[0]->category.toRawUTF8(), (int) found[0]->isInstrument);
            juce::String e2;
            auto inst = fmt.createInstanceFromDescription (*found[0], 48000, 256, e2);
            CHECK (inst != nullptr, "vst3 instantiates");
            if (inst != nullptr)
            {
                inst->prepareToPlay (48000, 256);
                std::printf ("vst3 params exposed: %d\n", inst->getParameters().size());
                CHECK (run (*inst, 256, 200, juce::jmax (2, inst->getTotalNumOutputChannels()), true) > 0.05f, "vst3 makes sound");
                juce::MemoryBlock s; inst->getStateInformation (s); inst->setStateInformation (s.getData(), (int) s.getSize()); CHECK (s.getSize() > 100, "vst3 state");
                inst->releaseResources();
            }
        }
    }
    std::printf ("%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails);
    return fails != 0;
}
