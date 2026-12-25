#pragma once
// Factory starting points and the randomiser. Framework-free so they can be tested directly.
#include "Engine.h"
#include <utility>

namespace sm
{
struct Preset { const char* name; std::vector<std::pair<int, float>> values; };

// Presets change the sound only; your sample selection, output level and drone state are left alone.
inline bool presetKeeps (int i) { return i == p_selStart || i == p_selEnd || i == p_output || i == p_drone; }

// Style group for the Starting points menu.
inline const char* presetStyle (int index) { return index < 6 ? "Original" : index < 10 ? "Studies" : "Gated and glitchy"; }

inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list = [] {
    std::vector<Preset> v = {
      { "Cold Shiver", {} },
      { "Wire Strings (stretched)", { {p_scan,0.03f},{p_size,180},{p_density,45},{p_jitter,0.015f},{p_timing,0.1f},{p_spray,0.12f},{p_shards,0.06f},{p_reverse,0.35f},{p_shape,0.95f},
          {p_attack,350},{p_release,1800},{p_combTune,60},{p_combInt,12.12f},{p_combFb,0.92f},{p_combDamp,0.18f},{p_combMix,0.7f},{p_shift,6},{p_shiftMix,0.35f},{p_drive,9},{p_fold,0.06f},
          {p_crush,0},{p_downs,0},{p_gate,0},{p_space,0.45f},{p_width,1.5f},{p_smash,0.25f},{p_tame,0.4f},
          {p_scanLfoOn,1},{p_scanLfoRate,1},{p_scanLfoShape,6},{p_scanLfoDepth,0.12f} } },
      { "Foundry Stabs", { {p_scan,0.6f},{p_size,34},{p_density,70},{p_jitter,0.02f},{p_timing,0.05f},{p_shards,0.28f},{p_reverse,0.1f},{p_shape,0.18f},{p_attack,1},{p_release,140},
          {p_combTune,67},{p_combInt,6.03f},{p_combFb,-0.93f},{p_combDamp,0.08f},{p_combMix,0.8f},{p_shift,141},{p_shiftMix,0.3f},{p_drive,24},{p_fold,0.38f},{p_crush,0.2f},{p_downs,0.12f},
          {p_gate,0.9f},{p_gateRate,9},{p_lowDrive,12},{p_sub,0.3f},{p_harsh,0.2f},{p_smash,0.6f},
          {p_combLfoOn,1},{p_combLfoRate,8},{p_combLfoShape,5},{p_combLfoDepth,7} } },
      { "Press Machine", { {p_scan,-0.4f},{p_size,14},{p_density,31},{p_jitter,0.006f},{p_timing,0},{p_spray,0},{p_shards,0},{p_reverse,0.5f},{p_shape,0.1f},{p_attack,2},{p_release,90},
          {p_combTune,36},{p_combInt,19.02f},{p_combFb,0.95f},{p_combDamp,0.4f},{p_combMix,0.6f},{p_shiftMix,0},{p_drive,20},{p_fold,0.15f},{p_crush,0.35f},{p_downs,0.25f},
          {p_gate,1},{p_gateRate,11},{p_xover,240},{p_lowDrive,15},{p_lowLevel,2},{p_sub,0.45f},{p_space,0.06f},
          {p_scanLfoOn,1},{p_scanLfoRate,3},{p_scanLfoShape,5},{p_scanLfoDepth,0.6f} } },
      { "Torn Voice", { {p_scan,0.35f},{p_size,95},{p_density,26},{p_jitter,0.09f},{p_timing,0.45f},{p_spray,0.7f},{p_shards,0.18f},{p_reverse,0.45f},{p_shape,0.6f},{p_attack,25},{p_release,500},
          {p_combTune,48},{p_combInt,15.9f},{p_combFb,0.88f},{p_combMix,0.5f},{p_shift,-213},{p_shiftMix,0.5f},{p_drive,18},{p_fold,0.45f},{p_gate,0.55f},{p_gateRate,12},{p_space,0.28f},
          {p_combLfoOn,1},{p_combLfoRate,4},{p_combLfoShape,0},{p_combLfoDepth,3},{p_scanLfoOn,1},{p_scanLfoRate,5},{p_scanLfoShape,2},{p_scanLfoDepth,0.3f} } },
      { "Clean Grains (reference)", { {p_scan,1},{p_size,120},{p_density,30},{p_jitter,0},{p_timing,0},{p_spray,0},{p_shards,0},{p_reverse,0},{p_shape,1},{p_spread,0.2f},
          {p_combMix,0},{p_shiftMix,0},{p_drive,0},{p_fold,0},{p_crush,0},{p_downs,0},{p_gate,0},{p_lowDrive,0},{p_tame,0},{p_smash,0},{p_space,0},{p_width,1} } },
      // Settings fitted by measurement against reference mixes; they contain no audio.
      { "130 BPM: Shiver Study", { {p_scan,0.744f}, {p_size,148.416f}, {p_density,92.602f}, {p_timing,0.0f}, {p_shape,0.22f}, {p_spread,0.482f}, {p_combTune,62.0f}, {p_combInt,12.1f}, {p_combFb,0.873f}, {p_combDamp,0.354f}, {p_combMix,0.375f}, {p_shiftMix,0.253f}, {p_drive,14.054f}, {p_fold,0.585f}, {p_crush,0.0f}, {p_gate,0.024f}, {p_xover,120.0f}, {p_lowDrive,10.596f}, {p_lowLevel,3.973f}, {p_highLevel,3.992f}, {p_harsh,0.252f}, {p_tame,0.0f}, {p_body,-9.0f}, {p_air,7.991f}, {p_highCut,20000.0f}, {p_width,0.977f}, {p_space,0.298f}, {p_smash,0.556f}, {p_patOn,1.0f}, {p_patDepth,0.577f}, {p_hitBend,1.5f}, {p_wash,0.709f}, {p_ringAmt,0.15f}, {p_ringNote,73.69f}, {p_ringInt,5.13f}, {p_ringTime,2.57f}, {p_thump,1.0f}, {p_thumpNote,33.0f} } },
      { "140 BPM: Rozay Study", { {p_scan,-0.718f}, {p_size,245.587f}, {p_density,71.815f}, {p_jitter,0.074f}, {p_timing,0.119f}, {p_shape,0.729f}, {p_spread,0.878f}, {p_attack,15.0f}, {p_release,600.0f}, {p_combTune,64.0f}, {p_combInt,7.0f}, {p_combFb,0.118f}, {p_combDamp,0.0f}, {p_combMix,0.13f}, {p_shiftMix,0.297f}, {p_drive,24.185f}, {p_fold,0.0f}, {p_crush,0.05f}, {p_gate,0.27f}, {p_xover,330.168f}, {p_lowDrive,15.614f}, {p_lowLevel,-4.0f}, {p_sub,0.778f}, {p_highLevel,5.13f}, {p_harsh,0.291f}, {p_tame,0.209f}, {p_body,-7.751f}, {p_air,8.685f}, {p_highCut,20000.0f}, {p_width,1.373f}, {p_space,0.13f}, {p_smash,0.428f}, {p_patOn,1.0f}, {p_patSel,1.0f}, {p_patDepth,0.55f}, {p_hitBend,0.6f}, {p_ringAmt,0.736f}, {p_ringNote,76.07f}, {p_ringInt,-5.03f}, {p_ringTime,3.648f}, {p_thump,1.0f}, {p_thumpNote,29.0f} } },
      { "150 BPM: Spill Study", { {p_scan,0.592f}, {p_size,102.764f}, {p_density,108.058f}, {p_jitter,0.129f}, {p_timing,0.344f}, {p_shape,0.05f}, {p_spread,0.859f}, {p_combInt,19.02f}, {p_combFb,-0.96f}, {p_combDamp,0.0f}, {p_combMix,0.525f}, {p_shiftMix,0.345f}, {p_drive,15.928f}, {p_fold,0.241f}, {p_crush,0.09f}, {p_gate,0.581f}, {p_xover,135.348f}, {p_lowDrive,19.109f}, {p_lowLevel,-2.557f}, {p_sub,0.507f}, {p_highLevel,8.0f}, {p_harsh,0.469f}, {p_tame,0.048f}, {p_body,-9.0f}, {p_air,8.737f}, {p_highCut,20000.0f}, {p_width,1.739f}, {p_space,0.191f}, {p_smash,0.592f}, {p_patOn,1.0f}, {p_patSel,2.0f}, {p_patDepth,0.69f}, {p_hitBend,-2.0f}, {p_wash,1.0f}, {p_ringAmt,0.254f}, {p_ringNote,90.26f}, {p_ringInt,7.12f}, {p_ringTime,4.753f}, {p_thump,0.697f} } },
      { "155 BPM: Worm Study", { {p_scan,0.391f}, {p_size,96.186f}, {p_density,87.548f}, {p_jitter,0.058f}, {p_timing,0.18f}, {p_spray,0.4f}, {p_shape,0.096f}, {p_spread,0.732f}, {p_combTune,59.0f}, {p_combInt,15.9f}, {p_combFb,0.008f}, {p_combDamp,0.087f}, {p_combMix,0.341f}, {p_shiftMix,0.125f}, {p_drive,26.305f}, {p_fold,0.324f}, {p_crush,0.3f}, {p_gate,0.0f}, {p_xover,189.538f}, {p_lowDrive,4.178f}, {p_lowLevel,5.569f}, {p_sub,0.107f}, {p_highLevel,-5.678f}, {p_harsh,0.473f}, {p_tame,0.18f}, {p_body,-9.0f}, {p_air,11.814f}, {p_highCut,20000.0f}, {p_width,1.785f}, {p_space,0.198f}, {p_smash,0.386f}, {p_patOn,1.0f}, {p_patSel,6.0f}, {p_patDepth,0.818f}, {p_hitBend,3.0f}, {p_wash,0.696f}, {p_ringAmt,0.199f}, {p_ringNote,90.63f}, {p_ringInt,-8.07f}, {p_ringTime,1.138f}, {p_thump,1.0f}, {p_thumpNote,30.0f} } },
    };
    // Extensions of the Study sounds; every added control starts from "off" in all earlier starting points.
    auto extend = [&v] (const char* name, size_t base, std::vector<std::pair<int, float>> extra)
    { Preset pr { name, v[base].values }; for (auto& e : extra) pr.values.push_back (e); v.push_back (pr); };
    extend ("Glitch Bed (130 BPM)", 6, { {p_glitchOn,1},{p_glitchStep,8},{p_glitchSize,12},{p_glitchProb,0.35f},{p_glitchRev,0.2f},{p_glitchPitch,0},
        {p_bedOn,1},{p_bedSplit,1800},{p_bedChop,0.15f},{p_carve,0.5f},{p_gate2,0.45f},{p_gate2Rate,13} });
    extend ("Stutter Rain (150 BPM)", 8, { {p_glitchOn,1},{p_glitchStep,7},{p_glitchSize,13},{p_glitchProb,0.6f},{p_glitchRev,0.35f},{p_glitchPitch,7},
        {p_bedOn,1},{p_bedSplit,2400},{p_bedChop,0.35f},{p_carve,0.3f},{p_gate2,0.3f},{p_gate2Rate,11} });
    // Starting points for gated, glitchy, tightly separated layers. Named by what they do. Measured against
    // dense stereo mixes with a hard-gated top, a steadier centred middle and a near-mono sub (see README).
    extend ("Gate Weave (120 BPM)", 0, { {p_scan,0.62f},{p_size,120.0f},{p_density,90.0f},{p_shape,0.3f},{p_spread,0.8f},
        {p_combTune,62.0f},{p_combInt,12.1f},{p_combFb,0.8f},{p_combDamp,0.35f},{p_combMix,0.32f},{p_shiftMix,0.2f},{p_drive,14.0f},{p_fold,0.4f},{p_crush,0.05f},
        {p_gate,0.895f},{p_gateRate,11},{p_gate2,1.0f},{p_gate2Rate,13},
        {p_xover,150.0f},{p_lowDrive,8.0f},{p_sub,0.314f},{p_subFollow,1},{p_subFollowAmt,1.0f},{p_harsh,0.1f},{p_body,-5.591f},{p_air,4.746f},{p_width,1.016f},{p_space,0.25f},{p_smash,0.455f},
        {p_patOn,1},{p_patSel,5},{p_patRate,8},{p_patDepth,0.864f},{p_hitBend,0.8f},{p_wash,0.35f},{p_thump,0.969f},{p_thumpNote,33.0f},
        {p_glitchOn,1},{p_glitchStep,5},{p_glitchSize,11},{p_glitchProb,0.233f},{p_glitchRev,0.25f},{p_glitchPitch,0},
        {p_bedOn,1},{p_bedSplit,1800},{p_bedChop,0.222f},{p_carve,0.532f},{p_bedWidth,1.221f},{p_topWidth,1.046f}, {p_lowLevel,-19.704f}, {p_highLevel,3.837f}, {p_bedLevel,-2.622f} });
    extend ("Loose Grid (87 BPM)", 0, { {p_scan,-0.5f},{p_size,90.0f},{p_density,100.0f},{p_shape,0.2f},{p_spread,0.9f},
        {p_combTune,59.0f},{p_combInt,7.05f},{p_combFb,0.75f},{p_combDamp,0.3f},{p_combMix,0.3f},{p_shiftMix,0.25f},{p_drive,12.0f},{p_fold,0.3f},{p_crush,0.1f},
        {p_gate,0.782f},{p_gateRate,13},{p_gate2,0.55f},{p_gate2Rate,9},
        {p_xover,140.0f},{p_lowDrive,6.0f},{p_sub,0.653f},{p_subFollow,2},{p_subFollowAmt,0.8f},{p_harsh,0.302f},{p_body,-3.746f},{p_air,4.337f},{p_width,1.0f},{p_space,0.3f},{p_smash,0.21f},
        {p_patOn,0},{p_wash,0.0f},
        {p_glitchOn,1},{p_glitchStep,8},{p_glitchSize,12},{p_glitchProb,0.379f},{p_glitchRev,0.3f},{p_glitchPitch,5},
        {p_bedOn,1},{p_bedSplit,1400},{p_bedChop,0.248f},{p_carve,0.421f},{p_bedWidth,1.4f},{p_topWidth,0.686f}, {p_lowLevel,-7.000f}, {p_highLevel,9.420f}, {p_bedLevel,1.714f} });
    extend ("Held Wash (92 BPM)", 0, { {p_scan,0.2f},{p_size,200.0f},{p_density,70.0f},{p_shape,0.4f},{p_spread,1.0f},
        {p_combTune,55.0f},{p_combInt,12.1f},{p_combFb,0.7f},{p_combDamp,0.5f},{p_combMix,0.25f},{p_drive,8.0f},
        {p_gate,0.25f},{p_gateRate,8},{p_gate2,0.0f},
        {p_xover,130.0f},{p_lowDrive,5.0f},{p_lowLevel,-12.0f},{p_highLevel,8.0f},{p_sub,0.25f},{p_subFollow,3},{p_subFollowAmt,1.0f},{p_harsh,0.1f},{p_air,4.0f},{p_width,1.0f},{p_space,0.5f},{p_smash,0.3f},
        {p_combLfoOn,1},{p_combLfoRate,4},{p_combLfoShape,0},{p_combLfoDepth,5.0f},
        {p_glitchOn,1},{p_glitchStep,4},{p_glitchSize,8},{p_glitchProb,0.12f},{p_glitchRev,0.4f},{p_glitchPitch,7},
        {p_bedOn,1},{p_bedSplit,2200},{p_bedChop,0.5f},{p_carve,0.25f},{p_bedWidth,0.5f},{p_topWidth,1.8f} });
    return v;
    }();
    return list;
}

