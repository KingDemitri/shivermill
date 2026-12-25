#pragma once
// Framework-free DSP: granular voices -> band split -> mangle -> post. No allocation in process().
#include "Params.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace sm
{
constexpr double kPi = 3.14159265358979323846;
inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float noteToHz (float n)  { return 440.0f * std::pow (2.0f, (n - 69.0f) / 12.0f); }
inline float clampf (float x, float a, float b) { return x < a ? a : (x > b ? b : x); }

struct SampleData { std::vector<float> l, r; double rate = 44100.0; int length() const { return (int) l.size(); } };

struct Rng
{
    uint32_t s = 0x12345678u;
    void seed (uint32_t v) { s = v * 2654435761u + 0x9E3779B9u; if (s == 0) s = 1; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
    float bi()  { return uni() * 2.0f - 1.0f; }
};

//==============================================================================
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] = {}, z2[2] = {};
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    float tick (float x, int c)
    {
        const float y = b0 * x + z1[c];
        z1[c] = b1 * x - a1 * y + z2[c];
        z2[c] = b2 * x - a2 * y;
        return y;
    }
    void set (double B0, double B1, double B2, double A0, double A1, double A2)
    { b0 = float (B0/A0); b1 = float (B1/A0); b2 = float (B2/A0); a1 = float (A1/A0); a2 = float (A2/A0); }
    void lowpass (double f, double q, double sr)
    { double w = 2*kPi*std::min (f, sr*0.47)/sr, c = std::cos (w), al = std::sin (w)/(2*q); set ((1-c)/2, 1-c, (1-c)/2, 1+al, -2*c, 1-al); }
    void highpass (double f, double q, double sr)
    { double w = 2*kPi*std::min (f, sr*0.47)/sr, c = std::cos (w), al = std::sin (w)/(2*q); set ((1+c)/2, -(1+c), (1+c)/2, 1+al, -2*c, 1-al); }
    void peak (double f, double q, double db, double sr)
    { double A = std::pow (10.0, db/40), w = 2*kPi*std::min (f, sr*0.47)/sr, c = std::cos (w), al = std::sin (w)/(2*q);
      set (1+al*A, -2*c, 1-al*A, 1+al/A, -2*c, 1-al/A); }
    void highshelf (double f, double db, double sr)
    { double A = std::pow (10.0, db/40), w = 2*kPi*std::min (f, sr*0.47)/sr, c = std::cos (w), s = std::sin (w);
      double al = s/2*std::sqrt (2.0), k = 2*std::sqrt (A)*al;
      set (A*((A+1)+(A-1)*c+k), -2*A*((A-1)+(A+1)*c), A*((A+1)+(A-1)*c-k), (A+1)-(A-1)*c+k, 2*((A-1)-(A+1)*c), (A+1)-(A-1)*c-k); }
};

//==============================================================================
// 90-degree allpass network used for single-sideband frequency shifting.
struct FreqShifter
{
    struct AP { float x1=0,x2=0,y1=0,y2=0; float tick (float x, float a2) { float y = a2*(x + y2) - x2; x2=x1; x1=x; y2=y1; y1=y; return y; } };
    AP a[4], b[4]; float delayed = 0; double phase = 0;
    float tick (float x, double inc)
    {
        static const float ca[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
        static const float cb[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
        float i = x, q = x;
        for (int k = 0; k < 4; ++k) { i = a[k].tick (i, ca[k]*ca[k]); q = b[k].tick (q, cb[k]*cb[k]); }
        const float id = delayed; delayed = i;
        phase += inc; phase -= std::floor (phase);
        const double w = 2*kPi*phase;
        return float (id * std::cos (w) - q * std::sin (w));
    }
    void reset() { *this = FreqShifter(); }
};

//==============================================================================
struct Comb
{
    std::vector<float> buf; int w = 0; float lp = 0;
    void prepare (double sr) { buf.assign ((size_t) (sr / 10.0) + 8, 0.0f); w = 0; lp = 0; }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); lp = 0; }
    float tick (float x, float delay, float fb, float damp)
    {
        const int n = (int) buf.size();
        delay = clampf (delay, 2.0f, (float) n - 4.0f);
        float rp = (float) w - delay; if (rp < 0) rp += (float) n;
        const int i1 = (int) rp; const float t = rp - (float) i1;
        const float y0 = buf[(size_t)((i1 - 1 + n) % n)], y1 = buf[(size_t)(i1 % n)], y2 = buf[(size_t)((i1 + 1) % n)], y3 = buf[(size_t)((i1 + 2) % n)];
        const float c1 = 0.5f*(y2-y0), c2 = y0 - 2.5f*y1 + 2.0f*y2 - 0.5f*y3, c3 = 0.5f*(y3-y0) + 1.5f*(y1-y2);
        const float d = ((c3*t + c2)*t + c1)*t + y1;
        lp += (1.0f - damp * 0.92f) * (d - lp);
        float v = x + fb * lp;
        v = 2.0f * std::tanh (v * 0.5f);          // keeps high feedback bounded
        buf[(size_t) w] = v; w = (w + 1) % n;
        return d;
    }
};

//==============================================================================
// Antiderivative anti-aliasing: much less fizz from drive/fold, with no latency to report.
struct AdaaTanh
{
    double x1 = 0, f1 = 0;
    static double F (double x) { const double ax = std::abs (x); return ax + std::log1p (std::exp (-2*ax)) - 0.69314718055994531; }
    float tick (float xf) { const double x = xf, f = F (x), dx = x - x1; const double y = std::abs (dx) > 1e-5 ? (f - f1)/dx : std::tanh (0.5*(x + x1)); x1 = x; f1 = f; return (float) y; }
};
struct AdaaFold
{
    double x1 = 0, f1 = -1;
    float tick (float xf) { const double x = xf, f = -std::cos (x), dx = x - x1; const double y = std::abs (dx) > 1e-5 ? (f - f1)/dx : std::sin (0.5*(x + x1)); x1 = x; f1 = f; return (float) y; }
};

