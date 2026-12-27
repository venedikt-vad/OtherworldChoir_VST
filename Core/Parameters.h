#pragma once
#include <array>

namespace otherworld {
enum Param { Vowel, Ensemble, Drift, Air, Width, Level, Attack, Decay, Sustain, Release,
             ChorusMix, ChorusRate, ChorusDepth, ReverbMix, ReverbDecay, ReverbTone,
             Singers, Humanize, Vibrato, Formant, Abyss, Bass, Main, Heaven,
             ChorusVoices, ChorusFeedback, Spread, Cutoff, Resonance, Warmth, Darkness,
             Size, PreDelay, Diffusion, LowCut, Modulation, Freeze,
             Shimmer, ShiftFeedback, ShiftMode, ShiftPitch, Damping,
             Amount, Rate, Shape, Individuality, Sync, ParamCount };

inline constexpr const char* shifts[]{"Heaven", "Abyss", "Fifth", "Dual"};
inline constexpr const char* shapes[]{"Sine", "Triangle", "Smooth random"};
inline constexpr const char* divisions[]{"Free", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars"};
inline constexpr float beats[]{0, .5f, 1, 2, 4, 8, 16, 32};

struct Spec { const char* name; const char* unit; double initial, min, max, step, power; };
inline constexpr std::array<Spec, ParamCount> specs{{
  {"Vowel Morph",   "",    0,     0,     2, .001, 1},
  {"Ensemble",     "%",   58,     0,   100,   .1, 1},
  {"Drift",        "%",   35,     0,   100,   .1, 1},
  {"Air",          "%",    0,     0,   100,   .1, 1},
  {"Width",        "%",   78,     0,   100,   .1, 1},
  {"Output",       "dB",   0,   -36,     6,   .1, 1},
  {"Attack",       "ms", 210,     2,  5000,    1, 3},
  {"Decay",        "ms", 430,     5,  5000,    1, 3},
  {"Sustain",      "%",   82,     0,   100,   .1, 1},
  {"Release",      "ms", 890,     5,  8000,    1, 3},
  {"Chorus Mix",   "%",   23,     0,   100,   .1, 1},
  {"Chorus Rate",  "Hz", .42,   .01,     5,  .01, 2},
  {"Chorus Depth", "ms", 4.2,     0,    20,  .01, 1},
  {"Reverb Mix",   "%",   25,     0,   100,   .1, 1},
  {"Reverb Decay", "s",  3.6,    .3,    30,  .01, 2},
  {"Reverb Tone",  "%",   47,     0,   100,   .1, 1},
  {"Singers", "", 4, 1, 16, 1, 1},
  {"Humanize", "%", 52, 0, 100, .1, 1},
  {"Vibrato", "%", 27, 0, 100, .1, 1},
  {"Formant", "%", 0, -100, 100, .1, 1},
  {"Abyss -24", "%", 0, 0, 100, .1, 1},
  {"Bass -12", "%", 0, 0, 100, .1, 1},
  {"Main", "%", 100, 0, 100, .1, 1},
  {"Heaven +12", "%", 0, 0, 100, .1, 1},
  {"Chorus Voices", "", 4, 1, 8, 1, 1},
  {"Chorus Feedback", "%", 9, 0, 75, .1, 1},
  {"Stereo Spread", "%", 85, 0, 100, .1, 1},
  {"Cutoff", "Hz", 20000, 90, 20000, 1, 3},
  {"Resonance", "%", 0, 0, 100, .1, 1},
  {"Warmth", "%", 0, 0, 100, .1, 1},
  {"Darkness", "%", 0, 0, 100, .1, 1},
  {"Room Size", "%", 52, 0, 100, .1, 1},
  {"Pre-delay", "ms", 18, 0, 300, .1, 2},
  {"Diffusion", "%", 67, 0, 100, .1, 1},
  {"Low Cut", "Hz", 65, 20, 800, 1, 2},
  {"Room Modulation", "%", 16, 0, 100, .1, 1},
  {"Freeze", "", 0, 0, 1, 1, 1},
  {"Shimmer", "%", 0, 0, 100, .1, 1},
  {"Shift Feedback", "%", 28, 0, 90, .1, 1},
  {"Shift Mode", "", 0, 0, 3, 1, 1},
  {"Pitch Trim", "st", 0, -12, 12, 1, 1},
  {"Shift Damping", "%", 42, 0, 100, .1, 1},
  {"Motion Amount", "%", 0, 0, 100, .1, 1},
  {"Motion Rate", "Hz", .12, .01, 4, .01, 2},
  {"Motion Shape", "", 0, 0, 2, 1, 1},
  {"Individuality", "%", 35, 0, 100, .1, 1},
  {"Motion Sync", "", 0, 0, 7, 1, 1},
}};
using Params = std::array<float, ParamCount>;
constexpr Params defaults() {
  Params values{};
  for (int i = 0; i < ParamCount; ++i) values[i] = static_cast<float>(specs[i].initial);
  return values;
}
}
