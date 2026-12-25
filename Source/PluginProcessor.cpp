#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace sm;

static juce::String formatValue (int id, float v)
{
    const juce::String unit (kParams[id].unit);
    if (unit == "note") { const int n = juce::roundToInt (v); const int cents = juce::roundToInt ((v - (float) n) * 100.0f);
        return juce::MidiMessage::getMidiNoteName (n, true, true, 3) + (cents != 0 ? juce::String (cents > 0 ? " +" : " ") + juce::String (cents) : juce::String()); }
    if (unit == "ms")  return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (v, v < 100 ? 1 : 0) + " ms";
    if (unit == "Hz")  return std::abs (v) >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (v, std::abs (v) < 100 ? 1 : 0) + " Hz";
    if (unit == "dB")  return (id == p_lowLevel || id == p_highLevel) && v <= -47.9f ? juce::String ("Off") : juce::String (v, 1) + " dB";
    if (unit == "st")  return juce::String (v, 2) + " st";
    if (unit == "s")   return juce::String (v, 2) + " s";
    if (unit == "x")   return juce::String (v, 2) + "x";
    if (id == p_seed)  return juce::String (juce::roundToInt (v));
    return juce::String (juce::roundToInt (v * 100.0f)) + "%";
}

static float parseValue (int id, const juce::String& t)
{
    const juce::String unit (kParams[id].unit);
    const float v = t.retainCharacters ("0123456789.-").getFloatValue();
    if (unit == "note")
    {
        for (int n = 127; n >= 0; --n) if (t.trim().startsWithIgnoreCase (juce::MidiMessage::getMidiNoteName (n, true, true, 3))) return (float) n;
        return v;
    }
    if (unit == "ms") return t.containsIgnoreCase ("s") && ! t.containsIgnoreCase ("ms") ? v * 1000.0f : v;
    if (unit == "Hz") return t.containsIgnoreCase ("k") ? v * 1000.0f : v;
    if (unit.isEmpty() && id != p_seed) return v / 100.0f;
    return v;
}

juce::AudioProcessorValueTreeState::ParameterLayout ShiverMillProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& d = kParams[i];
        const juce::ParameterID pid (d.id, 1);
        if (d.kind == kBool)
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, juce::StringArray { "Off", "On" }, d.def > 0.5f ? 1 : 0));
        else if (d.kind == kChoice)
        {
            juce::StringArray c;
            if (i == p_patSel) for (auto* s : kPatternNames) c.add (s);
            else if (i == p_combLfoShape || i == p_scanLfoShape) for (auto* s : kShapeNames) c.add (s);
            else if (i == p_subFollow) for (auto* s : kSubFollowNames) c.add (s);
            else for (auto* s : kDivNames) c.add (s);
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, c, (int) d.def));
        }
        else
        {
            juce::NormalisableRange<float> range (d.min, d.max, d.step);
            if (d.mid != 0.0f) range.setSkewForCentre (d.mid);
            layout.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, range, d.def,
                juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([i] (float v, int) { return formatValue (i, v); })
                    .withValueFromStringFunction ([i] (const juce::String& s) { return parseValue (i, s); })));
        }
    }
    return layout;
}

ShiverMillProcessor::ShiverMillProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ShiverMill", createLayout())
{
    formats.registerBasicFormats();
    for (int i = 0; i < kNumParams; ++i) raw[(size_t) i] = apvts.getRawParameterValue (kParams[i].id);
    auto demo = std::make_shared<LoadedSample>();
    makeDemoSource (demo->data);
    demo->name = "Built-in demo source (drop a file to replace)"; demo->isDemo = true;
    publish (demo);
    uiRng.seed ((uint32_t) juce::Time::getMillisecondCounter() ^ (uint32_t) juce::Random::getSystemRandom().nextInt());
}

void ShiverMillProcessor::prepareToPlay (double sampleRate, int) { engine.prepare (sampleRate); }