//==============================================================================
struct Reverb
{
    struct Line { std::vector<float> b; int i = 0; float lp = 0; };
    Line comb[2][4], ap[2][2];
    void prepare (double sr)
    {
        const int cl[4] = { 1557, 1801, 2053, 2311 }, al[2] = { 556, 225 };
        for (int c = 0; c < 2; ++c) {
            for (int k = 0; k < 4; ++k) { comb[c][k].b.assign ((size_t) ((cl[k] + c*37) * sr / 44100.0), 0.0f); comb[c][k].i = 0; comb[c][k].lp = 0; }
            for (int k = 0; k < 2; ++k) { ap[c][k].b.assign ((size_t) ((al[k] + c*23) * sr / 44100.0), 0.0f); ap[c][k].i = 0; }
        }
    }
    void reset() { for (int c = 0; c < 2; ++c) { for (auto& l : comb[c]) { std::fill (l.b.begin(), l.b.end(), 0.0f); l.lp = 0; } for (auto& l : ap[c]) std::fill (l.b.begin(), l.b.end(), 0.0f); } }
    float tick (float x, int c, float fb)
    {
        float s = 0;
        for (auto& l : comb[c]) { const float d = l.b[(size_t) l.i]; l.lp += 0.6f*(d - l.lp); l.b[(size_t) l.i] = x + l.lp*fb + 1e-20f; if (++l.i >= (int) l.b.size()) l.i = 0; s += d; }
        s *= 0.25f;
        for (auto& l : ap[c]) { const float d = l.b[(size_t) l.i]; const float y = d - 0.5f*s; l.b[(size_t) l.i] = s + 0.5f*d; if (++l.i >= (int) l.b.size()) l.i = 0; s = y; }
        return s;
    }
};

//==============================================================================
struct Transport { double bpm = 120.0; double ppq = 0.0; bool playing = false; bool hasPpq = false; };

class Engine
{
public:
    static constexpr int kVoices = 8, kGrains = 320, kChunk = 32;

    // Read by the editor to draw playheads.
    std::atomic<float> uiScanPos { 0.0f }, uiCombNote { 55.0f }, uiPeak { 0.0f };
    std::array<std::atomic<float>, 64> uiGrainPos {};
    std::atomic<int> uiStep { -1 };

    // 0 = gap, 1 = hit, 2 = accent; bit 4 set when the low lane fires.
    static int patternStep (int pattern, int step, int seed)
    {
        if (pattern < 7)
        {
            const char h = kPatternHi[pattern][step];
            return (h == 'X' ? 2 : h == 'x' ? 1 : 0) | (kPatternLo[pattern][step] == 'k' ? 4 : 0);
        }
        Rng r; r.seed ((uint32_t) seed * 131u + (uint32_t) step * 977u + 5u);
        const float u = r.uni(), k = r.uni();
        const int hi = step == 0 ? 2 : u < 0.4f ? 0 : u < 0.8f ? 1 : 2;
        return hi | ((step == 0 || k < 0.22f) ? 4 : 0);
    }

    void prepare (double sampleRate)
    {
        sr = sampleRate > 0 ? sampleRate : 44100.0;
        for (auto& c : combs) for (auto& k : c) k.prepare (sr);
        reverb.prepare (sr);
        for (auto& c : rings) for (auto& k : c) k.prepare (sr);
        gSize = std::max (4096, (int) (sr * 12.0));
        for (auto& b : gbuf) b.assign ((size_t) gSize, 0.0f);
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v = Voice();
        for (auto& g : grains) g.active = false;
        for (auto& c : combs) for (auto& k : c) k.reset();
        reverb.reset();
        for (auto& c : rings) for (auto& k : c) k.reset();
        washHp.reset(); noise.seed (12345u); lastStep = INT64_MIN; stepValue = 1; patGain = 1; bendEnv = 0; thumpT = 10.0; thumpPhase = 0; hiEnv = 0; ringDelaySm = false; uiStep.store (-1);
        bedLvSm = 1; bedWSm = 1; topWSm = 1; sfFast = 0; sfSlow = 0; subNoteSm = 36; subFollowPrev = 0;
        gW = 0; gFilled = 0; gActive = false; gLastStep = INT64_MIN; gGain = 0; gateSm2 = 1; carveEnv = 0; bedSplitSm = 1800; bedLp.reset(); bedLp2.reset();
        for (auto& b : gbuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& s : shifter) s.reset();
        xlp1.reset(); xlp2.reset(); xhp1.reset(); xhp2.reset();
        for (Biquad* q : { &bite, &bodyEq, &airEq, &hp, &lpf, &tameHp }) q->reset();
        for (int c = 0; c < 2; ++c) { sat[c] = AdaaTanh(); folder[c] = AdaaFold(); satLow[c] = AdaaTanh(); satPost[c] = AdaaTanh(); held[c] = 0; dcX[c] = dcY[c] = 0; }
        holdPhase = 1.0f; compEnv = 0; tameEnv = 0; limGain = 1; gateSm = 1; subPhase = 0; subEnv = 0;
        freeBeats = 0; combDelaySm[0] = combDelaySm[1] = 0; smoothInit = false; sustain = false; bend = 0; droneOn = false;
        for (auto& p : uiGrainPos) p.store (-1.0f);
    }

