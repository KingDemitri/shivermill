#include "../Source/Presets.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
using namespace sm;

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf ("FAIL: %s\n", msg); ++fails; } } while (0)

static void defaults (float* p) { for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def; }

struct Out { std::vector<float> l, r; float peak = 0, rms = 0; bool finite = true; };
static Out render (const float* p, const SampleData& s, double sr, double secs, int block, bool playing = true, int note = 60, double offAt = -1)
{
    static Engine e; e.prepare (sr);
    Out o; const int n = (int) (sr * secs); o.l.resize ((size_t) n); o.r.resize ((size_t) n);
    if (note >= 0) e.noteOn (note, 0.9f, p);
    bool off = false;
    for (int i = 0; i < n; )
    {
        const int m = std::min (block, n - i);
        Transport t; t.bpm = 140; t.playing = playing; t.hasPpq = playing; t.ppq = i / sr * 140.0 / 60.0;
        if (! off && offAt >= 0 && i >= offAt * sr) { e.noteOff (note); off = true; }
        e.process (&o.l[(size_t) i], &o.r[(size_t) i], m, p, &s, t); i += m;
    }
    double acc = 0;
    for (int i = 0; i < n; ++i) { const float a = o.l[(size_t) i], b = o.r[(size_t) i]; if (! std::isfinite (a) || ! std::isfinite (b)) o.finite = false; o.peak = std::max (o.peak, std::max (std::abs (a), std::abs (b))); acc += a*a + b*b; }
    o.rms = (float) std::sqrt (acc / (2.0 * n));
    return o;
}

static void wav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb"); const uint32_t n = (uint32_t) l.size(), data = n*4;
    auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + data); std::fwrite ("WAVEfmt ", 1, 8, f); u32 (16); u16 (1); u16 (2); u32 ((uint32_t) sr); u32 ((uint32_t) sr*4); u16 (4); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (data);
    for (uint32_t i = 0; i < n; ++i) { u16 ((uint16_t) (int16_t) (l[i]*32767)); u16 ((uint16_t) (int16_t) (r[i]*32767)); }
    std::fclose (f);
}