bool ShiverMillProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void ShiverMillProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() == 0) return;

    {
        const juce::SpinLock::ScopedTryLockType l (sampleLock);
        if (l.isLocked()) audioSample = current;
    }
    const SampleData* data = audioSample != nullptr ? &audioSample->data : nullptr;

    float p[kNumParams];
    snapshot (p);

    Transport t;
    t.bpm = hostBpm.load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) t.bpm = *b;
            if (auto q = pos->getPpqPosition()) { t.ppq = *q; t.hasPpq = true; }
            t.playing = pos->getIsPlaying();
        }
    hostBpm.store (t.bpm);

    const bool stereo = buffer.getNumChannels() > 1;
    auto render = [&] (int start, int end)
    {
        float scratch[512];
        while (start < end)
        {
            const int n = stereo ? end - start : juce::jmin (512, end - start);
            Transport part = t;
            part.ppq = t.ppq + start * t.bpm / 60.0 / getSampleRate();
            float* L = buffer.getWritePointer (0, start);
            float* R = stereo ? buffer.getWritePointer (1, start) : scratch;
            engine.process (L, R, n, p, data, part);
            if (! stereo) for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + scratch[i]);
            start += n;
        }
    };

    int pos = 0;
    for (const auto meta : midi)       // sample-accurate note timing
    {
        const int at = juce::jlimit (0, total, meta.samplePosition);
        if (at > pos) { render (pos, at); pos = at; }
        const auto m = meta.getMessage();
        if (m.isNoteOn())                    engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), p);
        else if (m.isNoteOff())              engine.noteOff (m.getNoteNumber());
        else if (m.isSustainPedalOn())       engine.setSustain (true);
        else if (m.isSustainPedalOff())      engine.setSustain (false);
        else if (m.isPitchWheel())           engine.setBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
        else if (m.isAllSoundOff())          engine.allNotesOff (true);
        else if (m.isAllNotesOff())          engine.allNotesOff (false);
    }
    if (pos < total) render (pos, total);
}

void ShiverMillProcessor::snapshot (float* p) const { for (int i = 0; i < kNumParams; ++i) p[i] = raw[(size_t) i]->load(); }

SamplePtr ShiverMillProcessor::getSample() const { const juce::SpinLock::ScopedLockType l (sampleLock); return current; }

void ShiverMillProcessor::publish (SamplePtr next)
{
    SamplePtr old;
    { const juce::SpinLock::ScopedLockType l (sampleLock); old = current; current = std::move (next); }
    if (old != nullptr) retired.push_back (std::move (old));
    retired.erase (std::remove_if (retired.begin(), retired.end(), [] (const SamplePtr& s) { return s.use_count() == 1; }), retired.end());
    ++sampleVersion;
}

std::shared_ptr<LoadedSample> ShiverMillProcessor::decode (std::unique_ptr<juce::AudioFormatReader> reader)
{
    if (reader == nullptr || reader->lengthInSamples < 128 || reader->sampleRate <= 0) return nullptr;
    const int n = (int) juce::jmin ((juce::int64) (kMaxLoadSeconds * reader->sampleRate), reader->lengthInSamples);
    const int channels = juce::jlimit (1, 2, (int) reader->numChannels);
    juce::AudioBuffer<float> buf (channels, n);
    if (! reader->read (&buf, 0, n, 0, true, channels > 1)) return nullptr;
    const float peak = buf.getMagnitude (0, n);
    if (! std::isfinite (peak)) return nullptr;
    if (peak > 1.0f) buf.applyGain (1.0f / peak);
    auto out = std::make_shared<LoadedSample>();
    out->data.rate = reader->sampleRate;
    out->data.l.assign (buf.getReadPointer (0), buf.getReadPointer (0) + n);
    if (channels > 1) out->data.r.assign (buf.getReadPointer (1), buf.getReadPointer (1) + n);
    return out;
}

void ShiverMillProcessor::embed (LoadedSample& s)
{
    const int n = s.data.length();
    if (n / s.data.rate > kMaxEmbedSeconds) return;
    const int channels = s.data.r.empty() ? 1 : 2;
    const float* ptr[2] = { s.data.l.data(), channels > 1 ? s.data.r.data() : s.data.l.data() };
    juce::FlacAudioFormat flac;
    juce::MemoryBlock block;
    {
        auto* stream = new juce::MemoryOutputStream (block, false);
        std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (stream, s.data.rate, (unsigned) channels, 24, {}, 5));
        if (w == nullptr) { delete stream; return; }
        if (! w->writeFromFloatArrays (ptr, channels, n)) return;
    }
    s.embedded = std::move (block);
}

bool ShiverMillProcessor::loadFile (const juce::File& file, juce::String& error)
{
    auto s = decode (std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (file)));
    if (s == nullptr) { error = "Couldn't read " + file.getFileName() + ". Try WAV, AIFF, FLAC, OGG or MP3."; return false; }
    s->name = file.getFileName(); s->path = file.getFullPathName();
    embed (*s);
    const double seconds = s->data.length() / s->data.rate;
    publish (s);
    // Long files start with a short selection near the beginning; drag it wherever you want.
    setParamWithGesture (p_selStart, 0.0f);
    setParamWithGesture (p_selEnd, seconds > 12.0 ? (float) (4.0 / seconds) : 1.0f);
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
    return true;
}

