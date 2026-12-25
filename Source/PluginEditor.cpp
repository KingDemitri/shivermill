#include "PluginEditor.h"

using namespace sm;

static juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

Look::Look()
{
    setColour (juce::Slider::textBoxTextColourId, ui::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, ui::dim);
    setColour (juce::TextButton::buttonColourId, ui::edge);
    setColour (juce::TextButton::textColourOffId, ui::text);
    setColour (juce::TextButton::textColourOnId, ui::bg);
    setColour (juce::ComboBox::backgroundColourId, ui::bg);
    setColour (juce::ComboBox::outlineColourId, ui::edge);
    setColour (juce::ComboBox::textColourId, ui::text);
    setColour (juce::ComboBox::arrowColourId, ui::dim);
    setColour (juce::PopupMenu::backgroundColourId, ui::panel);
    setColour (juce::PopupMenu::textColourId, ui::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, ui::edge);
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = a0 + pos * (a1 - a0);
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0 && std::abs (s.getMinimum() + s.getMaximum()) < 1.0e-3;
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    juce::Path back, fill;
    back.addCentredArc (c.x, c.y, r - 2, r - 2, 0, a0, a1, true);
    fill.addCentredArc (c.x, c.y, r - 2, r - 2, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
    const juce::PathStrokeType stroke (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (ui::edge); g.strokePath (back, stroke);
    g.setColour (accent);   g.strokePath (fill, stroke);
    const float body = r - 7.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c333c), c.x, c.y - body, juce::Colour (0xff12151a), c.x, c.y + body, false));
    g.fillEllipse (c.x - body, c.y - body, body * 2, body * 2);
    g.setColour (ui::text);
    g.drawLine ({ c.getPointOnCircumference (body * 0.35f, angle), c.getPointOnCircumference (body * 0.92f, angle) }, 2.2f);
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : b.findColour (juce::TextButton::buttonColourId);
    if (over) c = c.brighter (0.12f);
    if (down) c = c.darker (0.2f);
    g.setColour (c); g.fillRoundedRectangle (r, 4.0f);
}

juce::Font Look::getTextButtonFont (juce::TextButton&, int) { return font (12.5f, true); }
juce::Font Look::getComboBoxFont (juce::ComboBox&) { return font (13.0f); }

std::map<int, juce::String>& helpTable() { static std::map<int, juce::String> t; return t; }

void ArrowButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (down ? ui::edge.brighter (0.4f) : over ? ui::edge.brighter (0.2f) : ui::edge);
    g.fillRoundedRectangle (r, 5.0f);
    juce::Path path;
    const auto c = r.getCentre(); const float k = r.getHeight() * 0.26f;
    path.startNewSubPath (c.x - k, c.y + k * 0.7f);
    path.lineTo (c.x - k, c.y - k * 0.1f);
    path.addArc (c.x - k, c.y - k * 1.05f, k * 2.0f, k * 2.0f, -1.5708f, 1.5708f, false);   // top of the U-turn, ending on the right
    path.lineTo (c.x + k, c.y + k * 0.35f);
    juce::Path arrow; arrow.addTriangle (c.x + k - k * 0.6f, c.y + k * 0.2f, c.x + k + k * 0.6f, c.y + k * 0.2f, c.x + k, c.y + k * 0.95f);
    g.setColour (isEnabled() ? ui::text : ui::dim.withAlpha (0.45f));
    juce::Path flipped = path; juce::Path flippedArrow = arrow;
    if (isRedo) { auto t = juce::AffineTransform::scale (-1.0f, 1.0f, c.x, c.y); flipped.applyTransform (t); flippedArrow.applyTransform (t); }
    g.strokePath (flipped, juce::PathStrokeType (2.0f));
    g.fillPath (flippedArrow);
}

Knob::Knob (ShiverMillProcessor& p, int id, const juce::String& title, juce::Colour accent, const juce::String& tip)
{
    label.setText (title, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (font (11.5f, true));
    label.setInterceptsMouseClicks (false, false);
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setTooltip (tip);
    helpTable()[id] = tip;
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, ui::text);
    addAndMakeVisible (label); addAndMakeVisible (slider);
    attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, kParams[id].id, slider);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 16);
}

void Knob::resized() { auto r = getLocalBounds(); label.setBounds (r.removeFromTop (15)); slider.setBounds (r); }

Toggle::Toggle (ShiverMillProcessor& p, int id, const juce::String& title, juce::Colour accent, const juce::String& tip) : juce::TextButton (title)
{
    setClickingTogglesState (true);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setTooltip (tip);
    helpTable()[id] = tip;
    setWantsKeyboardFocus (false);
    attach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, kParams[id].id, *this);
}

Choice::Choice (ShiverMillProcessor& p, int id, const juce::String& tip)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (kParams[id].id))) addItemList (c->choices, 1);
    setTooltip (tip);
    helpTable()[id] = tip;
    attach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, kParams[id].id, *this);
}

//==============================================================================
Waveform::Waveform (ShiverMillProcessor& p) : proc (p)
{
    helpTable()[p_selStart] = helpTable()[p_selEnd] = "Selection of the sound source.";
    setTooltip ("Drag the edges to trim, drag inside to slide, drag outside to draw a new selection. "
                "Right-click sets grain Position. Scroll to zoom, Shift+scroll to pan, double-click to zoom.");
}