inline void applyPreset (int index, float* p)
{
    for (int i = 0; i < kNumParams; ++i) if (! presetKeeps (i)) p[i] = kParams[i].def;
    for (auto& kv : factoryPresets()[(size_t) index].values) p[kv.first] = kv.second;
}

// Bounded ranges, weighted toward the metallic/mechanical region. Post, split, envelope and selection are untouched.
inline void randomiseParams (float* p, Rng& r)
{
    auto lin  = [&] (int id, float a, float b) { p[id] = a + (b - a) * r.uni(); };
    auto lg   = [&] (int id, float a, float b) { p[id] = a * std::pow (b / a, r.uni()); };
    auto low  = [&] (int id, float a, float b) { const float u = r.uni(); p[id] = a + (b - a) * u * u; };
    auto pick = [&] (int id, std::initializer_list<float> c) { p[id] = *(c.begin() + (r.next() % c.size())); };
    lin (p_position, 0, 1);       low (p_scan, 0.01f, 1.2f); if (r.uni() < 0.3f) p[p_scan] = -p[p_scan];
    lg  (p_size, 8, 260);         lg (p_density, 12, 110);
    low (p_jitter, 0, 0.35f);     low (p_timing, 0, 0.8f);
    pick (p_pitch, { 0, 0, 0, -12, 12, -5, 7 });
    low (p_spray, 0, 3);          low (p_shards, 0, 0.55f);   lin (p_reverse, 0, 0.7f);
    lin (p_shape, 0.05f, 1);      lin (p_spread, 0.2f, 1);
    pick (p_combTune, { 36, 41, 43, 48, 51, 53, 55, 60, 63, 67, 70, 72 });
    pick (p_combInt, { 0.11f, 6.02f, 7.05f, 12.1f, 13, 15.9f, 19.03f });
    lin (p_combFb, 0.7f, 0.97f);  if (r.uni() < 0.4f) p[p_combFb] = -p[p_combFb];
    low (p_combDamp, 0, 0.6f);    lin (p_combMix, 0.3f, 0.9f);
    lin (p_shift, -400, 400);     low (p_shiftMix, 0, 0.7f);
    lin (p_drive, 6, 28);         low (p_fold, 0, 0.7f);      low (p_crush, 0, 0.55f); low (p_downs, 0, 0.45f);
    lin (p_gate, 0, 1);           pick (p_gateRate, { 5, 7, 8, 9, 11, 12, 13 });
    pick (p_combLfoRate, { 2, 3, 4, 5, 7, 8, 9, 11 }); pick (p_combLfoShape, { 0, 1, 2, 3, 4, 5, 5, 6 }); low (p_combLfoDepth, 0.2f, 12);
    pick (p_patSel, { 0, 1, 2, 3, 4, 5, 6, 7 });  pick (p_patRate, { 8, 10, 11, 11, 11, 12, 13 });  lin (p_patDepth, 0.7f, 1);
    p[p_hitBend] = r.uni() < 0.5f ? 0.0f : r.bi() * 5.0f;  low (p_wash, 0, 0.8f);
    low (p_ringAmt, 0, 0.8f);     pick (p_ringNote, { 64, 69, 71, 74, 76, 79, 83, 86 });  pick (p_ringInt, { -7.1f, -4.9f, -3.2f, 3.9f, 6.1f, 8.2f });  lg (p_ringTime, 0.3f, 5);
    pick (p_glitchStep, { 4, 5, 7, 8 });  pick (p_glitchSize, { 8, 9, 11, 12, 13 });  lin (p_glitchProb, 0.1f, 0.7f);  lin (p_glitchRev, 0, 0.5f);  pick (p_glitchPitch, { 0, 0, 0, 5, 12 });
    lg (p_bedSplit, 900, 3500);   lin (p_bedChop, 0, 0.6f);   lin (p_carve, 0, 0.7f);   lin (p_gate2, 0, 0.8f);   pick (p_gate2Rate, { 9, 11, 12, 13 });
    pick (p_scanLfoRate, { 1, 2, 3, 4, 5, 8 });        pick (p_scanLfoShape, { 0, 1, 2, 3, 5, 6 });       lin (p_scanLfoDepth, 0.05f, 0.7f);
    p[p_seed] = (float) (r.next() % 1000);
}

inline bool isRandomised (int i)
{
    return (i >= p_position && i <= p_spread) || (i >= p_combTune && i <= p_combMix) || (i >= p_shift && i <= p_gateRate)
        || i == p_combLfoRate || i == p_combLfoShape || i == p_combLfoDepth || i == p_scanLfoRate || i == p_scanLfoShape || i == p_scanLfoDepth || i == p_seed
        || (i >= p_patSel && i <= p_ringTime) || (i >= p_glitchStep && i <= p_glitchPitch) || (i >= p_bedSplit && i <= p_gate2Rate);
}

// "Nudge": a small mutation around the current sound. Choice parameters stay put.
inline void nudgeParams (float* p, Rng& r)
{
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& d = kParams[i];
        if (! isRandomised (i) || d.kind != kFloat || i == p_seed || i == p_pitch || i == p_combTune) continue;
        float range = d.max - d.min;
        if (i == p_shift)   range = 600;
        if (i == p_combFb)  range = 0.5f;
        if (i == p_size)    range = 150;
        if (i == p_density) range = 70;
        if (i == p_ringNote) continue;
        p[i] = clampf (p[i] + r.bi() * 0.07f * range, d.min, d.max);
    }
}
}