void ShiverMillProcessor::setParamWithGesture (int id, float v)
{
    if (auto* param = apvts.getParameter (kParams[id].id))
    {
        const float norm = param->convertTo0to1 (v);
        if (std::abs (norm - param->getValue()) < 1.0e-7f) return;
        param->beginChangeGesture(); param->setValueNotifyingHost (norm); param->endChangeGesture();
    }
}

void ShiverMillProcessor::commit (const float* v) { for (int i = 0; i < kNumParams; ++i) setParamWithGesture (i, v[i]); }

void ShiverMillProcessor::markBaseline() { snapshot (baseline.data()); lastTick = baseline; baselineSet = true; userTouched = false; steadyTicks = 0; }

void ShiverMillProcessor::pushUndo()
{
    captureTick (false);   // a knob move that is still settling becomes its own step first
    Step st { {}, true }; snapshot (st.a.data());
    history.push_back (st);
    if (history.size() > 400) history.pop_front();
    redoSteps.clear();
}

void ShiverMillProcessor::randomise() { pushUndo(); float p[kNumParams]; snapshot (p); randomiseParams (p, uiRng); commit (p); markBaseline(); }
void ShiverMillProcessor::nudge()     { pushUndo(); float p[kNumParams]; snapshot (p); nudgeParams (p, uiRng);     commit (p); markBaseline(); }
void ShiverMillProcessor::loadPreset (int i) { pushUndo(); float p[kNumParams]; snapshot (p); applyPreset (i, p); commit (p); markBaseline(); }

// Knob and slider moves by the user become undo steps once they have settled and no mouse button is down.
// Host automation only moves the baseline, so it never creates a step.
void ShiverMillProcessor::captureTick (bool mouseDown)
{
    std::array<float, kNumParams> cur {}; snapshot (cur.data());
    if (! baselineSet) { baseline = cur; lastTick = cur; baselineSet = true; return; }
    if (cur == baseline) { steadyTicks = 0; lastTick = cur; return; }
    if (! userTouched) { baseline = cur; lastTick = cur; steadyTicks = 0; return; }
    steadyTicks = (cur == lastTick) ? steadyTicks + 1 : 0;
    lastTick = cur;
    if (steadyTicks >= 2 && ! mouseDown)
    {
        history.push_back ({ baseline, false });
        if (history.size() > 400) history.pop_front();
        redoSteps.clear();
        baseline = cur; userTouched = false; steadyTicks = 0;
    }
}

void ShiverMillProcessor::undo()
{
    captureTick (false);
    { std::array<float, kNumParams> cur {}; snapshot (cur.data());
      if (baselineSet && cur != baseline && userTouched) { history.push_back ({ baseline, false }); baseline = cur; } }
    if (history.empty()) return;
    auto st = history.back(); history.pop_back();
    Step now { {}, st.bulk }; snapshot (now.a.data());
    redoSteps.push_back (now);
    if (st.bulk) for (int i = 0; i < kNumParams; ++i) if (presetKeeps (i)) st.a[(size_t) i] = now.a[(size_t) i];
    commit (st.a.data());
    markBaseline();
}

void ShiverMillProcessor::redo()
{
    if (redoSteps.empty()) return;
    auto st = redoSteps.back(); redoSteps.pop_back();
    Step prev { {}, st.bulk }; snapshot (prev.a.data());
    history.push_back (prev);
    commit (st.a.data());
    markBaseline();
}

//==============================================================================
// Preset files
juce::File ShiverMillProcessor::presetsFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("ShiverMill").getChildFile ("Presets");
}

juce::StringArray ShiverMillProcessor::userPresetNames() const
{
    juce::StringArray names;
    auto files = presetsFolder().findChildFiles (juce::File::findFiles, false, "*.smpreset");
    files.sort();
    for (auto& f : files) names.add (f.getFileNameWithoutExtension());
    return names;
}

bool ShiverMillProcessor::exportPresetFile (const juce::File& dest, const juce::String& name)
{
    juce::XmlElement root ("ShiverMillPreset");
    root.setAttribute ("plugin", "ShiverMill"); root.setAttribute ("version", 1); root.setAttribute ("name", name);
    for (int i = 0; i < kNumParams; ++i)
    {
        if (i == p_selStart || i == p_selEnd) continue;    // these belong to the sound source, not the preset
        auto* e = root.createNewChildElement ("P");
        e->setAttribute ("id", kParams[i].id); e->setAttribute ("v", (double) raw[(size_t) i]->load());
    }
    dest.getParentDirectory().createDirectory();
    return root.writeTo (dest);
}