void Waveform::refresh()
{
    if (version != proc.sampleVersion.load()) { version = proc.sampleVersion.load(); sample = proc.getSample(); viewStart = 0; viewLen = 1; rebuild(); }
    repaint();
}

void Waveform::rebuild()
{
    peaks.clear();
    if (sample == nullptr || sample->data.length() == 0) return;
    const int cols = juce::jmax (1, getWidth() * 2), len = sample->data.length();
    peaks.resize ((size_t) cols);
    for (int c = 0; c < cols; ++c)
    {
        const int a = juce::jlimit (0, len - 1, (int) ((viewStart + viewLen * c / cols) * len));
        const int b = juce::jlimit (a + 1, len, (int) ((viewStart + viewLen * (c + 1) / cols) * len));
        float lo = 0, hi = 0;
        const int stride = juce::jmax (1, (b - a) / 256);
        for (int i = a; i < b; i += stride) { const float v = sample->data.l[(size_t) i]; lo = juce::jmin (lo, v); hi = juce::jmax (hi, v); }
        peaks[(size_t) c] = { lo, hi };
    }
}

void Waveform::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (ui::panel); g.fillRoundedRectangle (r, 6.0f);
    const float a = proc.value (p_selStart), b = proc.value (p_selEnd);
    const float x0 = toX (juce::jmin (a, b)), x1 = toX (juce::jmax (a, b));
    const float mid = r.getCentreY() + 4, amp = r.getHeight() * 0.38f;

    g.saveState(); g.reduceClipRegion (getLocalBounds());
    g.setColour (ui::grain.withAlpha (0.10f)); g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x0, 0, x1, r.getBottom()));
    juce::RectangleList<float> in, out;
    for (size_t c = 0; c < peaks.size(); ++c)
    {
        const float x = (float) c * 0.5f;
        const juce::Rectangle<float> bar (x, mid - peaks[c].second * amp, 0.5f, juce::jmax (0.6f, (peaks[c].second - peaks[c].first) * amp));
        (x >= x0 && x <= x1 ? in : out).addWithoutMerging (bar);
    }
    g.setColour (ui::dim.withAlpha (0.45f)); g.fillRectList (out);
    g.setColour (ui::grain);                 g.fillRectList (in);

    for (auto& gp : proc.engine.uiGrainPos)
    {
        const float v = gp.load();
        if (v >= 0) { g.setColour (ui::mangle.withAlpha (0.75f)); g.fillEllipse (toX (v) - 2.0f, r.getBottom() - 15.0f - (float) ((&gp - proc.engine.uiGrainPos.data()) % 5) * 4.0f, 4.0f, 4.0f); }
    }
    const float scan = proc.engine.uiScanPos.load();
    if (scan >= 0) { g.setColour (ui::mangle); g.fillRect (toX (scan) - 0.75f, 20.0f, 1.5f, r.getHeight() - 22.0f); }

    g.setColour (ui::text);
    for (float x : { x0, x1 }) { g.fillRect (x - 1.0f, 0.0f, 2.0f, r.getHeight()); }
    g.fillRoundedRectangle (x0 - 1.0f, r.getBottom() - 22.0f, 9.0f, 22.0f, 2.0f);
    g.fillRoundedRectangle (x1 - 8.0f, 20.0f, 9.0f, 22.0f, 2.0f);
    g.restoreState();

    g.setFont (font (12.0f)); g.setColour (ui::dim);
    if (sample != nullptr)
    {
        const double secs = sample->data.length() / sample->data.rate;
        juce::String info = sample->data.length() > 0 ? sample->name : "Missing file: " + sample->name + " (load it again)";
        if (sample->data.length() > 0)
        {
            info << "   |   selection " << juce::String (juce::jmin (a, b) * secs, 3) << " s to " << juce::String (juce::jmax (a, b) * secs, 3)
                 << " s  (" << juce::String (std::abs (b - a) * secs, 3) << " s of " << juce::String (secs, 2) << " s)";
            if (! sample->isDemo && sample->embedded.getSize() == 0) info << "   |   long file: project stores its path only";
        }
        g.drawText (info, getLocalBounds().reduced (10, 4).removeFromTop (16), juce::Justification::centredLeft, true);
    }
}

void Waveform::set (int id, double v)
{
    if (auto* p = proc.apvts.getParameter (kParams[id].id)) p->setValueNotifyingHost (p->convertTo0to1 ((float) juce::jlimit (0.0, 1.0, v)));
}

void Waveform::gesture (bool begin)
{
    for (int id : { p_selStart, p_selEnd }) if (auto* p = proc.apvts.getParameter (kParams[id].id)) { if (begin) p->beginChangeGesture(); else p->endChangeGesture(); }
}

void Waveform::mouseDown (const juce::MouseEvent& e)
{
    startAtDown = juce::jmin (proc.value (p_selStart), proc.value (p_selEnd));
    endAtDown   = juce::jmax (proc.value (p_selStart), proc.value (p_selEnd));
    anchor = toNorm (e.position.x);
    if (e.mods.isPopupMenu())
    {
        proc.setParamWithGesture (p_position, (float) juce::jlimit (0.0, 1.0, (anchor - startAtDown) / juce::jmax (1.0e-6, endAtDown - startAtDown)));
        drag = Drag::none; return;
    }
    const float ds = std::abs (e.position.x - toX (startAtDown)), de = std::abs (e.position.x - toX (endAtDown));
    if (juce::jmin (ds, de) < 10.0f)                                         drag = ds < de ? Drag::start : Drag::end;
    else if (anchor > startAtDown && anchor < endAtDown && ! e.mods.isShiftDown() && endAtDown - startAtDown < 0.999) drag = Drag::move;
    else                                                                     drag = Drag::create;
    gesture (true);
}