int main (int argc, char** argv)
{
    SampleData s; makeDemoSource (s);
    float p[kNumParams];

    std::printf ("presets\n");
    for (size_t i = 0; i < factoryPresets().size(); ++i)
    {
        defaults (p); applyPreset ((int) i, p);
        for (int k = 0; k < kNumParams; ++k) CHECK (p[k] >= kParams[k].min - 1e-4f && p[k] <= kParams[k].max + 1e-4f, kParams[k].id);
        const Out o = render (p, s, 48000, 4.0, 512);
        std::printf ("  %-28s peak %.3f rms %.3f\n", factoryPresets()[i].name, o.peak, o.rms);
        CHECK (o.finite, "finite"); CHECK (o.peak <= 0.967f, "ceiling"); CHECK (o.rms > 0.02f, "audible");
        if (argc > 1) wav (std::string (argv[1]) + "/" + std::to_string (i) + ".wav", o.l, o.r, 48000);
    }

    std::printf ("500 randomisations\n");
    Rng r; r.seed (99); float worst = 1; int quiet = 0;
    for (int i = 0; i < 500; ++i)
    {
        defaults (p); randomiseParams (p, r); if (i % 2) { p[p_combLfoOn] = 1; p[p_scanLfoOn] = 1; } if (i % 3 == 0) nudgeParams (p, r);
        for (int k = 0; k < kNumParams; ++k) CHECK (p[k] >= kParams[k].min - 1e-3f && p[k] <= kParams[k].max + 1e-3f, kParams[k].id);
        const Out o = render (p, s, 44100, 0.8, 256, true, 36 + (int) (r.next() % 48));
        CHECK (o.finite, "random finite"); CHECK (o.peak <= 0.967f, "random ceiling"); worst = std::min (worst, o.rms); if (o.rms < 0.01f) ++quiet;
    }
    std::printf ("  quietest rms %.4f, near-silent results %d\n", worst, quiet);

    std::printf ("extremes\n");
    for (int pass = 0; pass < 3; ++pass)
    {
        Rng q; q.seed (5u + (unsigned) pass);
        for (int k = 0; k < kNumParams; ++k) p[k] = pass == 0 ? kParams[k].min : pass == 1 ? kParams[k].max : (q.uni() < 0.5f ? kParams[k].min : kParams[k].max);
        for (double sr : { 22050.0, 44100.0, 96000.0, 192000.0 }) { const Out o = render (p, s, sr, 0.5, 1, true, 127); CHECK (o.finite && o.peak <= 0.967f, "extreme"); const Out o2 = render (p, s, sr, 0.5, 4096, true, 0); CHECK (o2.finite && o2.peak <= 0.967f, "extreme low note"); }
    }
    SampleData tiny; tiny.l.assign (100, 0.5f); tiny.rate = 44100; defaults (p); CHECK (render (p, tiny, 48000, 0.5, 333).finite, "tiny mono sample");
    SampleData none; CHECK (render (p, none, 48000, 0.2, 64).peak < 1e-6f, "no sample is silent");

    std::printf ("determinism, block size, release\n");
    defaults (p); p[p_combLfoOn] = 1; p[p_scanLfoOn] = 1; p[p_combLfoShape] = 5;
    { const Out a = render (p, s, 48000, 2, 512), b = render (p, s, 48000, 2, 512); CHECK (a.l == b.l && a.r == b.r, "same seed gives same bounce"); }
    { const Out a = render (p, s, 48000, 2, 512), b = render (p, s, 48000, 2, 64); double d = 0, m = 0; for (size_t i = 0; i < a.l.size(); ++i) { d += std::pow (a.l[i]-b.l[i], 2); m += a.l[i]*a.l[i]; }
      std::printf ("  512 vs 64 block difference: %.1f dB\n", 10*std::log10 (d/m + 1e-12)); CHECK (d/m < 0.01, "block-size independent for multiples of 32"); }
    { p[p_release] = 100; p[p_space] = 0; const Out a = render (p, s, 48000, 3, 128, true, 60, 0.5); float tail = 0; for (size_t i = 100000; i < a.l.size(); ++i) tail = std::max (tail, std::abs (a.l[i])); std::printf ("  tail after release %.6f\n", tail); CHECK (tail < 0.003f, "note-off ends"); }
    { defaults (p); p[p_drone] = 1; CHECK (render (p, s, 48000, 1, 256, false, -1).rms > 0.02f, "drone plays without MIDI"); }
    { defaults (p); const Out a = render (p, s, 48000, 2, 256); p[p_combLfoOn] = 1; const Out b = render (p, s, 48000, 2, 256); CHECK (a.l != b.l, "comb LFO changes sound"); defaults (p); p[p_scanLfoOn] = 1; const Out c = render (p, s, 48000, 2, 256); CHECK (a.l != c.l, "scan LFO changes sound"); }

    std::printf ("pattern, ring, thump, wash\n");
    {
        defaults (p); const Out dry = render (p, s, 48000, 3, 256);
        p[p_patDepth] = 1; p[p_hitBend] = 5; p[p_thump] = 1; CHECK (render (p, s, 48000, 3, 256).l == dry.l, "pattern controls are inert while PATTERN is off");
        defaults (p); p[p_patOn] = 1; CHECK (render (p, s, 48000, 3, 256).l != dry.l, "pattern changes sound");
        for (int add : { (int) p_ringAmt, (int) p_wash, (int) p_thump, (int) p_hitBend }) { defaults (p); p[p_patOn] = 1; const Out a = render (p, s, 48000, 3, 256); p[add] = add == p_hitBend ? 6.0f : 0.8f; const Out b = render (p, s, 48000, 3, 256); CHECK (a.l != b.l && b.finite, kParams[add].id); }
        for (int pat = 0; pat < 8; ++pat) { defaults (p); p[p_patOn] = 1; p[p_patSel] = (float) pat; p[p_ringAmt] = 1; p[p_ringTime] = 8; p[p_thump] = 1; p[p_wash] = 1; const Out a = render (p, s, 48000, 3, 512); CHECK (a.finite && a.peak <= 0.967f && a.rms > 0.02f, "pattern stress"); }
        defaults (p); p[p_ringAmt] = 1; p[p_ringTime] = 8; p[p_release] = 100; p[p_space] = 0; const Out t = render (p, s, 48000, 14, 256, true, 60, 0.5); float tail = 0; for (size_t i = t.l.size() - 4800; i < t.l.size(); ++i) tail = std::max (tail, std::abs (t.l[i])); std::printf ("  longest ring tail after 13 s: %.6f\n", tail); CHECK (tail < 0.003f, "ring dies away");
    }

    std::printf ("glitch, bed, carve, gate B\n");
    {
        defaults (p); const Out dry = render (p, s, 48000, 3, 256);
        p[p_glitchProb] = 1; p[p_glitchRev] = 1; p[p_glitchPitch] = 12; p[p_glitchMix] = 1; p[p_bedSplit] = 3000; p[p_bedChop] = 1; p[p_carve] = 1;
        CHECK (render (p, s, 48000, 3, 256).l == dry.l, "glitch, bed and carve controls are inert while their switches are off");
        defaults (p); p[p_patOn] = 1; p[p_glitchOn] = 1; p[p_glitchProb] = 1; const Out g1 = render (p, s, 48000, 3, 256); defaults (p); p[p_patOn] = 1; const Out g0 = render (p, s, 48000, 3, 256);
        CHECK (g1.l != g0.l && g1.finite && g1.peak <= 0.967f && g1.rms > 0.02f, "glitch changes the sound safely");
        { const Out a = render (p, s, 48000, 2, 512), b = render (p, s, 48000, 2, 64); double d = 0, m = 0; for (size_t i = 0; i < a.l.size(); ++i) { d += std::pow (a.l[i]-b.l[i], 2); m += a.l[i]*a.l[i]; } std::printf ("  glitch 512 vs 64 block difference: %.1f dB\n", 10*std::log10 (d/m + 1e-12)); CHECK (d/m < 0.01, "glitch is block-size independent"); }
        { const Out a = render (p, s, 48000, 2, 512), b = render (p, s, 48000, 2, 512); CHECK (a.l == b.l, "glitch is repeatable"); }
        defaults (p); p[p_patOn] = 1; p[p_bedOn] = 1; p[p_bedChop] = 0; const Out b0 = render (p, s, 48000, 3, 256); p[p_bedChop] = 1; const Out b1 = render (p, s, 48000, 3, 256);
        CHECK (b0.l != b1.l && b0.finite && b1.finite, "bed chop changes the sound"); p[p_carve] = 1; const Out b2 = render (p, s, 48000, 3, 256); CHECK (b2.l != b1.l && b2.finite && b2.peak <= 0.967f, "carve changes the sound");
        defaults (p); p[p_gate2] = 0.9f; CHECK (render (p, s, 48000, 3, 256).l != dry.l, "gate B changes the sound");
        // the low band must pass through glitching untouched: compare energy below 60 Hz
        auto sub60 = [] (const Out& o) { double lp = 0, e = 0; for (float v : o.l) { lp += 0.0078 * (v - lp); e += lp * lp; } return std::sqrt (e / o.l.size()); };
        defaults (p); p[p_sub] = 1; p[p_xover] = 300; const Out s0 = render (p, s, 48000, 3, 256); p[p_glitchOn] = 1; p[p_glitchProb] = 1; p[p_glitchPitch] = 12; const Out s1 = render (p, s, 48000, 3, 256);
        const double dbd = 20 * std::log10 ((sub60 (s1) + 1e-9) / (sub60 (s0) + 1e-9)); std::printf ("  sub-60 Hz energy change with glitch on: %.2f dB\n", dbd); CHECK (std::abs (dbd) < 1.5, "low end is not glitched");
        for (int k = 0; k < 40; ++k) { Rng q; q.seed (200u + (unsigned) k); randomiseParams (p, q); p[p_glitchOn] = p[p_bedOn] = 1; p[p_patOn] = (float) (k % 2); p[p_glitchProb] = 1; const Out a = render (p, s, k % 2 ? 44100 : 96000, 1.2, 128 + k); CHECK (a.finite && a.peak <= 0.967f, "glitch random stress"); }
    }

    std::printf ("separation and sub follow\n");
    {
        auto side = [] (const Out& o) { double e = 0; for (size_t i = 0; i < o.l.size(); ++i) { const double d = 0.5 * (o.l[i] - o.r[i]); e += d * d; } return std::sqrt (e / o.l.size()); };
        defaults (p); const Out base = render (p, s, 48000, 3, 256);
        p[p_bedLevel] = -12; p[p_bedWidth] = 0; p[p_topWidth] = 2; p[p_subFollowAmt] = 0.4f;
        CHECK (render (p, s, 48000, 3, 256).l == base.l, "bed level, widths and follow amount are inert while their switches are off");
        defaults (p); p[p_patOn] = 1; p[p_bedOn] = 1; p[p_bedChop] = 0.3f; p[p_width] = 1.4f;
        const Out w1 = render (p, s, 48000, 3, 256); p[p_bedWidth] = 0; const Out w0 = render (p, s, 48000, 3, 256);
        p[p_bedWidth] = 1; p[p_topWidth] = 0; const Out t0 = render (p, s, 48000, 3, 256); p[p_topWidth] = 2; const Out t2 = render (p, s, 48000, 3, 256);
        std::printf ("  side level: bed width 1 %.4f, 0 %.4f; top width 0 %.4f, 2 %.4f\n", side (w1), side (w0), side (t0), side (t2));
        CHECK (side (w0) < side (w1) * 0.95 && side (t0) < side (w1) * 0.99 && side (t2) > side (w1) * 1.02, "bed width and top width change the stereo image");
        CHECK (w0.finite && t2.finite && w0.peak <= 0.967f && t2.peak <= 0.967f, "widths stay safe");
        p[p_topWidth] = 1; const Out l0 = render (p, s, 48000, 3, 256); p[p_bedLevel] = -24; const Out lq = render (p, s, 48000, 3, 256);
        CHECK (l0.rms > lq.rms * 1.02f && lq.finite, "bed level turns the bed down");

        // sub only: mute the low and high bands, then watch the sub's level movement and pitch
        auto subOnly = [&] (int mode, float amt) { defaults (p); p[p_sub] = 1; p[p_lowLevel] = -48; p[p_highLevel] = -48; p[p_patOn] = 1; p[p_patDepth] = 1; p[p_patRate] = 11; p[p_thump] = 0;
            p[p_combLfoOn] = 1; p[p_combLfoDepth] = 12; p[p_combLfoRate] = 5; p[p_combLfoShape] = 4; p[p_keyTrack] = 0; p[p_subFollow] = (float) mode; p[p_subFollowAmt] = amt; return render (p, s, 48000, 6, 256); };
        auto cv = [] (const Out& o) { std::vector<double> v; for (size_t i = 24000; i + 480 <= o.l.size(); i += 480) { double e = 0; for (size_t j = 0; j < 480; ++j) e += (double) o.l[i + j] * o.l[i + j]; v.push_back (std::sqrt (e / 480)); }
                                      double m = 0, q = 0; for (double x : v) m += x; m /= (double) v.size(); for (double x : v) q += (x - m) * (x - m); return std::sqrt (q / (double) v.size()) / (m + 1.0e-12); };
        auto zc = [] (const Out& o) { std::vector<double> v; for (size_t i = 24000; i + 4800 <= o.l.size(); i += 4800) { int c = 0; for (size_t j = 1; j < 4800; ++j) if ((o.l[i + j - 1] < 0) != (o.l[i + j] < 0)) ++c; v.push_back (c); }
                                      double m = 0, q = 0; for (double x : v) m += x; m /= (double) v.size(); for (double x : v) q += (x - m) * (x - m); return std::sqrt (q / (double) v.size()); };
        const Out s0 = subOnly (0, 1), s1 = subOnly (1, 1), s2 = subOnly (2, 1), s3 = subOnly (3, 1), s3h = subOnly (3, 0);
        std::printf ("  sub level movement: off %.2f, rhythm %.2f, level %.2f;  pitch movement (zero-crossing spread): off %.2f, pitch %.2f, pitch at 0 %.2f\n", cv (s0), cv (s1), cv (s2), zc (s0), zc (s3), zc (s3h));
        CHECK (s0.finite && s1.finite && s2.finite && s3.finite && s1.peak <= 0.967f && s2.peak <= 0.967f && s3.peak <= 0.967f, "sub follow modes are safe");
        CHECK (cv (s1) > cv (s0) * 1.25, "rhythm follow gates the sub with the pattern");
        CHECK (s2.l != s0.l, "level follow changes the sub");
        CHECK (zc (s3) > zc (s0) * 3.0 + 0.5, "pitch follow moves the sub with the comb tuning");
        CHECK (s3h.l == s0.l, "follow amount 0 leaves the sub as it was");
        for (int k = 0; k < 30; ++k) { Rng q; q.seed (900u + (unsigned) k); randomiseParams (p, q); p[p_subFollow] = (float) (k % 4); p[p_bedOn] = 1; p[p_bedLevel] = -24.0f + 36.0f * q.uni(); p[p_bedWidth] = 2 * q.uni(); p[p_topWidth] = 2 * q.uni(); p[p_subFollowAmt] = q.uni(); p[p_sub] = q.uni();
            const Out a = render (p, s, k % 2 ? 44100 : 96000, 1.2, 96 + k); CHECK (a.finite && a.peak <= 0.967f, "separation and follow random stress"); }
    }

    std::printf ("cpu\n");
    defaults (p);
    { const auto t0 = std::chrono::steady_clock::now(); render (p, s, 48000, 20, 256); const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); std::printf ("  default, 1 note: %.1f%% of one core\n", el/20*100); }
    { p[p_density] = 200; p[p_size] = 500; static Engine e; e.prepare (48000); for (int i = 0; i < 8; ++i) e.noteOn (48+i, 1, p); std::vector<float> l (256), rr (256); Transport t;
      const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 48000*5/256; ++i) e.process (l.data(), rr.data(), 256, p, &s, t); const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); std::printf ("  worst case, 8 notes: %.1f%% of one core\n", el/5*100); }

    std::printf ("%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails);
    return fails != 0;
}
