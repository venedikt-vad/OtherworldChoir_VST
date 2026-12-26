#pragma once
#include "Parameters.h"
#include <initializer_list>
#include <utility>

namespace otherworld {
struct Patch { const char* name; Params p; };
struct Setting { Param key; float value; };
constexpr Patch patch(const char* name, std::initializer_list<Setting> changes) {
  Patch result{name,defaults()};
  for (auto [key,value] : changes) result.p[key] = value;
  return result;
}
inline constexpr std::array patches{
  patch("Otherworld",{}),
  patch("Dark Monastery",{{Singers,8},{Vowel,.72f},{Formant,-58},{Bass,72},{Abyss,18},{Darkness,40},
    {Warmth,16},{Attack,470},{Release,1700},{ReverbDecay,6},{PreDelay,50},{ReverbMix,37},{Amount,13},{Rate,.06f}}),
  patch("Fallen Angels",{{Vowel,.32f},{Formant,-22},{Singers,7},{Bass,42},{Heaven,28},{Release,2400},
    {ShiftMode,1},{Shimmer,85},{ShiftFeedback,48},{ReverbMix,52},{ReverbDecay,11},{Amount,28},{Rate,.08f}}),
  patch("Cathedral of Glass",{{Singers,6},{Vowel,1.74f},{Formant,26},{Heaven,50},{ChorusVoices,7},{Spread,100},
    {Size,95},{PreDelay,74},{ReverbMix,47},{ReverbTone,92},{ReverbDecay,12},{Shimmer,56},{Damping,17}}),
  patch("The Abyss",{{Singers,5},{Main,27},{Bass,81},{Abyss,100},{Formant,-86},{Vowel,.94f},{Darkness,74},
    {Attack,840},{Release,2900},{Cutoff,2500},{Warmth,22},{LowCut,25},{ShiftMode,1},{Shimmer,60},{ReverbDecay,9}}),
  patch("Ghost Children",{{Main,32},{Heaven,95},{Singers,3},{Formant,75},{Vowel,1.63f},{Air,60},{Vibrato,17},
    {Humanize,84},{ReverbMix,59},{ReverbDecay,7},{PreDelay,110},{Amount,25},{Shape,2},{Rate,.27f}}),
  patch("Ancient Ritual",{{Singers,9},{Formant,-38},{Vowel,.4f},{Bass,63},{Abyss,23},{Amount,65},{Sync,5},
    {Shape,1},{Individuality,24},{Cutoff,2400},{Resonance,48},{Warmth,28},{ShiftMode,2},{Shimmer,43},{ReverbDecay,5}}),
  patch("Frozen Souls",{{Singers,6},{Vowel,1.27f},{Air,35},{Vibrato,6},{Drift,9},{Ensemble,25},{Attack,1800},
    {Release,5200},{ReverbDecay,28},{ReverbMix,61},{Modulation,4},{Diffusion,95},{ChorusRate,.05f},{Amount,12},{Rate,.03f}}),
  patch("Cosmic Prayer",{{Singers,10},{Heaven,32},{Bass,38},{Width,100},{ChorusVoices,8},{ChorusDepth,7},
    {Amount,81},{Rate,.09f},{Individuality,58},{ShiftMode,3},{Shimmer,72},{ReverbDecay,14},{ReverbMix,50},{Size,100}}),
  patch("Silent Hill",{{Singers,5},{Formant,-28},{Vowel,1.52f},{Drift,92},{Vibrato,58},{Humanize,100},{Air,52},
    {ChorusDepth,11},{ChorusRate,.28f},{ChorusMix,46},{ChorusFeedback,49},{Amount,73},{Shape,2},{Rate,.43f},
    {ShiftMode,1},{ShiftPitch,1},{Shimmer,64},{ReverbDecay,8},{ReverbMix,44}}),
  patch("Seraphim",{{Singers,12},{Vowel,.14f},{Formant,34},{Heaven,47},{Width,94},{Attack,550},{Release,1960},
    {Shimmer,91},{ReverbTone,82},{ReverbDecay,9},{ReverbMix,43},{Amount,18},{Rate,.13f}}),
  patch("Black Mass",{{Singers,8},{Bass,100},{Abyss,70},{Main,68},{Formant,-65},{Attack,150},{Warmth,77},
    {Darkness,49},{Cutoff,1850},{Resonance,35},{ReverbTone,22},{ReverbDecay,6},{LowCut,37},{Level,-12}}),
  patch("Endless Dream",{{Singers,7},{Vowel,.94f},{Attack,1200},{Release,4100},{Air,32},{Bass,19},{Warmth,21},
    {Darkness,29},{Amount,48},{Rate,.05f},{Individuality,73},{Shape,2},{ReverbMix,47},{ReverbDecay,16},
    {ShiftMode,2},{Shimmer,35},{ChorusVoices,6},{ChorusRate,.14f}})
};
}