void Waveform::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none || sample == nullptr || sample->data.length() == 0) return;
    const double minLen = juce::jmin (1.0, 0.005 * sample->data.rate / sample->data.length());
    const double n = juce::jlimit (0.0, 1.0, toNorm (e.position.x));
    if (drag == Drag::start)      set (p_selStart, juce::jmin (n, endAtDown - minLen));
    else if (drag == Drag::end)   set (p_selEnd, juce::jmax (n, startAtDown + minLen));
    else if (drag == Drag::move)  { const double len = endAtDown - startAtDown, s = juce::jlimit (0.0, 1.0 - len, startAtDown + n - anchor); set (p_selStart, s); set (p_selEnd, s + len); }
    else if (std::abs (e.getDistanceFromDragStartX()) > 3) { set (p_selStart, juce::jmin (anchor, n)); set (p_selEnd, juce::jmax (anchor + minLen, n)); }
    repaint();
}

void Waveform::mouseUp (const juce::MouseEvent&) { if (drag != Drag::none) gesture (false); drag = Drag::none; }

void Waveform::mouseMove (const juce::MouseEvent& e)
{
    const bool edge = std::abs (e.position.x - toX (proc.value (p_selStart))) < 10.0f || std::abs (e.position.x - toX (proc.value (p_selEnd))) < 10.0f;
    setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void Waveform::mouseDoubleClick (const juce::MouseEvent&) { if (viewLen < 0.999) showAll(); else zoomToSelection(); }
void Waveform::showAll() { viewStart = 0; viewLen = 1; rebuild(); repaint(); }

void Waveform::zoomToSelection()
{
    const double a = juce::jmin (proc.value (p_selStart), proc.value (p_selEnd)), b = juce::jmax (proc.value (p_selStart), proc.value (p_selEnd));
    viewLen = juce::jlimit (1.0e-4, 1.0, (b - a) * 1.25); viewStart = juce::jlimit (0.0, 1.0 - viewLen, a - (viewLen - (b - a)) * 0.5); rebuild(); repaint();
}

void Waveform::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
        viewStart -= (std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * viewLen * 0.5;
    else
    {
        const double at = toNorm (e.position.x), frac = (at - viewStart) / viewLen;
        viewLen = juce::jlimit (1.0e-4, 1.0, viewLen * std::pow (2.0, -w.deltaY * 1.5));
        viewStart = at - frac * viewLen;
    }
    viewStart = juce::jlimit (0.0, 1.0 - viewLen, viewStart);
    rebuild(); repaint();
}

//==============================================================================
ShiverMillEditor::ShiverMillEditor (ShiverMillProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), wave (p),
      drone     (p, p_drone,     "DRONE",     ui::grain,  "Hold a C3 without MIDI, handy for sound design."),
      keyTrack  (p, p_keyTrack,  "KEY TRACK", ui::mangle, "Comb tuning follows the MIDI note you play."),
      monoLow   (p, p_monoLow,   "MONO LOW",  ui::low,    "Sums everything under the crossover to mono."),
      combLfoOn (p, p_combLfoOn, "COMB LFO",  ui::lfo,    "Tempo-synced self-modulation of comb tuning."),
      scanLfoOn (p, p_scanLfoOn, "SCAN LFO",  ui::lfo,    "Tempo-synced self-modulation of the grain scan point."),
      patOn     (p, p_patOn,     "PATTERN",   ui::pattern, "Uneven rhythmic chop ahead of the resonators, locked to the DAW. Also fires the Thump."),
      glitchOn  (p, p_glitchOn,  "GLITCH",    ui::pattern, "Tempo-synced stutter and buffer-repeat on the mangled bands. The low end is never glitched."),
      bedOn     (p, p_bedOn,     "BED SPLIT", ui::lfo,     "Splits the mangled band so the lower part (the bed) can stay steadier than the top."),
      gateRate     (p, p_gateRate,     "Shiver gate rate"),
      combLfoRate  (p, p_combLfoRate,  "Comb LFO cycle length"),
      combLfoShape (p, p_combLfoShape, "Comb LFO shape"),
      scanLfoRate  (p, p_scanLfoRate,  "Scan LFO cycle length"),
      scanLfoShape (p, p_scanLfoShape, "Scan LFO shape"),
      patSel       (p, p_patSel,       "16-step pattern. From Seed makes a new one with each Randomize."),
      patRate      (p, p_patRate,      "Length of one pattern step"),
      glitchStep   (p, p_glitchStep,   "How often the plugin decides whether to start a repeat"),
      glitchSize   (p, p_glitchSize,   "Length of the slice that gets repeated"),
      gate2Rate    (p, p_gate2Rate,    "Second gate speed. Combines with the Shiver gate for layered rhythms."),
      subFollow    (p, p_subFollow,    "Makes the sub move with the sound. Rhythm: gated by the pattern and gates. Level: rides the grain loudness. Pitch: follows the comb's pitch movement.")
{
    const int savedWidth = proc.editorWidth.load();
    setLookAndFeel (&look);
    addAndMakeVisible (content);

    struct K { int id; const char* title; juce::Colour c; const char* tip; };
    // Order matters: layout() places these by index.
    const K list[] = {
        { p_position, "POSITION", ui::grain, "Where in the selection grains are born." },
        { p_scan, "SCAN", ui::grain, "How fast the read point travels. 0 freezes, negative runs backwards." },
        { p_size, "SIZE", ui::grain, "Length of each grain." },
        { p_density, "DENSITY", ui::grain, "Grains per second. Low values stutter, high values smear into tone." },
        { p_jitter, "JITTER", ui::grain, "Random spread of grain start points." },
        { p_timing, "CHAOS", ui::grain, "Irregularity of grain timing and length." },
        { p_pitch, "PITCH", ui::grain, "Transpose grains." },
        { p_spray, "SPRAY", ui::grain, "Random detune per grain." },
        { p_shards, "SHARDS", ui::grain, "Chance a grain jumps by an octave or more." },
        { p_reverse, "REVERSE", ui::grain, "Chance a grain plays backwards." },
        { p_shape, "SOFTNESS", ui::grain, "Low = hard clicking edges, high = smooth clouds." },
        { p_spread, "SPREAD", ui::grain, "Random panning per grain." },

        { p_combTune, "COMB TUNE", ui::mangle, "Pitch of the metallic resonator." },
        { p_combInt, "INTERVAL", ui::mangle, "Distance to the second comb. Odd values sound more clangorous." },
        { p_combFb, "FEEDBACK", ui::mangle, "Ring time. Negative gives a hollow, odd-harmonic tone." },
        { p_combDamp, "DAMP", ui::mangle, "Darkens the comb ringing." },
        { p_combMix, "COMB MIX", ui::mangle, "Amount of comb resonance." },
        { p_shift, "SHIFT", ui::mangle, "Frequency shifter: knocks harmonics out of tune." },
        { p_shiftMix, "SHIFT MIX", ui::mangle, "Amount of frequency shifting." },
        { p_drive, "DRIVE", ui::mangle, "Saturation on the high band." },
        { p_fold, "FOLD", ui::mangle, "Wavefolding for screeching overtones." },
        { p_crush, "CRUSH", ui::mangle, "Bit reduction." },
        { p_downs, "DOWNSAMPLE", ui::mangle, "Sample-rate reduction." },
        { p_gate, "SHIVER", ui::mangle, "Depth of the tempo-synced chop on the high band." },

        { p_attack, "ATTACK", ui::grain, "Note fade-in." },
        { p_release, "RELEASE", ui::grain, "Note fade-out." },

        { p_xover, "CROSSOVER", ui::low, "Split point. Below stays solid, above gets mangled." },
        { p_lowDrive, "LOW DRIVE", ui::low, "Warm saturation on the low band." },
        { p_lowLevel, "LOW LEVEL", ui::low, "Volume of the low band." },
        { p_sub, "SUB", ui::low, "Sine two octaves below the played note." },
        { p_highLevel, "HIGH LEVEL", ui::low, "Volume of the mangled high band." },

        { p_combLfoDepth, "DEPTH", ui::lfo, "Comb pitch sweep in semitones." },
        { p_scanLfoDepth, "DEPTH", ui::lfo, "How far the scan point swings across the selection." },

        { p_harsh, "HARSHNESS", ui::post, "Right: more bite and clipping. Left: smoother and darker." },
        { p_biteFreq, "BITE FREQ", ui::post, "Frequency the Harshness and Tame controls work around." },
        { p_tame, "TAME", ui::post, "Ducks painful highs only when they get loud." },
        { p_body, "BODY", ui::post, "Low-mid bell at 320 Hz." },
        { p_air, "AIR", ui::post, "High shelf at 9 kHz." },
        { p_smash, "SMASH", ui::post, "Compression." },
        { p_lowCut, "LOW CUT", ui::post, "Final high-pass." },
        { p_highCut, "HIGH CUT", ui::post, "Final low-pass." },
        { p_width, "WIDTH", ui::post, "Stereo width of the high band." },
        { p_space, "SPACE", ui::post, "Dark reverb." },
        { p_output, "OUTPUT", ui::post, "Master level. A safety limiter follows it." },

        { p_patDepth, "DEPTH", ui::pattern, "How completely the pattern's gaps are cut. Needs PATTERN on." },
        { p_hitBend, "HIT BEND", ui::pattern, "Comb pitch kick on each pattern hit. Needs PATTERN on." },
        { p_wash, "NOISE WASH", ui::pattern, "Broadband grit that follows the high band, strongest on accents." },
        { p_ringAmt, "RING", ui::pattern, "Fixed metallic pitches that keep ringing through the gaps." },
        { p_ringNote, "RING TUNE", ui::pattern, "Pitch of the first ring resonator. Does not follow the keyboard." },
        { p_ringInt, "RING INT", ui::pattern, "Distance to the second ring resonator." },
        { p_ringTime, "RING TIME", ui::pattern, "How long the ring takes to die away." },
        { p_thump, "THUMP", ui::low, "Pitch-dropping low hit fired by the pattern. Needs PATTERN on." },
        { p_thumpNote, "THUMP TUNE", ui::low, "Pitch the thump lands on." },

        { p_glitchProb, "CHANCE", ui::pattern, "How likely each glitch step is to become a repeat. Needs GLITCH on." },
        { p_glitchRev, "REVERSE", ui::pattern, "Chance a repeat plays backwards." },
        { p_glitchPitch, "PITCH", ui::pattern, "Random pitch range of repeats, in whole semitones either way." },
        { p_glitchMix, "MIX", ui::pattern, "How completely a repeat replaces the live sound." },
        { p_bedSplit, "SPLIT", ui::lfo, "Frequency dividing the bed (below) from the top (above). Needs BED SPLIT on." },
        { p_bedChop, "BED CHOP", ui::lfo, "How much of the gates and pattern cuts also reach the bed. Low keeps it steady." },
        { p_carve, "CARVE", ui::lfo, "Ducks the bed briefly whenever the top hits, to open space." },
        { p_gate2, "DEPTH", ui::mangle, "Depth of the second gate. 0 turns it off." },

        { p_bedLevel, "BED LEVEL", ui::lfo, "Volume of the bed (the mangled band between the crossover and the split). Needs BED SPLIT on." },
        { p_bedWidth, "BED WIDTH", ui::lfo, "Stereo width of the bed alone. Left is mono and centred, right is wide. Needs BED SPLIT on." },
        { p_topWidth, "TOP WIDTH", ui::lfo, "Stereo width of everything above the split, so the highs can go wide while the bed stays put. Needs BED SPLIT on." },
        { p_subFollowAmt, "FOLLOW AMT", ui::low, "How strongly the sub follows the mode chosen at left. 0 leaves the sub as it was." } };
    for (const auto& k : list) content.addAndMakeVisible (knobs.add (new Knob (p, k.id, k.title, k.c, k.tip)));

    for (juce::Component* c : { (juce::Component*) &wave, (juce::Component*) &drone, (juce::Component*) &keyTrack, (juce::Component*) &monoLow,
                                (juce::Component*) &combLfoOn, (juce::Component*) &scanLfoOn, (juce::Component*) &gateRate, (juce::Component*) &combLfoRate,
                                (juce::Component*) &combLfoShape, (juce::Component*) &scanLfoRate, (juce::Component*) &scanLfoShape, (juce::Component*) &presetsButton,
                                (juce::Component*) &patOn, (juce::Component*) &patSel, (juce::Component*) &patRate,
                                (juce::Component*) &glitchOn, (juce::Component*) &bedOn, (juce::Component*) &glitchStep, (juce::Component*) &glitchSize, (juce::Component*) &gate2Rate, (juce::Component*) &subFollow })
        content.addAndMakeVisible (c);

    for (auto* b : { &loadButton, &randomButton, &nudgeButton, &sizeButton, &zoomSelButton, &zoomAllButton, &helpButton, &fileButton }) { content.addAndMakeVisible (b); b->setWantsKeyboardFocus (false); }
    content.addAndMakeVisible (undoButton); content.addAndMakeVisible (redoButton);
    undoButton.setWantsKeyboardFocus (false); redoButton.setWantsKeyboardFocus (false);
    randomButton.setColour (juce::TextButton::buttonColourId, ui::mangle);
    randomButton.setColour (juce::TextButton::textColourOffId, ui::bg);
    randomButton.setTooltip ("New random grain, mangle and LFO settings. Your selection, split and post controls stay put.");
    nudgeButton.setTooltip ("Small random variation of the current sound.");
    undoButton.setTooltip ("Undo (Ctrl+Z). Steps back through knob moves, randomize, nudge and presets.");
    redoButton.setTooltip ("Redo (Ctrl+Shift+Z or Ctrl+Y).");
    helpButton.setTooltip ("Turn the hover help on or off.");
    fileButton.setTooltip ("Save, import and export presets.");
    helpButton.setClickingTogglesState (true);
    helpButton.setColour (juce::TextButton::buttonOnColourId, ui::low);
    helpButton.onClick = [this] { setHelpOn (helpButton.getToggleState()); };
    fileButton.onClick = [this] { presetMenu(); };
    loadButton.onClick   = [this] { chooseFile(); };
    randomButton.onClick = [this] { proc.randomise(); };
    nudgeButton.onClick  = [this] { proc.nudge(); };
    undoButton.onClick   = [this] { proc.undo(); };
    redoButton.onClick   = [this] { proc.redo(); };
    sizeButton.onClick   = [this] { sizeMenu(); };
    zoomSelButton.onClick = [this] { wave.zoomToSelection(); };
    zoomAllButton.onClick = [this] { wave.showAll(); };

    presetsButton.setTooltip ("Starting points: grouped by style, plus your own saved presets.");
    presetsButton.onClick = [this] { startingPointsMenu(); };

    {   // hover help is remembered between sessions (default on)
        bool on = true;
        if (auto xml = juce::XmlDocument::parse (ShiverMillProcessor::presetsFolder().getSiblingFile ("settings.xml"))) on = xml->getBoolAttribute ("help", true);
        helpButton.setToggleState (on, juce::dontSendNotification);
        setHelpOn (on);
    }
    addMouseListener (this, true);
    setWantsKeyboardFocus (true);
    content.setSize (kW, kH);
    layout();

    // Free corner-drag resizing with a locked aspect ratio, so every element scales together.
    setResizable (true, true);
    setResizeLimits (kW / 2, kH / 2, kW * 5 / 2, kH * 5 / 2);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    int w = savedWidth;
    if (w <= 0)
    {
        w = kW;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            w = juce::jmin (kW, (int) (d->userArea.getWidth() * 0.92), (int) (d->userArea.getHeight() * 0.85 * kW / kH));
    }
    w = juce::jlimit (kW / 2, kW * 5 / 2, w);
    setSize (w, juce::roundToInt ((double) w * kH / kW));
    startTimerHz (30);
    timerCallback();
}

ShiverMillEditor::~ShiverMillEditor() { stopTimer(); removeMouseListener (this); tooltips.reset(); setLookAndFeel (nullptr); }

void ShiverMillEditor::setHelpOn (bool on)
{
    tooltips.reset();
    if (on) tooltips = std::make_unique<juce::TooltipWindow> (this, 450);
    auto file = ShiverMillProcessor::presetsFolder().getSiblingFile ("settings.xml");
    juce::XmlElement root ("ShiverMillSettings"); root.setAttribute ("help", on);
    file.getParentDirectory().createDirectory();
    root.writeTo (file);
}

bool ShiverMillEditor::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    if (! m.isCommandDown() && ! m.isCtrlDown()) return false;
    const auto c = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());
    if (c == 'z' || k.getKeyCode() == 'Z') { if (m.isShiftDown()) proc.redo(); else proc.undo(); return true; }
    if (c == 'y' || k.getKeyCode() == 'Y') { proc.redo(); return true; }
    return false;
}