    void noteOn (int note, float velocity, const float* p)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (v == nullptr) { v = &voices[0]; for (auto& x : voices) if (x.age < v->age) v = &x; }
        const int idx = (int) (v - voices.data());
        const bool fresh = ! anyVoice();
        for (auto& g : grains) if (g.active && g.voice == idx) g.active = false;
        *v = Voice();
        v->active = true; v->held = true; v->note = note; v->vel = 0.35f + 0.65f * velocity; v->age = ++ageCounter;
        // Same seed + same notes = same grain cloud, so bounces are repeatable.
        v->rng.seed ((uint32_t) p[p_seed] * 1009u + (uint32_t) note * 31u + (uint32_t) idx);
        lastNote = note;
        if (fresh) { subPhase = 0; freeBeats = 0; lastStep = INT64_MIN; }
    }

    void noteOff (int note)
    {
        for (auto& v : voices) if (v.active && v.held && v.note == note && ! v.isDrone) { if (sustain) v.pedalled = true; else v.held = false; v.keyUp = true; }
    }

    void setSustain (bool down) { sustain = down; if (! down) for (auto& v : voices) if (v.pedalled) { v.held = false; v.pedalled = false; } }
    void setBend (float semis) { bend = semis; }
    void allNotesOff (bool hard) { sustain = false; for (auto& v : voices) { if (v.isDrone) continue; v.held = false; v.pedalled = false; } if (hard) { const bool d = droneOn; reset(); droneOn = false; (void) d; } }

    // Adds nothing to the input: writes the instrument output into outL/outR.
    void process (float* outL, float* outR, int numSamples, const float* p, const SampleData* smp, Transport& t)
    {
        const double bpm = t.bpm > 20.0 ? t.bpm : 120.0;
        const double beatsPerSample = bpm / 60.0 / sr;
        updateDrone (p);
        int done = 0;
        while (done < numSamples)
        {
            const int n = std::min (kChunk, numSamples - done);
            const double beats = (t.playing && t.hasPpq) ? t.ppq + done * beatsPerSample : freeBeats;
            chunk (outL + done, outR + done, n, p, smp, beats, beatsPerSample);
            freeBeats = beats + n * beatsPerSample;
            done += n;
        }
    }

    static float lfoValue (int shape, double cycles, uint32_t salt)
    {
        const double ph = cycles - std::floor (cycles);
        const auto cyc = (int64_t) std::floor (cycles);
        auto hash = [salt] (int64_t k) { Rng r; r.seed ((uint32_t) k * 7919u + salt); return r.bi(); };
        switch (shape)
        {
            case 0: return (float) std::sin (2*kPi*ph);
            case 1: return (float) (ph < 0.25 ? 4*ph : ph < 0.75 ? 2 - 4*ph : 4*ph - 4);
            case 2: return (float) (2*ph - 1);
            case 3: return (float) (1 - 2*ph);
            case 4: return ph < 0.5 ? 1.0f : -1.0f;
            case 5: return hash (cyc);
            default: { const float a = hash (cyc), b = hash (cyc + 1); const float s = (float) (ph*ph*(3 - 2*ph)); return a + (b - a)*s; }
        }
    }

