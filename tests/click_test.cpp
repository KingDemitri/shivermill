// Click storm: puts the editor in a real window and sends real mouse events through the window's peer while another thread
// calls processBlock, like a DAW's audio thread. It first proves the clicks land (a knob drag changes its value, a toggle
// flips, menus open and can be clicked inside), and fails if they don't. Run it under xvfb-run, ideally with a sanitizer build.
#include "../Source/PluginEditor.h"
#include <thread>
#include <cstdio>

#if JUCE_LINUX
 extern "C" void smKeepX11Atoms();
#endif

static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("FAIL: %s\n", msg); ++fails; } } while (0)

template <typename T> static void collect (juce::Component& c, std::vector<T*>& out)
{
    for (auto* child : c.getChildren()) { if (auto* t = dynamic_cast<T*> (child)) out.push_back (t); collect (*child, out); }
}

int main()
{
#if JUCE_LINUX
    smKeepX11Atoms();
#endif
    juce::ScopedJuceInitialiser_GUI init;
    ShiverMillEditor::fileDialogsEnabled = false;       // no OS dialogs during the storm
    ShiverMillProcessor p; p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    e->addToDesktop (0); e->setVisible (true);
    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    pump (200);

    std::atomic<bool> stop { false };
    std::thread audio ([&] { juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; juce::Random r (9);
        while (! stop) { m.clear(); if (r.nextInt (30) == 0) m.addEvent (juce::MidiMessage::noteOn (1, 30 + r.nextInt (60), 0.8f), 0); p.processBlock (b, m); juce::Thread::sleep (1); } });

    juce::int64 t = juce::Time::currentTimeMillis();
    auto send = [&] (juce::ComponentPeer* peer, juce::Point<float> at, bool down, bool right, juce::ModifierKeys extra = {})
    {
        if (peer == nullptr) return;
        const auto mods = juce::ModifierKeys (down ? (right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier) : 0).withFlags (extra.getRawFlags());
        peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, at, mods, 0.5f, 0.0f, t += 400);
    };
    auto* peer = e->getPeer();
    CHECK (peer != nullptr, "editor has a real window");
    auto centreOf = [&] (juce::Component& c) { return e->getLocalPoint (&c, c.getLocalBounds().getCentre().toFloat()); };
    auto clickAt = [&] (juce::Point<float> at, bool right = false) { send (peer, at, false, false); pump (4); send (peer, at, true, right); pump (4); send (peer, at, false, false); pump (6); };

    // ---- prove the clicks land ----
    std::vector<juce::Slider*> sliders; collect (*e, sliders);
    std::vector<juce::TextButton*> buttons; collect (*e, buttons);
    CHECK (sliders.size() > 50, "the editor has its knobs");
    int knobChanged = 0, knobsTried = 0;
    for (auto* s : sliders)
    {
        if (! s->isShowing() || ! s->isEnabled() || knobsTried >= 6) continue;
        const double before = s->getValue(); const auto c = centreOf (*s); ++knobsTried;
        send (peer, c, false, false); pump (4); send (peer, c, true, false); pump (4);
        for (int k = 1; k <= 6; ++k) { send (peer, c.translated (0, -8.0f * (float) k), true, false); pump (3); }
        send (peer, c.translated (0, -48), false, false); pump (8);
        if (std::abs (s->getValue() - before) > 1.0e-9) ++knobChanged;
    }
    std::printf ("knob drags: %d of %d changed their value\n", knobChanged, knobsTried);
    CHECK (knobsTried >= 4 && knobChanged >= knobsTried - 1, "dragging a knob changes its parameter");

    int toggled = 0;
    for (auto* b : buttons) if (b->isShowing() && b->getClickingTogglesState() && b->getButtonText() != "?" && toggled < 1)
    { const bool before = b->getToggleState(); clickAt (centreOf (*b)); if (b->getToggleState() != before) ++toggled; clickAt (centreOf (*b)); }
    CHECK (toggled == 1, "clicking a toggle flips it");

    int popupClicks = 0, menusOpened = 0;
    auto desktopWindows = [] { return juce::Desktop::getInstance().getNumComponents(); };
    for (auto* b : buttons)
    {
        const auto txt = b->getButtonText();
        if (txt != "STARTING POINTS" && txt != "..." && txt != "SIZE") continue;
        const int before = desktopWindows();
        clickAt (centreOf (*b)); pump (150);
        if (desktopWindows() > before)
        {
            ++menusOpened;
            bool menuClosed = false;
            for (int i = desktopWindows() - 1; i >= 0 && ! menuClosed; --i)
                if (auto* comp = juce::Desktop::getInstance().getComponent (i); comp != nullptr && comp != e.get() && comp->getPeer() != nullptr)
                {
                    juce::Random rr (txt.length() + i);
                    juce::Component::SafePointer<juce::Component> alive (comp);
                    for (int k = 0; k < 4 && alive != nullptr; ++k)
                    {
                        auto* c = alive.getComponent(); if (c == nullptr) { menuClosed = true; break; }
                        const juce::Point<float> at ((float) c->getWidth() * 0.5f, (float) (6 + rr.nextInt (juce::jmax (1, c->getHeight() - 12))));
                        send (c->getPeer(), at, false, false); pump (30);
                        if (alive == nullptr) { menuClosed = true; break; }
                        send (alive->getPeer(), at, true, false); pump (10);
                        if (alive == nullptr) { menuClosed = true; break; }
                        send (alive->getPeer(), at, false, false); pump (60); ++popupClicks;
                        if (alive == nullptr || desktopWindows() <= before) { menuClosed = true; break; }
                    }
                }
        }
        juce::PopupMenu::dismissAllActiveMenus(); pump (60);
    }
    std::printf ("menus opened: %d, clicks inside menus: %d\n", menusOpened, popupClicks);
    CHECK (menusOpened >= 2, "menus open when their buttons are clicked");
    CHECK (popupClicks > 0, "clicks inside menus land");

    // undo/redo and keys
    const bool undoWasEnabled = p.canUndo();
    clickAt (centreOf (*e->getChildComponent (0)));   // harmless click on the content
    e->grabKeyboardFocus(); pump (20);
    (void) undoWasEnabled;

    // ---- the storm ----
    juce::Random r (5); int n = 0;
    std::vector<juce::Point<float>> spots;
    for (int y = 6; y < e->getHeight(); y += 31) for (int x = 6; x < e->getWidth(); x += 37) spots.push_back ({ (float) x, (float) y });
    for (auto s : spots)
    {
        if (s.x > e->getWidth() - 30 && s.y > e->getHeight() - 30) continue;     // the corner resizer
        const bool right = r.nextInt (12) == 0;
        send (peer, s, false, false); pump (n % 40 == 0 ? 600 : 4);
        send (peer, s, true, right); pump (3);
        send (peer, s.translated ((float) r.nextInt (40) - 20, (float) r.nextInt (40) - 20), true, right); pump (3);
        send (peer, s, false, false); pump (6);
        if (r.nextInt (15) == 0) { send (peer, s, true, false); pump (2); send (peer, s, false, false); pump (2); send (peer, s, true, false); pump (2); send (peer, s, false, false); pump (4); }   // double click
        if (r.nextInt (25) == 0) peer->handleKeyPress (juce::KeyPress ('z', juce::ModifierKeys::ctrlModifier, 'z'));
        if (r.nextInt (40) == 0) peer->handleKeyPress (juce::KeyPress ('z', juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::shiftModifier, 'z'));
        if (r.nextInt (7) == 0) { juce::PopupMenu::dismissAllActiveMenus(); pump (3); }
        ++n;
    }
    juce::PopupMenu::dismissAllActiveMenus(); pump (30);
    std::printf ("storm: %d click groups\n", n);

    for (int w : { 550, 1650, 1100 }) { e->setSize (w, juce::roundToInt (w * 1104.0 / 1100.0)); pump (100); }
    stop = true; audio.join();
    e.reset(); pump (100);
    std::printf ("%s (%d failures)\n", fails ? "FAILED" : "CLICK TEST PASSED", fails);
    return fails != 0;
}