void ShiverMillEditor::startingPointsMenu()
{
    juce::PopupMenu m;
    const auto& list = factoryPresets();
    for (const char* style : { "Original", "Studies", "Gated and glitchy" })
    {
        juce::PopupMenu sub;
        for (int i = 0; i < (int) list.size(); ++i) if (std::string (presetStyle (i)) == style) sub.addItem (i + 1, list[(size_t) i].name);
        m.addSubMenu (style, sub);
    }
    const auto names = proc.userPresetNames();
    if (names.size() > 0)
    {
        juce::PopupMenu mine;
        for (int i = 0; i < names.size(); ++i) mine.addItem (1000 + i, names[i]);
        m.addSubMenu ("My presets", mine);
    }
    juce::Component::SafePointer<ShiverMillEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetsButton),
                     [safe] (int id)
                     {
                         if (safe == nullptr || id <= 0) return;
                         if (id < 1000) safe->proc.loadPreset (id - 1);
                         else { const auto names = safe->proc.userPresetNames(); if (id - 1000 < names.size()) safe->proc.loadPresetFile (ShiverMillProcessor::presetsFolder().getChildFile (names[id - 1000] + ".smpreset")); }
                     });
}

void ShiverMillEditor::presetMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Save preset...");
    m.addItem (2, "Import presets...");
    m.addItem (3, "Export current preset...");
    m.addSeparator();
    m.addItem (4, "Show presets folder");
    juce::Component::SafePointer<ShiverMillEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&fileButton),
                     [safe] (int r)
                     {
                         if (safe == nullptr) return;
                         if (r == 1 || r == 3) safe->chooseExportPreset();
                         else if (r == 2) safe->chooseImportPresets();
                         else if (r == 4) { ShiverMillProcessor::presetsFolder().createDirectory(); if (fileDialogsEnabled) ShiverMillProcessor::presetsFolder().revealToUser(); }
                     });
}

