#pragma once
#include "Parameters.h"

#include <array>
#include <cstdint>
#include <vector>

namespace otherworld {
struct Stereo { float l{}, r{}; };

class Choir {
public:
  Choir() = default;
  Choir(const Choir&) = delete; // Active registers reference this instance's packed tables.
  Choir& operator=(const Choir&) = delete;
  static constexpr int polyphony = 16;
  static constexpr int tailSeconds = 60;
  void prepare(double sampleRate, const Params& params = defaults());
  void setParams(const Params& params) noexcept;
  void transport(double tempo, double ppq, bool running) noexcept;
  static float motion(double cycles, int shape) noexcept;
  static float morph(float base, float depth, float wave) noexcept;
  struct View {
    std::array<float,16> pan{}, pitch{}, expression{}, vowel{};
    std::array<float,4> level{};
    float position = 0, tempo = 120;
  };
  View view() const noexcept;
  void midi(int status, int data1, int data2) noexcept;
  void panic() noexcept;
  Stereo tick() noexcept;
  static float resonance(int vowel, float hz) noexcept;
  static float envelopeGain(float x) noexcept { return x * (.36f + .64f * x); }
  float chorusPhase() const noexcept { return chorusPhase_; }
  int activeNotes() const noexcept;

private:
  static constexpr unsigned tableLength = 1024, subvoices = 16;
  using Table = std::array<float, tableLength>;
  struct alignas(16) Corner { float x[4]; };
  using Wave = std::array<Corner,tableLength+1>;
  struct Register {
    Corner weights;
    const Corner* samples;
    float multiplier, offset;
    int layer;
  };
  enum class Stage { Off, Attack, Decay, Sustain, Release };
  struct Singer {
    float phase, driftPhase, driftHz, cents, pan, gain;
    float entrance, scoop, wander, destination, changeIn;
    float lfoOffset, morph, detune, loudness;
    float left, right;
    int count;
    std::array<Register,4> registers;
  };
  struct Voice {
    Stage stage = Stage::Off;
    std::array<Singer, subvoices> singers{};
    int note = 0, channel = 0;
    bool held = false;
    std::uint64_t order = 0;
    float env = 0, releaseStart = 0, velocity = 0, breath = 0;
    float elapsed = 0, aspiration = 0, settling = 1;
    Stereo last{};
  };
  struct Delay {
    std::vector<float> data;
    unsigned index = 0;
    void init(unsigned size);
    float read(float samples) const noexcept;
    void push(float sample) noexcept;
  };

  void buildTables();
  void start(int channel, int note, int velocity) noexcept;
  void release(Voice& voice) noexcept;
  void updateSinger(Voice& v, unsigned i) noexcept;
  Stereo renderVoice(Voice& voice) noexcept;
  Stereo character(Stereo in) noexcept;
  void coefficients() noexcept;
  float shift(float input) noexcept;
  Stereo chorus(Stereo in) noexcept;
  Stereo reverb(Stereo in) noexcept;
  float noise() noexcept;

  std::vector<std::array<Wave,4>> tables_;
  std::array<float, 128> pitch_{};
  double cycles_ = 0, tempo_ = 120;
  float motionValue_ = 0;
  std::array<float,4> layerPeak_{};
  std::array<float,16> weights_{};
  float normalization_ = 1;
  std::array<float, 16> bend_{}, bendTarget_{};
  std::array<bool, 16> pedal_{};
  std::array<Voice, polyphony> voices_{};
  Params target_ = defaults(), smooth_ = defaults();
  float fs_ = 48000, invFs_ = 1.f / 48000, glide_ = 0, fade_ = 0, gain_ = 0;
  float chorusPhase_ = 0;
  float settleRate_ = 0, wanderRate_ = 0, breathLow_ = 0, breathHigh_ = 0;
  std::array<Delay, 2> chorusLines_{};
  struct Filter { float a{}, b{}, tilt{}, low{}; };
  std::array<Filter,2> filters_{};
  float g_=0, q_=0, tilt_=0, lowCut_=0, shiftDamp_=0;
  std::array<Delay, 2> pre_{};
  std::array<Delay, 4> room_{}, diffuser_{};
  Delay grain_;
  std::array<float, 4> roomLow_{}, feedback_{}, roomTime_{};
  std::array<float,2> grainPhase_{}, grainStep_{};
  float damping_ = 0, roomPhase_=0, shiftLow_=0, shifted_=0, shiftDC_=0;
  Stereo stolen_{};
  unsigned cycle_ = 0;
  std::uint64_t age_ = 0;
  std::uint32_t rng_ = 0x73dc49abu;
};
}