bool ShiverMillProcessor::loadPresetFile (const juce::File& f)
{
    if (! f.existsAsFile() || f.getSize() > 200 * 1024) return false;
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName ("ShiverMillPreset")) return false;
    pushUndo();
    float p[kNumParams]; snapshot (p);
    int applied = 0;
    for (auto* e : xml->getChildWithTagNameIterator ("P"))
        for (int i = 0; i < kNumParams; ++i)
            if (e->getStringAttribute ("id") == kParams[i].id && i != p_selStart && i != p_selEnd && i != p_drone)
            {
                const double v = e->getDoubleAttribute ("v", (double) p[i]);
                if (std::isfinite (v)) { p[i] = clampf ((float) v, kParams[i].min, kParams[i].max); ++applied; }
            }
    if (applied == 0) { history.pop_back(); return false; }
    commit (p); markBaseline();
    return true;
}

int ShiverMillProcessor::importPresetFiles (const juce::StringArray& paths, juce::String& message)
{
    int ok = 0, bad = 0; juce::File last;
    const auto folder = presetsFolder();
    folder.createDirectory();
    for (auto& path : paths)
    {
        juce::File f (path);
        auto xml = (f.existsAsFile() && f.hasFileExtension ("smpreset") && f.getSize() <= 200 * 1024) ? juce::XmlDocument::parse (f) : nullptr;
        if (xml == nullptr || ! xml->hasTagName ("ShiverMillPreset")) { ++bad; continue; }
        auto name = juce::File::createLegalFileName (f.getFileNameWithoutExtension());
        auto dest = folder.getChildFile (name + ".smpreset");
        for (int n = 2; dest.existsAsFile(); ++n) dest = folder.getChildFile (name + " " + juce::String (n) + ".smpreset");
        if (f.copyFileTo (dest)) { ++ok; last = dest; } else ++bad;
    }
    if (last.existsAsFile()) loadPresetFile (last);
    message = ok > 0 ? "Imported " + juce::String (ok) + (ok == 1 ? " preset" : " presets") + (bad > 0 ? ", skipped " + juce::String (bad) : juce::String())
                     : (bad > 0 ? "Couldn't import " + juce::String (bad) + (bad == 1 ? " file" : " files") : juce::String());
    return ok;
}

void ShiverMillProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("editorWidth", editorWidth.load(), nullptr);
    if (auto s = getSample(); s != nullptr && ! s->isDemo)
    {
        state.setProperty ("sampleName", s->name, nullptr);
        state.setProperty ("samplePath", s->path, nullptr);
        state.setProperty ("sampleFlac", s->embedded.getSize() > 0 ? s->embedded.toBase64Encoding() : juce::String(), nullptr);
    }
    else { state.removeProperty ("sampleName", nullptr); state.removeProperty ("samplePath", nullptr); state.removeProperty ("sampleFlac", nullptr); }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void ShiverMillProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    editorWidth = (int) state.getProperty ("editorWidth", 0);
    const juce::String name = state.getProperty ("sampleName"), path = state.getProperty ("samplePath"), b64 = state.getProperty ("sampleFlac");
    state.removeProperty ("sampleFlac", nullptr);
    apvts.replaceState (state);

    std::shared_ptr<LoadedSample> s;
    if (name.isEmpty()) { s = std::make_shared<LoadedSample>(); makeDemoSource (s->data); s->name = "Built-in demo source (drop a file to replace)"; s->isDemo = true; }
    else
    {
        juce::MemoryBlock block;
        if (b64.isNotEmpty() && block.fromBase64Encoding (b64))
        {
            juce::FlacAudioFormat flac;
            s = decode (std::unique_ptr<juce::AudioFormatReader> (flac.createReaderFor (new juce::MemoryInputStream (block, true), true)));
            if (s != nullptr) s->embedded = block;
        }
        if (s == nullptr && juce::File::isAbsolutePath (path))
        {
            s = decode (std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (juce::File (path))));
            if (s != nullptr) embed (*s);
        }
        const bool found = s != nullptr;
        if (! found) s = std::make_shared<LoadedSample>();
        s->name = name; s->path = path;
    }
    publish (s);
}

juce::AudioProcessorEditor* ShiverMillProcessor::createEditor() { return new ShiverMillEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ShiverMillProcessor(); }