void ShiverMillEditor::chooseExportPreset()
{
    if (! fileDialogsEnabled) return;
    ShiverMillProcessor::presetsFolder().createDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Save preset", ShiverMillProcessor::presetsFolder().getChildFile ("My Preset.smpreset"), "*.smpreset");
    juce::Component::SafePointer<ShiverMillEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr || fc.getResult() == juce::File()) return;
                              auto f = fc.getResult(); if (! f.hasFileExtension ("smpreset")) f = f.withFileExtension ("smpreset");
                              const bool ok = safe->proc.exportPresetFile (f, f.getFileNameWithoutExtension());
                              safe->message = ok ? "Saved " + f.getFileNameWithoutExtension() : "Couldn't save that preset";
                              safe->content.repaint();
                          });
}

void ShiverMillEditor::chooseImportPresets()
{
    if (! fileDialogsEnabled) return;
    chooser = std::make_unique<juce::FileChooser> ("Import presets", juce::File(), "*.smpreset");
    juce::Component::SafePointer<ShiverMillEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectMultipleItems | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr) return;
                              juce::StringArray paths; for (auto& f : fc.getResults()) paths.add (f.getFullPathName());
                              if (! paths.isEmpty()) safe->importPresets (paths);
                          });
}

void ShiverMillEditor::importPresets (const juce::StringArray& paths)
{
    juce::String msg; proc.importPresetFiles (paths, msg);
    message = msg; content.repaint();
}

