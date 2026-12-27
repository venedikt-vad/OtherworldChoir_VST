#include "Choir.h"
#include "Presets.h"
#include <chrono>

#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace otherworld;
namespace {
void check(bool ok, const char* what) {
  if (!ok) { std::fprintf(stderr, "%s\n", what); std::exit(1); }
}
struct Measure { double rms, stereo; };
Measure measure(Choir& c, int frames) {
  double energy = 0, side = 0;
  for (int i = 0; i < frames; ++i) {
    const auto [l, r] = c.tick();
    check(std::isfinite(l) && std::isfinite(r) && std::abs(l) < 1 && std::abs(r) < 1, "Invalid audio");
    energy += .5 * (l*l + r*r);
    side += (l-r)*(l-r);
  }
  return {std::sqrt(energy / frames), std::sqrt(side / frames)};
}
}

int main() {
  Choir choir;
  auto p = defaults();
  p[Air] = p[ChorusMix] = p[ReverbMix] = p[Ensemble] = p[Drift] = p[Width] = 0;
  p[Attack] = 90; p[Decay] = 50; p[Sustain] = 85; p[Release] = 120;
  choir.prepare(48000, p);
  check(measure(choir, 512).rms == 0, "Idle engine is not silent");
  choir.midi(0x90, 60, 100);
  const auto onset = measure(choir, 480);
  measure(choir, 7000);
  const auto held = measure(choir, 48000);
  check(held.rms > .01 && held.rms > onset.rms * 12 && held.stereo == 0, "Attack, sustain, or mono width failed");
  choir.midi(0xb0, 64, 127);
  choir.midi(0x90, 60, 0);
  check(measure(choir, 15000).rms > .01, "Sustain pedal ignored");
  choir.midi(0xb0, 64, 0);
  check(measure(choir, 1000).rms > .004, "Missing release");
  measure(choir, 7000);
  check(measure(choir, 1024).rms == 0, "Dry release has not ended");

  // Compare spectra in frequency bands at a low pitch with dense harmonics.
  p[Attack] = 2; p[Sustain] = 100;
  const auto band = [&](float vowel, int lo, int hi) {
    p[Vowel] = vowel;
    choir.prepare(48000, p);
    choir.midi(0x90, 45, 127); // 110 Hz; 4800 samples cover exactly eleven periods.
    measure(choir, 4800);
    double result = 0;
    float audio[4800];
    for (auto& x : audio) x = choir.tick().l;
    for (int h = lo; h <= hi; ++h) {
      double x = 0, y = 0;
      for (int i = 0; i < 4800; ++i) {
        const double phase = 6.283185307179586 * 11 * h * i / 4800;
        x += audio[i] * std::cos(phase); y += audio[i] * std::sin(phase);
      }
      result += x*x + y*y;
    }
    return result;
  };
  check(band(0, 7, 12) > 5 * band(1, 7, 12), "AAH and OOH formants not distinct");
  check(band(2, 19, 26) > 4 * band(1, 19, 26), "EEH is missing its upper formant");

  p[Vowel] = 1; p[ChorusMix] = 65; p[ChorusDepth] = 8; p[Release] = 5;
  choir.prepare(48000, p);
  choir.midi(0x90, 48, 110);
  check(measure(choir, 24000).stereo > .008, "Chorus does not create stereo from a mono input");
  p[ChorusMix] = 0; p[ReverbMix] = 75; p[ReverbDecay] = 3;
  choir.prepare(44100, p);
  for (int i = 0; i < 22; ++i) choir.midi(0x90, 42+i, 106);
  check(measure(choir, 22050).rms > .02, "Polyphonic render is too quiet");
  choir.midi(0xb0, 123, 0);
  measure(choir, 5000);
  check(measure(choir, 22050).rms > .001, "Missing reverb after release");
  measure(choir, 44100 * 5);
  check(measure(choir, 4096).rms < .0001, "Reverb did not decay");

  const auto shimmerDifference = [&](float feedback, float mix) {
    auto s = defaults();
    s[Attack] = 2; s[ChorusMix] = 0; s[ReverbMix] = mix;
    s[Shimmer] = 100; s[ShiftFeedback] = feedback;
    Choir upper, lower;
    s[ShiftMode] = 0; upper.prepare(48000, s);
    s[ShiftMode] = 1; lower.prepare(48000, s);
    upper.midi(0x90, 52, 120); lower.midi(0x90, 52, 120);
    double energy = 0;
    for (int i=0; i<48000; ++i) {
      const auto a = upper.tick(), b = lower.tick();
      energy += (a.l-b.l)*(a.l-b.l) + (a.r-b.r)*(a.r-b.r);
    }
    return std::sqrt(energy/48000);
  };
  const float maxShiftFeedback = float(specs[ShiftFeedback].max);
  const auto shimmerAtZero = shimmerDifference(0, 100);
  check(shimmerAtZero>.0001 && shimmerDifference(maxShiftFeedback, 100)>shimmerAtZero*.5,
        "Shimmer stopped responding to new notes at maximum feedback");
  check(shimmerDifference(maxShiftFeedback, 0)==0, "Shimmer leaked into the dry mix");

  for (const auto& preset : patches) {
    choir.prepare(48000,preset.p);
    choir.midi(0x90,52,118);
    check(measure(choir,32000).rms>.0005,preset.name);
  }
  p=defaults(); p[Sync]=4; p[Amount]=100; p[Individuality]=0;
  choir.prepare(48000,p);
  choir.transport(120,0,true);
  choir.midi(0x90,57,120);
  measure(choir,24000);
  check(std::abs(choir.view().position-.25f)<.001 && choir.view().vowel[0]>1.98f,"Bar sync or morph depth incorrect");
  choir.transport(90,3,true);
  measure(choir,4096);
  check(choir.view().vowel[0]<.05f,"Motion lost beat position after seek");

  p=defaults(); p[ReverbMix]=100; p[Release]=5; p[Attack]=4; p[ReverbDecay]=1.5f;
  choir.prepare(48000,p);
  choir.midi(0x90,50,127);
  measure(choir,24000);
  p[Freeze]=1; choir.setParams(p);
  choir.midi(0x80,50,0);
  measure(choir,30000);
  const auto frozen=measure(choir,48000).rms;
  measure(choir,96000);
  const auto later=measure(choir,48000).rms;
  check(frozen>.0005 && later>frozen*.75 && later<frozen*1.25,"Freeze lost energy or became unstable");
  p[Freeze]=0; choir.setParams(p);
  measure(choir,150000);
  check(measure(choir,4096).rms<.0001,"Unfreeze did not release the room");

  p=defaults(); p[Attack]=2; p[ChorusMix]=p[ReverbMix]=p[Air]=p[Main]=0;
  choir.prepare(48000,p);
  choir.midi(0x90,60,120);
  check(measure(choir,4096).rms==0,"Silent layers leak audio");
  for (int i=0;i<4;++i) {
    p[Abyss+i]=85;
    choir.prepare(48000,p);
    choir.midi(0x90,60,120);
    check(measure(choir,8192).rms>.005 && choir.view().level[i]>.001,"An octave layer is silent");
    p[Abyss+i]=0;
  }
  p=defaults(); p[Singers]=16; p[ChorusVoices]=8; p[ChorusDepth]=20; p[ChorusFeedback]=75;
  p[Heaven]=p[Abyss]=p[Bass]=p[Shimmer]=p[Amount]=100; p[ShiftMode]=3;
  p[ShiftFeedback]=maxShiftFeedback; p[Modulation]=100; p[Size]=100; p[Diffusion]=100;
  choir.prepare(48000,p);
  for (int i=0;i<16;++i) choir.midi(0x90,40+i,115);
  const auto start=std::chrono::steady_clock::now();
  check(measure(choir,24000).rms>.01,"Full load silent");
  std::printf("16 notes x 16 singers, four layers, 500 ms at 48 kHz: %.1f ms\n",
    std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
}
