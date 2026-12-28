#pragma once
#include "Choir.h"
#include "IPlug_include_in_plug_hdr.h"
#include <atomic>

class OtherworldChoir final : public iplug::Plugin {
public:
  explicit OtherworldChoir(const iplug::InstanceInfo& info);
  void OnReset() override;
  void ProcessMidiMsg(const iplug::IMidiMsg& msg) override;
  void ProcessBlock(iplug::sample** inputs, iplug::sample** outputs, int frames) override;
#if IPLUG_EDITOR
  bool ConstrainEditorResize(int& width, int& height) const override;
  void OnParentWindowResize(int width, int height) override;
#endif
#if defined(VST3_API)
  Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* stream) override;
  Steinberg::tresult PLUGIN_API getMidiControllerAssignment(Steinberg::int32 busIndex, Steinberg::int16 channel,
    Steinberg::Vst::CtrlNumber cc, Steinberg::Vst::ParamID& tag) override;
#endif
  otherworld::Params readParams() const;
  void apply(const otherworld::Params& p);
  struct Display {
    std::atomic<float> left{}, right{}, phase{};
    std::atomic<int> notes{};
    std::array<std::atomic<float>, 160> mid{}, side{};
    std::atomic<unsigned> sweep{};
    std::array<std::atomic<float>,16> pan{}, pitch{}, expression{}, vowel{};
    std::array<std::atomic<float>,4> layer{};
    std::atomic<float> cycles{}, tempo{120}, sampleRate{48000};
    std::array<std::atomic<float>,1024> audio{};
    std::atomic<unsigned> cursor{};
  };
  const Display& display() const { return display_; }

private:
#if IPLUG_EDITOR
  bool correctingHostResize_ = false;
#endif
  struct Event { iplug::IMidiMsg midi; unsigned order; };
  unsigned cursor_ = 0;
  otherworld::Choir choir_;
  Display display_;
  unsigned column_ = 0, skip_ = 0, stride_ = 1;
  float fall_ = 1.f, peakL_ = 0, peakR_ = 0;
  std::array<Event, 2048> events_{};
  unsigned count_ = 0;
  bool overflow_ = false;
};