void ShiverMillEditor::paint (juce::Graphics& g) { g.fillAll (ui::bg); }

void ShiverMillEditor::resized()
{
    const float s = juce::jmin ((float) getWidth() / kW, (float) getHeight() / kH);
    content.setTransform (juce::AffineTransform::scale (s));
    content.setTopLeftPosition (0, 0);
    proc.editorWidth = getWidth();
}

void ShiverMillEditor::layout()
{
    loadButton.setBounds (196, 14, 108, 28);
    helpButton.setBounds (158, 14, 28, 28);
    presetsButton.setBounds (312, 14, 180, 28);
    fileButton.setBounds (496, 14, 28, 28);
    drone.setBounds (530, 14, 76, 28);
    randomButton.setBounds (636, 12, 130, 32);
    nudgeButton.setBounds (774, 14, 70, 28);
    undoButton.setBounds (852, 14, 28, 28);
    redoButton.setBounds (884, 14, 28, 28);
    sizeButton.setBounds (1028, 14, 60, 28);

    wave.setBounds (12, 58, 980, 168);
    zoomSelButton.setBounds (816, 230, 84, 20);
    zoomAllButton.setBounds (908, 230, 84, 20);

    auto place = [this] (int index, int x, int y, int w, int h) { knobs[index]->setBounds (x, y, w, h); };
    for (int i = 0; i < 12; ++i) place (i,      18 + (i % 6) * 87, 290 + (i / 6) * 96, 85, 92);
    for (int i = 0; i < 12; ++i) place (12 + i, 562 + (i % 6) * 87, 290 + (i / 6) * 96, 85, 92);
    place (24, 998, 56, 90, 88); place (25, 998, 146, 90, 88);
    for (int i = 0; i < 5; ++i)  place (26 + i, 16 + (i % 3) * 88, 520 + (i / 3) * 96, 86, 92);
    monoLow.setBounds (196, 648, 78, 28);
    keyTrack.setBounds (872, 261, 92, 22);
    gateRate.setBounds (1000, 261, 80, 22);

    combLfoOn.setBounds (300, 526, 168, 24); combLfoRate.setBounds (300, 556, 168, 22); combLfoShape.setBounds (300, 584, 168, 22);
    place (31, 478, 524, 86, 92);
    scanLfoOn.setBounds (300, 622, 168, 24); scanLfoRate.setBounds (300, 652, 168, 22); scanLfoShape.setBounds (300, 680, 168, 22);
    place (32, 478, 618, 86, 92);

    place (33, 588, 540, 112, 140);
    for (int i = 0; i < 10; ++i) place (34 + i, 704 + (i % 5) * 76, 520 + (i / 5) * 96, 74, 92);
    patOn.setBounds (22, 738, 168, 24); patSel.setBounds (22, 768, 168, 22); patRate.setBounds (22, 796, 168, 22);
    for (int i = 0; i < 7; ++i) place (44 + i, 202 + i * 96, 730, 90, 94);
    for (int i = 0; i < 2; ++i) place (51 + i, 888 + i * 100, 730, 96, 94);

    glitchOn.setBounds (22, 870, 168, 24); glitchStep.setBounds (60, 900, 130, 22); glitchSize.setBounds (60, 928, 130, 22);
    for (int i = 0; i < 4; ++i) place (53 + i, 202 + i * 92, 866, 90, 100);
    bedOn.setBounds (580, 870, 120, 24);
    for (int i = 0; i < 3; ++i) place (57 + i, 706 + i * 88, 866, 86, 100);
    gate2Rate.setBounds (984, 870, 96, 22); place (60, 984, 896, 96, 76);

    for (int i = 0; i < 3; ++i) place (61 + i, 22 + i * 92, 1000, 90, 92);
    subFollow.setBounds (580, 1004, 130, 24); place (64, 730, 1000, 90, 92);
}

