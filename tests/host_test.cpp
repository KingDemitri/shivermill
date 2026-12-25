// Exercises the plugin the way a DAW would: processing, MIDI, file loading, state recall, editor scaling,
// and loading the built .vst3 binary through a real VST3 host.
#include <set>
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

    // undo / redo: knob moves, presets, randomise; redo; a new edit clears redo
    {
        ShiverMillProcessor u; u.prepareToPlay (48000, 256);
        u.captureTick (false);   // the editor's timer sets the baseline when it opens
        const float v0 = u.value (sm::p_combFb);
        u.noteUserActivity(); u.setParamWithGesture (sm::p_combFb, 0.5f);
        for (int i = 0; i < 4; ++i) u.captureTick (false);
        CHECK (u.canUndo(), "a settled knob move becomes an undo step");
        u.noteUserActivity(); u.setParamWithGesture (sm::p_combFb, 0.2f); u.captureTick (true); u.captureTick (true); u.captureTick (true);
        u.undo(); CHECK (std::abs (u.value (sm::p_combFb) - 0.5f) < 1.0e-4f, "undo steps back one knob move, even one still settling");
        u.undo(); CHECK (std::abs (u.value (sm::p_combFb) - v0) < 1.0e-4f, "undo steps back to the start");
        CHECK (! u.canUndo() && u.canRedo(), "undo stops at the start");
        u.redo(); u.redo(); CHECK (std::abs (u.value (sm::p_combFb) - 0.2f) < 1.0e-4f, "redo returns to the latest");
        CHECK (! u.canRedo(), "redo stops at the end");
        u.undo(); u.noteUserActivity(); u.setParamWithGesture (sm::p_combFb, 0.7f); for (int i = 0; i < 4; ++i) u.captureTick (false);
        CHECK (! u.canRedo(), "a new edit clears redo");
        const float sz = u.value (sm::p_size); u.loadPreset (7); u.undo(); CHECK (std::abs (u.value (sm::p_size) - sz) < 1.0e-3f, "preset load undoes");
        u.setParamWithGesture (sm::p_combFb, 0.33f);   // host-style change: no user activity, so no step
        const bool had = u.canUndo(); for (int i = 0; i < 6; ++i) u.captureTick (false);
        CHECK (u.canUndo() == had, "host automation does not create undo steps");
    }

    // preset files through real files
    {
        ShiverMillProcessor u; u.prepareToPlay (48000, 256);
        const auto dir = outDir.getChildFile ("presets_test"); dir.deleteRecursively(); dir.createDirectory();
        const auto sandbox = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("ShiverMill").getChildFile ("Presets");
        const auto before = sandbox.findChildFiles (juce::File::findFiles, false, "*.smpreset").size();
        u.setParamWithGesture (sm::p_combTune, 52.0f); u.setParamWithGesture (sm::p_glitchOn, 1.0f); u.setParamWithGesture (sm::p_subFollow, 2.0f);
        const auto f = dir.getChildFile ("Roundtrip Test.smpreset");
        CHECK (u.exportPresetFile (f, "Roundtrip Test"), "export preset");
        u.setParamWithGesture (sm::p_combTune, 40.0f); u.setParamWithGesture (sm::p_glitchOn, 0.0f); u.setParamWithGesture (sm::p_subFollow, 0.0f);
        CHECK (u.loadPresetFile (f) && std::abs (u.value (sm::p_combTune) - 52.0f) < 0.02f && u.value (sm::p_glitchOn) > 0.5f && std::abs (u.value (sm::p_subFollow) - 2.0f) < 0.01f, "preset file loads back");
        u.undo(); CHECK (std::abs (u.value (sm::p_combTune) - 40.0f) < 0.02f, "loading a preset file is undoable");
        const auto upper = dir.getChildFile ("Upper Case.SMPRESET"); f.copyFileTo (upper);
        const auto txt = dir.getChildFile ("notes.txt"); txt.replaceWithText ("hello");
        const auto broken = dir.getChildFile ("Broken.smpreset"); broken.replaceWithText ("<ShiverMillPreset><P id=\"nothing\" v=\"1\"/></ShiverMillPreset>");
        const auto notxml = dir.getChildFile ("Garbage.smpreset"); notxml.replaceWithText ("not xml at all");
        juce::String msg;
        const int n1 = u.importPresetFiles ({ f.getFullPathName(), upper.getFullPathName(), txt.getFullPathName(), notxml.getFullPathName() }, msg);
        CHECK (n1 == 2, "import accepts good files (upper-case extension too) and refuses .txt and garbage");
        CHECK (! u.loadPresetFile (broken), "a preset with no known parameters is refused");
        const int n2 = u.importPresetFiles ({ f.getFullPathName() }, msg);
        CHECK (n2 == 1 && sandbox.findChildFiles (juce::File::findFiles, false, "*.smpreset").size() == before + 3, "name clash is renamed, not overwritten");
        for (auto& x : sandbox.findChildFiles (juce::File::findFiles, false, "Roundtrip Test*.smpreset")) x.deleteFile();
        for (auto& x : sandbox.findChildFiles (juce::File::findFiles, false, "Upper Case*.smpreset")) x.deleteFile();
        dir.deleteRecursively();
    }

    // every parameter has hover help, switches are Off/On choices, names are unique, creating and destroying instances is safe
    {
        ShiverMillProcessor u; std::unique_ptr<juce::AudioProcessorEditor> e (u.createEditor());
        for (int i = 0; i < sm::kNumParams; ++i)
        {
            if (i == sm::p_seed) continue;     // set by Randomize, has no control of its own
            CHECK (helpTable().count (i) > 0 && helpTable()[i].isNotEmpty(), (juce::String ("help text for ") + sm::kParams[i].id).toRawUTF8());
        }
        juce::StringArray names;
        for (int i = 0; i < sm::kNumParams; ++i)
        {
            auto* par = u.apvts.getParameter (sm::kParams[i].id); names.add (par->getName (64));
            if (sm::kParams[i].kind == sm::kBool) CHECK (dynamic_cast<juce::AudioParameterChoice*> (par) != nullptr, "switches are Off/On choice parameters");
        }
        CHECK (names.size() == (int) std::set<std::string> ([&] { std::set<std::string> s; for (auto& n : names) s.insert (n.toStdString()); return s; }()).size(), "parameter names are unique");
    }
    {
        ShiverMillProcessor src; src.setParamWithGesture (sm::p_glitchOn, 1.0f); juce::MemoryBlock st; src.getStateInformation (st);
        for (int i = 0; i < 20; ++i)
        {
            ShiverMillProcessor u; u.setStateInformation (st.getData(), (int) st.getSize()); u.prepareToPlay (i % 2 ? 44100 : 96000, 128 + i);
            std::unique_ptr<juce::AudioProcessorEditor> e (u.createEditor()); (void) e;
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
        CHECK (true, "instant create and destroy");
    }

    // editor at several sizes, with snapshots
    {
        ShiverMillProcessor u; u.setRateAndBufferSizeDetails (48000, 512); u.prepareToPlay (48000, 512); u.setParamWithGesture (sm::p_selStart, 0.18f); u.setParamWithGesture (sm::p_selEnd, 0.72f); u.setParamWithGesture (sm::p_combLfoOn, 1); u.loadPreset (6);
        run (u, 512, 60, 2, true);
        u.editorWidth = 1375;
        { std::unique_ptr<juce::AudioProcessorEditor> r (u.createEditor()); CHECK (r->getWidth() == 1375 && r->getHeight() == 1380, "editor reopens at saved size"); }
        u.editorWidth = 0;
        std::unique_ptr<juce::AudioProcessorEditor> e (u.createEditor());
        CHECK (e->getWidth() > 560, "first open is not stuck at minimum size");
        std::printf ("first-open size %d x %d\n", e->getWidth(), e->getHeight());
        for (int w : { 550, 1100, 1650 })
        {
            e->setSize (w, juce::roundToInt (w * 1104.0 / 1100.0));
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