private:
    struct Voice
    {
        bool active = false, held = false, pedalled = false, isDrone = false, keyUp = false;
        int note = 60; float vel = 1, env = 0; double nextGrain = 0, scanPos = 0; uint64_t age = 0; Rng rng;
    };
    struct Grain { bool active = false; int voice = 0; double pos = 0, inc = 1; int t = 0, len = 1, fadeIn = 1, delay = 0; float gl = 1, gr = 1, hann = 1; };

    bool anyVoice() const { for (auto& v : voices) if (v.active) return true; return false; }

    void updateDrone (const float* p)
    {
        const bool want = p[p_drone] > 0.5f;
        if (want && ! droneOn) { noteOn (60, 0.8f, p); for (auto& v : voices) if (v.age == ageCounter) v.isDrone = true; }
        if (! want && droneOn) for (auto& v : voices) if (v.isDrone) { v.held = false; v.isDrone = false; }
        droneOn = want;
    }

    void spawn (Voice& v, int vi, int offset, const float* p, const SampleData& s, double regionStart, double regionLen, double centre)
    {
        Grain* g = nullptr;
        for (auto& x : grains) if (! x.active) { g = &x; break; }
        if (g == nullptr) return;
        Rng& r = v.rng;
        float semis = (float) (v.note - 60) + bend + p[p_pitch] + r.bi() * p[p_spray];
        if (r.uni() < p[p_shards]) { const float u = r.uni(); semis += u < 0.4f ? 12.0f : u < 0.65f ? 24.0f : u < 0.85f ? -12.0f : 19.0f; }
        const bool rev = r.uni() < p[p_reverse];
        const double ratio = std::pow (2.0, semis / 12.0) * s.rate / sr;
        const int len = std::max (16, (int) (p[p_size] * 0.001 * sr * (1.0 + 0.35 * r.bi() * p[p_timing])));
        double ph = centre + r.bi() * p[p_jitter] * 0.5;
        ph -= std::floor (ph);
        g->active = true; g->voice = vi; g->t = 0; g->len = len; g->delay = offset;
        g->inc = rev ? -ratio : ratio;
        g->pos = regionStart + ph * regionLen;
        g->hann = p[p_shape];
        g->fadeIn = std::max (4, (int) (0.001 * sr));
        const float pan = r.bi() * p[p_spread];
        const float overlap = std::max (1.0f, p[p_density] * p[p_size] * 0.001f);
        const float norm = 0.85f / std::sqrt (overlap);
        g->gl = norm * std::sqrt (0.5f * (1.0f - pan)) * 1.414f;
        g->gr = norm * std::sqrt (0.5f * (1.0f + pan)) * 1.414f;
    }

    static float read (const std::vector<float>& d, double pos, int lo, int hi)
    {
        const int i = (int) pos; const float t = (float) (pos - i); const int n = hi - lo;
        auto at = [&] (int k) { int m = (k - lo) % n; if (m < 0) m += n; return d[(size_t) (lo + m)]; };
        const float y0 = at (i-1), y1 = at (i), y2 = at (i+1), y3 = at (i+2);
        const float c1 = 0.5f*(y2-y0), c2 = y0 - 2.5f*y1 + 2.0f*y2 - 0.5f*y3, c3 = 0.5f*(y3-y0) + 1.5f*(y1-y2);
        return ((c3*t + c2)*t + c1)*t + y1;
    }

    void chunk (float* L, float* R, int n, const float* p, const SampleData* s, double beats, double beatsPerSample)
    {
        float gl[kChunk] = {}, gr[kChunk] = {}, envSum[kChunk] = {};
        const bool haveSample = s != nullptr && s->length() > 64;

        // ---- selection and scan LFO ----
        int lo = 0, hi = 0;
        if (haveSample)
        {
            const int len = s->length();
            const float a = std::min (p[p_selStart], p[p_selEnd]), b = std::max (p[p_selStart], p[p_selEnd]);
            lo = std::min ((int) (a * len), len - 64); lo = std::max (lo, 0);
            hi = std::min (len, std::max (lo + 64, (int) (b * len)));
        }
        float scanMod = 0;
        if (p[p_scanLfoOn] > 0.5f)
            scanMod = lfoValue ((int) p[p_scanLfoShape], beats / kDivBeats[(int) p[p_scanLfoRate]], 977u) * p[p_scanLfoDepth] * 0.5f;

        // ---- voices and grain scheduling ----
        const float atk = 1.0f / (float) std::max (1.0, p[p_attack] * 0.001 * sr);
        const float rel = (float) std::exp (-6.9 / std::max (1.0, p[p_release] * 0.001 * sr));
        float venv[kVoices][kChunk];
        bool shown = false;
        for (int vi = 0; vi < kVoices; ++vi)
        {
            Voice& v = voices[(size_t) vi];
            if (! v.active) { std::fill (venv[vi], venv[vi] + n, 0.0f); continue; }
            for (int i = 0; i < n; ++i)
            {
                if (v.held) v.env = std::min (1.0f, v.env + atk); else v.env *= rel;
                venv[vi][i] = v.env * v.vel; envSum[i] += venv[vi][i];
            }
            if (haveSample)
            {
                const double regionLen = hi - lo;
                double centre = p[p_position] + v.scanPos + scanMod; centre -= std::floor (centre);
                if (! shown || v.note == lastNote) { uiScanPos.store ((float) ((lo + centre * regionLen) / s->length())); shown = true; }
                while (v.nextGrain < n)
                {
                    spawn (v, vi, (int) v.nextGrain, p, *s, lo, regionLen, centre);
                    const double period = sr / std::max (1.0f, p[p_density]);
                    v.nextGrain += std::max (8.0, period * (1.0 + v.rng.bi() * 0.9 * p[p_timing]));
                }
                v.nextGrain -= n;
                v.scanPos += p[p_scan] * s->rate / sr * n / regionLen; v.scanPos -= std::floor (v.scanPos);
            }
            if (! v.held && v.env < 1.0e-4f) v.active = false;
        }
        if (! shown) uiScanPos.store (-1.0f);

        // ---- grains ----
        int ui = 0;
        for (auto& g : grains)
        {
            if (! g.active) continue;
            if (! haveSample || ! voices[(size_t) g.voice].active) { g.active = false; continue; }
            const std::vector<float>& sl = s->l; const std::vector<float>& sr_ = s->r.empty() ? s->l : s->r;
            for (int i = g.delay; i < n; ++i)
            {
                if (g.t >= g.len) { g.active = false; break; }
                const float x = (float) g.t / (float) g.len;
                const float hann = 0.5f - 0.5f * (float) std::cos (2*kPi*x);
                // Hard grains: 1 ms fade-in, short fade-out, so edges snap without raw clicks.
                const float hard = std::min (1.0f, std::min ((float) g.t / (float) g.fadeIn, (float) (g.len - g.t) / (float) g.fadeIn));
                const float w = (hard + (hann - hard) * g.hann) * venv[g.voice][i];
                gl[i] += read (sl, g.pos, lo, hi) * w * g.gl;
                gr[i] += read (sr_, g.pos, lo, hi) * w * g.gr;
                g.pos += g.inc; ++g.t;
                const double span = hi - lo;
                if (g.pos >= hi || g.pos < lo) { g.pos = lo + std::fmod (g.pos - lo, span); if (g.pos < lo) g.pos += span; }
            }
            g.delay = 0;
            if (g.active && ui < (int) uiGrainPos.size()) uiGrainPos[(size_t) ui++].store ((float) (g.pos / s->length()));
        }
        for (; ui < (int) uiGrainPos.size(); ++ui) uiGrainPos[(size_t) ui].store (-1.0f);

        // ---- block-rate mangle settings ----
        // ---- pattern bookkeeping (block-rate parts) ----
        const bool patOn = p[p_patOn] > 0.5f;
        const double stepBeats = kDivBeats[(int) p[p_patRate]];
        bendEnv *= (float) std::exp (-n / (0.07 * sr));
        if (! patOn) { bendEnv = 0; stepValue = 1; lastStep = INT64_MIN; thumpT = 10.0; uiStep.store (-1); }
        else
        {
            const auto st = (int64_t) std::floor (beats / stepBeats + 1.0e-7);
            if (st != lastStep)
            {
                lastStep = st;
                const int idx = (int) (((st % 16) + 16) % 16);
                const int v = patternStep ((int) p[p_patSel], idx, (int) p[p_seed]);
                stepValue = v & 3; uiStep.store (idx);
                if (stepValue > 0) bendEnv = stepValue == 2 ? 1.0f : 0.6f;
                if ((v & 4) != 0 && envSum[0] + envSum[n - 1] > 0.01f) { thumpT = 0; thumpPhase = 0; thumpLevel = std::min (1.0f, std::max (envSum[0], envSum[n - 1])); }
            }
        }
        const float patTarget = (! patOn || stepValue > 0) ? 1.0f : 1.0f - p[p_patDepth];
        const float washTarget = ! patOn ? 0.6f : stepValue == 2 ? 1.0f : stepValue == 1 ? 0.3f : 0.0f;
        washHp.highpass (1800.0, 0.707, sr);
        const float ringT[2] = { (float) sr / noteToHz (p[p_ringNote]), (float) sr / noteToHz (clampf (p[p_ringNote] + p[p_ringInt], 24.0f, 120.0f)) };
        if (! ringDelaySm) { ringD[0] = ringT[0]; ringD[1] = ringT[1]; washSm = washTarget; ringDelaySm = true; }
        const float ringFb[2] = { std::min (0.9995f, (float) std::pow (10.0, -3.0 * ringT[0] / (sr * p[p_ringTime]))),
                                  std::min (0.9995f, (float) std::pow (10.0, -3.0 * ringT[1] / (sr * p[p_ringTime]))) };
        const bool ringLive = p[p_ringAmt] > 0.001f;
        const float thumpHz = noteToHz (p[p_thumpNote]);
        const float patSlew = std::min (1.0f, 1.0f / (float) (0.0015 * sr));
        const float washK = 1.0f - (float) std::exp (-1.0 / (0.004 * sr));
        const float hiAtk = 1.0f - (float) std::exp (-1.0 / (0.002 * sr)), hiRel = 1.0f - (float) std::exp (-1.0 / (0.06 * sr));

        // ---- bed split (third band), carve, second gate, glitch: all inert unless switched on ----
        const bool bedOn = p[p_bedOn] > 0.5f;
        bedSplitSm += 0.25f * (p[p_bedSplit] - bedSplitSm);
        if (bedOn) { bedLp.lowpass (bedSplitSm, 0.70710678, sr); copyCoeffs (bedLp2, bedLp); } else { bedLp.reset(); bedLp2.reset(); }
        const float bedChop = p[p_bedChop], carveAmt = p[p_carve];
        bedLvSm += 0.25f * (dbToGain (p[p_bedLevel]) - bedLvSm);
        bedWSm += 0.25f * (p[p_bedWidth] - bedWSm);
        topWSm += 0.25f * (p[p_topWidth] - topWSm);
        const float carveAtk = 1.0f - (float) std::exp (-1.0 / (0.002 * sr)), carveRel = 1.0f - (float) std::exp (-1.0 / (0.12 * sr));
        const double gate2Beats = kDivBeats[(int) p[p_gate2Rate]];
        const float gate2Depth = p[p_gate2];
        const bool glitchOn = p[p_glitchOn] > 0.5f;
        const double gStepBeats = kDivBeats[(int) p[p_glitchStep]];
        const int gLen = std::max (64, std::min (gSize / 3, (int) (kDivBeats[(int) p[p_glitchSize]] / beatsPerSample)));
        const float gSlew = std::min (1.0f, 1.0f / (float) (0.001 * sr));
        const float gFade = (float) std::max (8.0, 0.0007 * sr);
        if (! glitchOn) { gFilled = 0; gActive = false; gLastStep = INT64_MIN; gGain = 0; }

        float combNote = p[p_combTune];
        if (p[p_keyTrack] > 0.5f) combNote += (float) (lastNote - 60) + bend;
        if (p[p_combLfoOn] > 0.5f)
            combNote += lfoValue ((int) p[p_combLfoShape], beats / kDivBeats[(int) p[p_combLfoRate]], 131u) * p[p_combLfoDepth];
        combNote += p[p_hitBend] * bendEnv;
        combNote = clampf (combNote, 16.0f, 120.0f);
        uiCombNote.store (combNote);
        const float delayT[2] = { (float) sr / noteToHz (combNote), (float) sr / noteToHz (combNote + p[p_combInt]) };

        Target tg;
        tg.v[0] = p[p_combFb]; tg.v[1] = p[p_combDamp]; tg.v[2] = p[p_combMix]; tg.v[3] = p[p_shiftMix];
        tg.v[4] = dbToGain (p[p_drive]); tg.v[5] = p[p_fold]; tg.v[6] = p[p_crush]; tg.v[7] = dbToGain (p[p_lowDrive]);
        tg.v[8] = p[p_lowLevel] <= -47.9f ? 0.0f : dbToGain (p[p_lowLevel]);
        tg.v[9] = p[p_highLevel] <= -47.9f ? 0.0f : dbToGain (p[p_highLevel]);
        tg.v[10] = p[p_sub]; tg.v[11] = p[p_width]; tg.v[12] = p[p_space]; tg.v[13] = p[p_smash];
        tg.v[14] = dbToGain (p[p_output]); tg.v[15] = std::max (0.0f, p[p_harsh]); tg.v[16] = p[p_tame]; tg.v[17] = p[p_gate];
        if (! smoothInit) { sm_ = tg; combDelaySm[0] = delayT[0]; combDelaySm[1] = delayT[1]; xoverSm = p[p_xover]; smoothInit = true; }
        const float k = 1.0f - (float) std::exp (-1.0 / (0.012 * sr));
        const float kd = 1.0f - (float) std::exp (-1.0 / (0.004 * sr));

        xoverSm += 0.25f * (p[p_xover] - xoverSm);
        xlp1.lowpass (xoverSm, 0.70710678, sr); xhp1.highpass (xoverSm, 0.70710678, sr);
        copyCoeffs (xlp2, xlp1); copyCoeffs (xhp2, xhp1);
        bite.peak (p[p_biteFreq], 1.1, p[p_harsh] * 14.0, sr);
        bodyEq.peak (320.0, 0.8, p[p_body], sr);
        airEq.highshelf (9000.0, p[p_air] + std::min (0.0f, p[p_harsh]) * 5.0, sr);
        hp.highpass (p[p_lowCut], 0.707, sr);
        lpf.lowpass (p[p_highCut], 0.707, sr);
        tameHp.highpass (p[p_biteFreq] * 0.75, 0.707, sr);

        const double shiftInc = p[p_shift] / sr;
        const float holdInc = (float) std::min (1.0, (48000.0 / sr) / (1.0 + std::pow (p[p_downs], 2.0f) * 40.0));
        const bool downsOn = p[p_downs] > 0.001f;
        const double gateBeats = kDivBeats[(int) p[p_gateRate]];
        // Sub Follow: 0 off, 1 rhythm (gated with the top), 2 level (rides the grain loudness), 3 pitch (follows the comb note)
        const int subMode = (int) p[p_subFollow];
        const float subAmt = p[p_subFollowAmt];
        const float subNoteHeld = (float) lastNote - 24.0f + bend;
        float subNoteNow = subNoteHeld;
        if (subMode == 3)
        {
            // the sub follows the comb's pitch MOVEMENT (LFO sweeps and hit bends), not its fixed tuning
            float combBase = p[p_combTune];
            if (p[p_keyTrack] > 0.5f) combBase += (float) (lastNote - 60) + bend;
            const float target = clampf (subNoteHeld + subAmt * (combNote - combBase), 12.0f, 72.0f);
            if (subFollowPrev != 3) subNoteSm = target;
            subNoteSm += (1.0f - (float) std::exp (-(double) n / (0.06 * sr))) * (target - subNoteSm);
            subNoteNow = subNoteSm;
        }
        subFollowPrev = subMode;
        const float sfAtk = 1.0f - (float) std::exp (-1.0 / (0.005 * sr)), sfRel = 1.0f - (float) std::exp (-1.0 / (0.06 * sr));
        const float sfSlowRel = 1.0f - (float) std::exp (-1.0 / (1.5 * sr));
        const float subInc = noteToHz (subNoteNow) / (float) sr;
        const float compAtk = 1.0f - (float) std::exp (-1.0 / (0.003 * sr)), compRel = 1.0f - (float) std::exp (-1.0 / (0.09 * sr));
        const float limRel = 1.0f - (float) std::exp (-1.0 / (0.08 * sr));
        const float dcR = 1.0f - (float) (2*kPi*8.0/sr);
        float peak = 0;

        for (int i = 0; i < n; ++i)
        {
            for (int j = 0; j < Target::N; ++j) sm_.v[j] += k * (tg.v[j] - sm_.v[j]);
            const float* q = sm_.v;
            for (int c = 0; c < 2; ++c) combDelaySm[c] += kd * (delayT[c] - combDelaySm[c]);

            float in[2] = { gl[i], gr[i] }, low[2], high[2];
            for (int c = 0; c < 2; ++c) { low[c] = xlp2.tick (xlp1.tick (in[c], c), c); high[c] = xhp2.tick (xhp1.tick (in[c], c), c); }

            // ---- low band: saturated, optionally mono, never combed or crushed ----
            if (p[p_monoLow] > 0.5f) low[0] = low[1] = 0.5f * (low[0] + low[1]);
            for (int c = 0; c < 2; ++c) low[c] = satLow[c].tick (low[c] * q[7]) / std::sqrt (q[7]);
            const float envTarget = std::min (1.0f, envSum[i]);
            subEnv += 0.002f * (envTarget - subEnv);
            subPhase += subInc; subPhase -= std::floor (subPhase);
            float subGain = 1.0f;
            if (subMode == 1) subGain = 1.0f - subAmt * (1.0f - clampf (patGain * gateSm * gateSm2, 0.0f, 1.0f));
            else if (subMode == 2)
            {
                const float lv = std::max (std::abs (in[0]), std::abs (in[1]));
                sfFast += (lv > sfFast ? sfAtk : sfRel) * (lv - sfFast);
                sfSlow += (sfFast > sfSlow ? sfAtk : sfSlowRel) * (sfFast - sfSlow);
                subGain = 1.0f - subAmt * (1.0f - clampf (sfFast / (sfSlow + 1.0e-6f), 0.0f, 1.0f));
            }
            const float subS = (float) std::sin (2*kPi*subPhase) * subEnv * q[10] * 0.5f * subGain;

            // ---- thump: pitched-drop sine fired by the pattern's low lane ----
            float thumpS = 0;
            if (thumpT < 1.2)
            {
                const double f = thumpHz * (1.0 + 3.5 * std::exp (-thumpT / 0.018));
                thumpPhase += f / sr; thumpPhase -= std::floor (thumpPhase);
                const double a = std::min (1.0, thumpT / 0.0015) * std::exp (-thumpT / 0.17);
                thumpS = (float) (std::sin (2*kPi*thumpPhase) * a) * p[p_thump] * thumpLevel * 0.8f;
                thumpT += 1.0 / sr;
            }

            // ---- pattern chop happens BEFORE the resonators, so they keep ringing through the gaps ----
            patGain += patSlew * (patTarget - patGain);
            washSm += washK * (washTarget - washSm);
            const float hiLevel = std::max (std::abs (high[0]), std::abs (high[1]));
            hiEnv += (hiLevel > hiEnv ? hiAtk : hiRel) * (hiLevel - hiEnv);
            if (bedOn)
            {
                const float bedG = 1.0f - (1.0f - patGain) * bedChop;
                for (int c = 0; c < 2; ++c) { const float bedPart = bedLp.tick (high[c], c); high[c] = bedPart * bedG + (high[c] - bedPart) * patGain; }
            }
            else for (int c = 0; c < 2; ++c) high[c] *= patGain;
            float ringOut[2] = { 0, 0 };
            if (ringLive)
            {
                for (int c = 0; c < 2; ++c) ringD[c] += kd * (ringT[c] - ringD[c]);
                for (int c = 0; c < 2; ++c)
                {
                    float sum = 0;
                    for (int k2 = 0; k2 < 2; ++k2)
                    {
                        const float in2 = high[c] * std::sqrt (1.0f - ringFb[k2] * ringFb[k2]) * 1.6f;
                        sum += rings[c][k2].tick (in2, ringD[k2] * (c ? (k2 ? 0.9965f : 1.0035f) : 1.0f), ringFb[k2], 0.04f);
                    }
                    ringOut[c] = sum;
                }
            }

            // ---- gate ("shiver"): tempo-locked chop with 1 ms edges ----
            const double gc = (beats + i * beatsPerSample) / gateBeats;
            const float gateTarget = (gc - std::floor (gc)) < 0.55 ? 1.0f : 1.0f - q[17];
            gateSm += std::min (1.0f, 1.0f / (float) (0.001 * sr)) * (gateTarget - gateSm);
            const double gc2 = (beats + i * beatsPerSample) / gate2Beats;
            const float gateTarget2 = (gc2 - std::floor (gc2)) < 0.5 ? 1.0f : 1.0f - gate2Depth;
            gateSm2 += std::min (1.0f, 1.0f / (float) (0.001 * sr)) * (gateTarget2 - gateSm2);
            const float gateAll = gateSm * gateSm2;

            // ---- high band: comb -> shift -> drive -> fold -> crush ----
            float topP[2] = { 0, 0 }, bedP[2] = { 0, 0 };
            holdPhase += holdInc;
            const bool latch = holdPhase >= 1.0f; if (latch) holdPhase -= 1.0f;
            for (int c = 0; c < 2; ++c)
            {
                float x = high[c] * 1.4f;
                const float a = combs[c][0].tick (x, combDelaySm[0] * (c ? 1.004f : 1.0f), q[0], q[1]);
                const float b = combs[c][1].tick (x, combDelaySm[1] * (c ? 0.995f : 1.0f), -q[0] * 0.96f, q[1]);
                const float comp = 1.0f - 0.55f * std::abs (q[0]);
                x += q[2] * ((a + b) * 0.9f * comp - x);
                const float shifted = shifter[c].tick (x, shiftInc * (c ? 1.013 : 1.0));
                x += q[3] * (shifted - x);
                x = sat[c].tick (x * q[4]) * (1.0f / std::pow (q[4], 0.22f)) * 0.8f;
                const float f = folder[c].tick (x * (1.0f + q[5] * 9.0f));
                x += q[5] * (f * 0.8f - x);
                if (latch || ! downsOn) held[c] = x;
                x = held[c];
                if (q[6] > 0.001f) { const float steps = std::pow (2.0f, 11.0f - q[6] * 9.5f); const float cr = std::round (x * steps) / steps; x += std::min (1.0f, q[6] * 8.0f) * (cr - x); }
                if (bedOn) { const float bedPart = bedLp2.tick (x, c); bedP[c] = bedPart; topP[c] = x - bedPart; }
                else high[c] = x * gateAll;
            }
            if (bedOn)
            {
                // The bed (below the split) follows the gates only as much as Bed Chop says, and ducks under hits in the top.
                const float bedG2 = 1.0f - (1.0f - gateAll) * bedChop;
                const float duck = 1.0f - 0.8f * carveAmt * std::min (1.0f, carveEnv * 3.0f);
                if (std::abs (bedWSm - 1.0f) > 1.0e-6f) { const float mm = 0.5f * (bedP[0] + bedP[1]), sd = 0.5f * (bedP[0] - bedP[1]) * bedWSm; bedP[0] = mm + sd; bedP[1] = mm - sd; }
                if (std::abs (topWSm - 1.0f) > 1.0e-6f) { const float mm = 0.5f * (topP[0] + topP[1]), sd = 0.5f * (topP[0] - topP[1]) * topWSm; topP[0] = mm + sd; topP[1] = mm - sd; }
                for (int c = 0; c < 2; ++c) high[c] = bedP[c] * bedG2 * duck * bedLvSm + topP[c] * gateAll;
                const float td = std::max (std::abs (topP[0]), std::abs (topP[1]));
                carveEnv += (td > carveEnv ? carveAtk : carveRel) * (td - carveEnv);
            }

            // ---- recombine, then post controls ----
            float o[2];
            float washS[2] = { 0, 0 };
            if (p[p_wash] > 0.001f)
                for (int c = 0; c < 2; ++c) washS[c] = washHp.tick (noise.bi(), c) * std::min (0.7f, hiEnv * 2.5f) * washSm * p[p_wash] * 0.75f;
            for (int c = 0; c < 2; ++c) o[c] = (high[c] + ringOut[c] * p[p_ringAmt] * 1.5f + washS[c]) * q[9] * 0.8f;
            const float mid = 0.5f * (o[0] + o[1]), side = 0.5f * (o[0] - o[1]) * q[11];
            o[0] = mid + side; o[1] = mid - side;

            // ---- glitch: tempo-synced stutter / buffer repeat of the mangled bands. The low band never passes through here. ----
            if (glitchOn)
            {
                for (int c = 0; c < 2; ++c) gbuf[c][(size_t) (gW % gSize)] = o[c];
                const double gb = (beats + i * beatsPerSample) / gStepBeats;
                const auto gs = (int64_t) std::floor (gb + 1.0e-9);
                if (gs != gLastStep)
                {
                    gLastStep = gs; gActive = false;
                    Rng grng; grng.seed ((uint32_t) (gs * 2654435761LL) ^ ((uint32_t) p[p_seed] * 7919u + 13u));
                    const float u1 = grng.uni(), u2 = grng.uni(), u3 = grng.bi();
                    if (u1 < p[p_glitchProb] && gFilled >= gLen + 2)
                    {
                        gActive = true; gLenA = gLen; gStart = gW - gLen; gPos = 0; gRev = u2 < p[p_glitchRev];
                        gInc = std::pow (2.0, std::round (u3 * p[p_glitchPitch]) / 12.0);
                    }
                }
                if (gActive && gW - gStart > gSize - 8) gActive = false;
                gGain += gSlew * ((gActive ? 1.0f : 0.0f) - gGain);
                if (gGain > 1.0e-4f)
                {
                    const double rp = gRev ? (double) (gLenA - 1) - gPos : gPos;
                    const double ap = (double) gStart + rp;
                    const auto i0 = (int64_t) std::floor (ap); const float fr = (float) (ap - (double) i0);
                    const float edge = std::min (1.0f, std::min ((float) gPos, (float) ((double) gLenA - gPos)) / gFade);
                    for (int c = 0; c < 2; ++c)
                    {
                        const float a0 = gbuf[c][(size_t) (((i0 % gSize) + gSize) % gSize)], a1 = gbuf[c][(size_t) ((((i0 + 1) % gSize) + gSize) % gSize)];
                        const float rep = (a0 + fr * (a1 - a0)) * edge;
                        o[c] += gGain * p[p_glitchMix] * (rep - o[c]);
                    }
                    gPos += gInc; while (gPos >= (double) gLenA) gPos -= (double) gLenA;
                }
                ++gW; if (gFilled < gSize) ++gFilled;
            }
            for (int c = 0; c < 2; ++c)
            {
                float x = bite.tick (o[c], c);
                const float driven = satPost[c].tick (x * (1.0f + q[15] * 5.0f)) / (1.0f + q[15] * 1.4f);
                x += q[15] * (driven - x);
                o[c] = x;
            }
            // Tame: dynamic cut of the harsh region, only when it gets loud.
            const float h0 = tameHp.tick (o[0], 0), h1 = tameHp.tick (o[1], 1);
            const float det = std::max (std::abs (h0), std::abs (h1));
            tameEnv += (det > tameEnv ? compAtk : compRel) * (det - tameEnv);
            const float thr = 0.22f - 0.18f * q[16];
            const float cut = (tameEnv > thr) ? (1.0f - thr / tameEnv) * q[16] : 0.0f;
            o[0] -= h0 * cut; o[1] -= h1 * cut;

            for (int c = 0; c < 2; ++c)
            {
                float x = o[c] + low[c] * q[8] + subS + thumpS;
                x = bodyEq.tick (x, c); x = airEq.tick (x, c); x = hp.tick (x, c); x = lpf.tick (x, c);
                o[c] = x;
            }
            if (q[12] > 0.0005f || reverbLive)
            {
                reverbLive = q[12] > 0.0005f;
                const float send = 0.5f * (o[0] + o[1]);
                for (int c = 0; c < 2; ++c) o[c] += reverb.tick (send, c, 0.72f + 0.22f * q[12]) * q[12] * 1.3f;
            }
            // Smash: fast stereo-linked compressor with make-up gain.
            const float lv = std::max (std::abs (o[0]), std::abs (o[1]));
            compEnv += (lv > compEnv ? compAtk : compRel) * (lv - compEnv);
            const float cthr = 0.5f - 0.42f * q[13];
            float cg = 1.0f;
            if (compEnv > cthr) cg = std::pow (compEnv / cthr, -0.8f * q[13]);
            cg *= 1.0f + q[13] * 1.1f;

            for (int c = 0; c < 2; ++c)
            {
                float x = o[c] * cg * q[14];
                const float y = x - dcX[c] + dcR * dcY[c]; dcX[c] = x; dcY[c] = y; o[c] = y;
            }
            // Safety limiter: ceiling -0.3 dBFS whatever the randomiser does.
            const float pk = std::max (std::abs (o[0]), std::abs (o[1]));
            const float need = pk > 0.966f ? 0.966f / pk : 1.0f;
            limGain = need < limGain ? need : limGain + limRel * (need - limGain);
            float a = o[0] * limGain, b = o[1] * limGain;
            if (! std::isfinite (a) || ! std::isfinite (b)) { reset(); a = b = 0; }
            L[i] = clampf (a, -0.966f, 0.966f); R[i] = clampf (b, -0.966f, 0.966f);
            peak = std::max (peak, std::max (std::abs (L[i]), std::abs (R[i])));
        }
        uiPeak.store (std::max (peak, uiPeak.load() * 0.96f));
    }

    static void copyCoeffs (Biquad& d, const Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }

    struct Target { static constexpr int N = 18; float v[N] = {}; };

    double sr = 44100.0, freeBeats = 0;
    std::array<Voice, kVoices> voices; std::array<Grain, kGrains> grains;
    uint64_t ageCounter = 0; int lastNote = 60; float bend = 0; bool sustain = false, droneOn = false, smoothInit = false, reverbLive = false;
    Target sm_; float combDelaySm[2] = {}, xoverSm = 180;
    Biquad xlp1, xlp2, xhp1, xhp2, bite, bodyEq, airEq, hp, lpf, tameHp;
    Comb combs[2][2]; FreqShifter shifter[2]; AdaaTanh sat[2], satLow[2], satPost[2]; AdaaFold folder[2]; Reverb reverb;
    std::vector<float> gbuf[2]; int gSize = 4096; int64_t gW = 0, gStart = 0, gLastStep = INT64_MIN; int gFilled = 0, gLenA = 64; bool gActive = false, gRev = false;
    float bedLvSm = 1, bedWSm = 1, topWSm = 1, sfFast = 0, sfSlow = 0, subNoteSm = 36; int subFollowPrev = 0;
    double gPos = 0, gInc = 1; float gGain = 0, gateSm2 = 1, carveEnv = 0, bedSplitSm = 1800; Biquad bedLp, bedLp2;
    Comb rings[2][2]; Biquad washHp; Rng noise; int64_t lastStep = INT64_MIN; int stepValue = 1; bool ringDelaySm = false;
    float patGain = 1, washSm = 0, bendEnv = 0, hiEnv = 0, thumpLevel = 0, ringD[2] = {}; double thumpT = 10.0, thumpPhase = 0;
    float held[2] = {}, dcX[2] = {}, dcY[2] = {}, holdPhase = 1, compEnv = 0, tameEnv = 0, limGain = 1, gateSm = 1, subEnv = 0;
    double subPhase = 0;
};