void ShiverMillEditor::paintContent (juce::Graphics& g)
{
    g.fillAll (ui::bg);
    g.setColour (ui::text);  g.setFont (font (24.0f, true)); g.drawText ("SHIVERMILL", 14, 10, 180, 24, juce::Justification::centredLeft);
    g.setColour (ui::dim);   g.setFont (font (10.5f));       g.drawText ("GRANULAR MANGLER", 15, 33, 180, 14, juce::Justification::centredLeft);
    g.setFont (font (12.0f)); g.drawText (juce::String (proc.hostBpm.load(), 1) + " BPM", 922, 14, 98, 14, juce::Justification::centred);

    const float level = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (proc.engine.uiPeak.load(), -60.0f) + 60.0f) / 60.0f);
    g.setColour (ui::edge); g.fillRect (926.0f, 33.0f, 90.0f, 6.0f);
    g.setColour (level > 0.97f ? ui::post : ui::low); g.fillRect (926.0f, 33.0f, 90.0f * level, 6.0f);

    if (message.isNotEmpty()) { g.setColour (ui::post); g.setFont (font (12.0f)); g.drawText (message, 14, 230, 790, 20, juce::Justification::centredLeft); }

    auto panel = [&g] (juce::Rectangle<int> r, const juce::String& title, juce::Colour c)
    {
        g.setColour (ui::panel); g.fillRoundedRectangle (r.toFloat(), 6.0f);
        g.setColour (c); g.fillRoundedRectangle ((float) r.getX() + (title.isEmpty() ? 3.0f : 10.0f), (float) r.getY() + 10, 4.0f, title.isEmpty() ? 100.0f : 12.0f, 2.0f);
        g.setFont (font (13.0f, true)); g.drawText (title, r.getX() + 20, r.getY() + 7, 220, 18, juce::Justification::centredLeft);
    };
    panel ({ 12, 256, 532, 228 }, "GRAINS", ui::grain);
    panel ({ 556, 256, 532, 228 }, "MANGLE  (high band)", ui::mangle);
    panel ({ 12, 488, 270, 228 }, "SPLIT / LOW END", ui::low);
    panel ({ 290, 488, 286, 228 }, "SYNC LFOs", ui::lfo);
    panel ({ 584, 488, 504, 228 }, "AFTER THE MANGLE", ui::post);

    panel ({ 12, 720, 1076, 120 }, "", ui::pattern);
    panel ({ 12, 844, 1076, 128 }, "", ui::mangle);
    panel ({ 12, 976, 1076, 120 }, "", ui::lfo);
    g.setColour (ui::dim); g.setFont (font (11.0f, true));
    g.drawText ("SEPARATION  (needs BED SPLIT on)", 22, 981, 300, 16, juce::Justification::centredLeft);
    g.drawText ("SUB FOLLOW  (how the sub moves with the sound)", 580, 981, 360, 16, juce::Justification::centredLeft);
    g.setFont (font (11.0f));
    g.drawFittedText ("Bed = the mangled band between the crossover and the split. Top = everything above the split. Give the bed a different level and width from the top to keep the mix tight but separated.", 310, 1004, 250, 64, juce::Justification::topLeft, 4);
    g.drawFittedText ("Rhythm gates the sub with the pattern. Level rides the grain loudness. Pitch follows the comb's pitch movement.", 580, 1036, 140, 56, juce::Justification::topLeft, 4);
    g.setColour (ui::dim); g.setFont (font (11.0f, true));
    g.drawText ("GLITCH  (mangled bands only)", 22, 849, 230, 16, juce::Justification::centredLeft);
    g.drawText ("BED  (between crossover and split)", 580, 849, 260, 16, juce::Justification::centredLeft);
    g.drawText ("GATE B", 984, 849, 96, 16, juce::Justification::centredLeft);
    g.setFont (font (11.0f)); g.drawText ("STEP", 22, 900, 36, 22, juce::Justification::centredLeft); g.drawText ("SIZE", 22, 928, 36, 22, juce::Justification::centredLeft);
    g.setColour (ui::low); g.fillRect (874.0f, 736.0f, 1.0f, 88.0f);
    const int now = proc.engine.uiStep.load();
    for (int i = 0; i < 16; ++i)
    {
        const int v = Engine::patternStep ((int) proc.value (p_patSel), i, (int) proc.value (p_seed));
        const float x = 22.0f + (float) i * 10.6f, h = (v & 3) == 2 ? 12.0f : (v & 3) == 1 ? 8.0f : 2.0f;
        g.setColour (i == now ? ui::text : (v & 3) != 0 ? ui::pattern : ui::edge.brighter (0.3f));
        g.fillRect (x, 833.0f - h, 8.0f, h);
        if ((v & 4) != 0) { g.setColour (ui::low); g.fillRect (x, 834.0f, 8.0f, 2.0f); }
    }

    g.setColour (ui::dim); g.setFont (font (11.0f));
    g.drawText ("GATE", 966, 263, 32, 18, juce::Justification::centredRight);
    const float note = proc.engine.uiCombNote.load();
    g.drawText ("comb " + juce::String (juce::roundToInt (440.0f * std::pow (2.0f, (note - 69.0f) / 12.0f))) + " Hz", 770, 263, 94, 18, juce::Justification::centredRight);
}

