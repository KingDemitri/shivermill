#pragma once
// One table drives the engine, the host automation list, the UI and the randomiser.
namespace sm
{
enum Kind { kFloat, kBool, kChoice };

// id, display name, min, max, default, skew midpoint (0 = linear), step, kind, unit
#define SM_PARAMS(X) \
 X(selStart,   "Selection Start",   0,     1,     0,    0,    0,     kFloat,  "") \
 X(selEnd,     "Selection End",     0,     1,     1,    0,    0,     kFloat,  "") \
 X(position,   "Position",          0,     1,     0.2,  0,    0,     kFloat,  "") \
 X(scan,       "Scan Speed",       -2,     2,     0.15, 0,    0.01,  kFloat,  "x") \
 X(size,       "Grain Size",        2,     500,   70,   60,   0.1,   kFloat,  "ms") \
 X(density,    "Density",           1,     200,   38,   30,   0.1,   kFloat,  "Hz") \
 X(jitter,     "Position Jitter",   0,     1,     0.04, 0.12, 0,     kFloat,  "") \
 X(timing,     "Timing Chaos",      0,     1,     0.2,  0,    0,     kFloat,  "") \
 X(pitch,      "Pitch",            -24,    24,    0,    0,    0.01,  kFloat,  "st") \
 X(spray,      "Pitch Spray",       0,     12,    0.2,  2,    0.01,  kFloat,  "st") \
 X(shards,     "Octave Shards",     0,     1,     0.12, 0,    0,     kFloat,  "") \
 X(reverse,    "Reverse Chance",    0,     1,     0.2,  0,    0,     kFloat,  "") \
 X(shape,      "Grain Softness",    0,     1,     0.55, 0,    0,     kFloat,  "") \
 X(spread,     "Stereo Spread",     0,     1,     0.6,  0,    0,     kFloat,  "") \
 X(attack,     "Attack",            1,     4000,  8,    200,  0.1,   kFloat,  "ms") \
 X(release,    "Release",           5,     8000,  300,  600,  0.1,   kFloat,  "ms") \
 X(combTune,   "Comb Tune",         24,    96,    55,   0,    0.01,  kFloat,  "note") \
 X(combInt,    "Comb Interval",     0,     24,    7.1,  0,    0.01,  kFloat,  "st") \
 X(combFb,     "Comb Feedback",    -0.99,  0.99,  0.84, 0,    0.001, kFloat,  "") \
 X(combDamp,   "Comb Damping",      0,     1,     0.25, 0,    0,     kFloat,  "") \
 X(combMix,    "Comb Mix",          0,     1,     0.65, 0,    0,     kFloat,  "") \
 X(keyTrack,   "Comb Key Track",    0,     1,     1,    0,    1,     kBool,   "") \
 X(shift,      "Frequency Shift",  -2000,  2000,  37,   0,    0.1,   kFloat,  "Hz") \
 X(shiftMix,   "Shift Mix",         0,     1,     0.25, 0,    0,     kFloat,  "") \
 X(drive,      "Drive",             0,     36,    14,   0,    0.1,   kFloat,  "dB") \
 X(fold,       "Wavefold",          0,     1,     0.2,  0,    0,     kFloat,  "") \
 X(crush,      "Bit Crush",         0,     1,     0.15, 0,    0,     kFloat,  "") \
 X(downs,      "Downsample",        0,     1,     0.08, 0,    0,     kFloat,  "") \
 X(gate,       "Shiver Gate",       0,     1,     0.35, 0,    0,     kFloat,  "") \
 X(gateRate,   "Gate Rate",         0,     14,    11,   0,    1,     kChoice, "") \
 X(xover,      "Crossover",         60,    800,   180,  200,  1,     kFloat,  "Hz") \
 X(lowDrive,   "Low Drive",         0,     24,    6,    0,    0.1,   kFloat,  "dB") \
 X(lowLevel,   "Low Level",        -48,    12,    0,    -9,   0.1,   kFloat,  "dB") \
 X(sub,        "Sub",               0,     1,     0,    0,    0,     kFloat,  "") \
 X(highLevel,  "High Level",       -48,    12,    0,    -9,   0.1,   kFloat,  "dB") \
 X(monoLow,    "Mono Low",          0,     1,     1,    0,    1,     kBool,   "") \
 X(combLfoOn,  "Comb LFO On",       0,     1,     0,    0,    1,     kBool,   "") \
 X(combLfoRate,"Comb LFO Rate",     0,     14,    5,    0,    1,     kChoice, "") \
 X(combLfoShape,"Comb LFO Shape",   0,     6,     0,    0,    1,     kChoice, "") \
 X(combLfoDepth,"Comb LFO Depth",   0,     24,    5,    7,    0.01,  kFloat,  "st") \
 X(scanLfoOn,  "Scan LFO On",       0,     1,     0,    0,    1,     kBool,   "") \
 X(scanLfoRate,"Scan LFO Rate",     0,     14,    3,    0,    1,     kChoice, "") \
 X(scanLfoShape,"Scan LFO Shape",   0,     6,     1,    0,    1,     kChoice, "") \
 X(scanLfoDepth,"Scan LFO Depth",   0,     1,     0.25, 0,    0,     kFloat,  "") \
 X(harsh,      "Harshness",        -1,     1,     0,    0,    0,     kFloat,  "") \
 X(biteFreq,   "Bite Frequency",    1000,  9000,  3400, 3200, 1,     kFloat,  "Hz") \
 X(tame,       "Tame",              0,     1,     0.25, 0,    0,     kFloat,  "") \
 X(body,       "Body",             -12,    12,    0,    0,    0.1,   kFloat,  "dB") \
 X(air,        "Air",              -12,    12,    0,    0,    0.1,   kFloat,  "dB") \
 X(lowCut,     "Low Cut",           20,    1000,  20,   120,  1,     kFloat,  "Hz") \
 X(highCut,    "High Cut",          800,   20000, 18000,5000, 1,     kFloat,  "Hz") \
 X(width,      "Width",             0,     2,     1.1,  0,    0,     kFloat,  "") \
 X(space,      "Space",             0,     1,     0.12, 0,    0,     kFloat,  "") \
 X(smash,      "Smash",             0,     1,     0.35, 0,    0,     kFloat,  "") \
 X(output,     "Output",           -36,    12,   -6,    -9,   0.1,   kFloat,  "dB") \
 X(drone,      "Drone (Hold)",      0,     1,     0,    0,    1,     kBool,   "") \
 X(seed,       "Seed",              0,     999,   7,    0,    1,     kFloat,  "") \
 X(patOn,      "Pattern On",        0,     1,     0,    0,    1,     kBool,   "") \
 X(patSel,     "Pattern",           0,     7,     0,    0,    1,     kChoice, "") \
 X(patRate,    "Pattern Step",      0,     14,    11,   0,    1,     kChoice, "") \
 X(patDepth,   "Pattern Depth",     0,     1,     0.9,  0,    0,     kFloat,  "") \
 X(hitBend,    "Hit Bend",         -12,    12,    0,    0,    0.01,  kFloat,  "st") \
 X(wash,       "Noise Wash",        0,     1,     0,    0,    0,     kFloat,  "") \
 X(ringAmt,    "Ring Amount",       0,     1,     0,    0,    0,     kFloat,  "") \
 X(ringNote,   "Ring Tune",         48,    108,   76,   0,    0.01,  kFloat,  "note") \
 X(ringInt,    "Ring Interval",    -24,    24,   -4.9,  0,    0.01,  kFloat,  "st") \
 X(ringTime,   "Ring Time",         0.05,  8,     1.5,  1,    0.01,  kFloat,  "s") \
 X(thump,      "Thump",             0,     1,     0,    0,    0,     kFloat,  "") \
 X(thumpNote,  "Thump Tune",        24,    48,    31,   0,    0.01,  kFloat,  "note") \
 X(glitchOn,   "Glitch On",         0,     1,     0,    0,    1,     kBool,   "") \
 X(glitchStep, "Glitch Step",       0,     14,    8,    0,    1,     kChoice, "") \
 X(glitchSize, "Glitch Size",       0,     14,    11,   0,    1,     kChoice, "") \
 X(glitchProb, "Glitch Chance",     0,     1,     0.4,  0,    0,     kFloat,  "") \
 X(glitchRev,  "Glitch Reverse",    0,     1,     0.2,  0,    0,     kFloat,  "") \
 X(glitchPitch,"Glitch Pitch Spread",0,    12,    0,    0,    0.01,  kFloat,  "st") \
 X(glitchMix,  "Glitch Mix",        0,     1,     1,    0,    0,     kFloat,  "") \
 X(bedOn,      "Bed Split On",      0,     1,     0,    0,    1,     kBool,   "") \
 X(bedSplit,   "Bed Split",         400,   6000,  1800, 1800, 1,     kFloat,  "Hz") \
 X(bedChop,    "Bed Chop",          0,     1,     0.25, 0,    0,     kFloat,  "") \
 X(carve,      "Carve",             0,     1,     0,    0,    0,     kFloat,  "") \
 X(gate2,      "Gate B Depth",      0,     1,     0,    0,    0,     kFloat,  "") \
 X(gate2Rate,  "Gate B Rate",       0,     14,    13,   0,    1,     kChoice, "") \
 X(bedLevel,   "Bed Level",         -24,   12,    0,    0,    0.1,   kFloat,  "dB") \
 X(bedWidth,   "Bed Width",         0,     2,     1,    0,    0,     kFloat,  "") \
 X(topWidth,   "Top Width",         0,     2,     1,    0,    0,     kFloat,  "") \
 X(subFollow,  "Sub Follow",        0,     3,     0,    0,    1,     kChoice, "") \
 X(subFollowAmt,"Sub Follow Amount",0,     1,     1,    0,    0,     kFloat,  "")

enum ParamId {
#define SM_E(id,...) p_##id,
    SM_PARAMS(SM_E)
#undef SM_E
    kNumParams
};

struct ParamDef { const char* id; const char* name; float min, max, def, mid, step; Kind kind; const char* unit; };

inline const ParamDef kParams[kNumParams] = {
#define SM_D(id,nm,mn,mx,df,md,st,kd,un) { #id, nm, (float)(mn), (float)(mx), (float)(df), (float)(md), (float)(st), kd, un },
    SM_PARAMS(SM_D)
#undef SM_D
};

// Musical divisions shared by both LFOs and the gate. Values are length in quarter notes.
inline const char* const kDivNames[15] = { "8 bars","4 bars","2 bars","1 bar","1/2","1/4","1/4 T","1/8 D","1/8","1/8 T","1/16 D","1/16","1/16 T","1/32","1/64" };
inline const double kDivBeats[15] = { 32, 16, 8, 4, 2, 1, 2.0/3, .75, .5, 1.0/3, .375, .25, 1.0/6, .125, .0625 };
// Original 16-step patterns. High lane: '.' gap, 'x' hit, 'X' accent. Low lane: 'k' = thump.
inline const char* const kPatternNames[8] = { "Broken Wire","Lurch","Three Three Two","Roll Out","Half Weight","Stutter","Sparse Alarm","From Seed" };
inline const char* const kPatternHi[7] = { "Xx..x.Xx..xX.x..", "X.....xxX...x.x.", "X..x..x.X..x..x.", "x.x.x.x.Xx.xXXXX", "xxxxxx..XXxx....", "XXX.XX..X.XXX.X.", "X...........xX.." };
inline const char* const kPatternLo[7] = { "k.....k...k.....", "k..k......k..k..", "k..k..k.k..k..k.", "k.......k.....kk", "k.........k.....", "k....k..k.......", "k.........k....." };
inline const char* const kSubFollowNames[4] = { "Off","Rhythm","Level","Pitch" };
inline const char* const kShapeNames[7] = { "Sine","Triangle","Saw Up","Saw Down","Square","Steps (S&H)","Drift" };
}