//==============================================================================
// Built-in source so the plugin makes sound before you load anything: detuned bowed saws + vowel-ish bursts.
inline void makeDemoSource (SampleData& s, double rate = 44100.0)
{
    const int n = (int) (rate * 4.0);
    s.rate = rate; s.l.assign ((size_t) n, 0); s.r.assign ((size_t) n, 0);
    Rng r; r.seed (42);
    double ph[6] = {}; const double f[6] = { 65.41, 130.81, 196.3, 261.2, 311.6, 392.9 };
    Biquad f1, f2;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / rate;
        if (i % 64 == 0) { f1.peak (500 + 350*std::sin (t*2.1), 4, 14, rate); f2.peak (1700 + 900*std::sin (t*3.7), 6, 16, rate); }
        float a = 0, b = 0;
        for (int k = 0; k < 6; ++k)
        {
            ph[k] += f[k] * (1 + 0.004*std::sin (t*(4.0 + k))) / rate; ph[k] -= std::floor (ph[k]);
            const float saw = float (2*ph[k] - 1) * (k == 0 ? 0.25f : 0.11f);
            a += saw * (k % 2 ? 1.0f : 0.6f); b += saw * (k % 2 ? 0.6f : 1.0f);
        }
        const double beat = std::fmod (t, 0.5);
        const float burst = r.bi() * (float) std::exp (-beat * 22.0) * (t > 1.0 ? 0.35f : 0.0f);
        const float swell = float (0.55 + 0.45*std::sin (t*1.3));
        s.l[(size_t) i] = clampf (f2.tick (f1.tick (a*swell + burst, 0), 0) * 0.35f, -1, 1);
        s.r[(size_t) i] = clampf (f2.tick (f1.tick (b*swell + burst*0.8f, 1), 1) * 0.35f, -1, 1);
    }
}
}