void ShiverMillEditor::paintOver (juce::Graphics& g)
{
    if (! dragOver) return;
    g.setColour (ui::low.withAlpha (0.8f)); g.drawRect (getLocalBounds().toFloat().reduced (2.0f), 3.0f);
}

void ShiverMillEditor::timerCallback()
{
    undoButton.setEnabled (proc.canUndo());
    redoButton.setEnabled (proc.canRedo());
    if (++tickCount % 3 == 0) proc.captureTick (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown());
    wave.refresh();
    content.repaint (556, 256, 532, 30);
    content.repaint (20, 819, 180, 19);
    content.repaint (918, 8, 106, 40);
}

void ShiverMillEditor::chooseFile()
{
    if (! fileDialogsEnabled) return;
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound source", juce::File(), proc.wildcard());
    juce::Component::SafePointer<ShiverMillEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc) { if (safe != nullptr && fc.getResult().existsAsFile()) safe->load (fc.getResult()); });
}

void ShiverMillEditor::load (const juce::File& f)
{
    juce::String error;
    message = proc.loadFile (f, error) ? juce::String() : error;
    content.repaint();
}

void ShiverMillEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false; content.repaint();
    juce::StringArray presetFiles; juce::File audio;
    for (auto& f : files)
    {
        if (juce::File (f).hasFileExtension ("smpreset")) presetFiles.add (f);
        else if (audio == juce::File()) audio = juce::File (f);
    }
    if (! presetFiles.isEmpty()) importPresets (presetFiles);
    if (audio != juce::File()) load (audio);
}

void ShiverMillEditor::sizeMenu()
{
    juce::PopupMenu m;
    for (int pct : { 60, 75, 100, 125, 150, 175, 200 }) m.addItem (pct, juce::String (pct) + "%", true, std::abs (getWidth() - kW * pct / 100) < 4);
    juce::Component::SafePointer<ShiverMillEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sizeButton),
                     [safe] (int pct) { if (safe != nullptr && pct > 0) safe->setSize (kW * pct / 100, kH * pct / 100); });
}
