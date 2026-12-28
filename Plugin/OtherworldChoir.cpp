#include "OtherworldChoir.h"
#include "Editor.h"
#include "IPlug_include_in_plug_src.h"
#if defined(VST3_API)
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#endif

#include <algorithm>
#include <cmath>

using namespace iplug;
using namespace otherworld;

#if IPLUG_EDITOR
namespace {
constexpr float minEditorScale=.5f, maxEditorScale=2.f;
}
#endif

OtherworldChoir::OtherworldChoir(const InstanceInfo& info)
  : iplug::Plugin(info, MakeConfig(ParamCount, 1)) {
  for (int i = 0; i < ParamCount; ++i) {
    const auto& s = specs[i];
    const char* group = i < Attack ? "Voicing" : i < ChorusMix ? "Envelope" : i < ReverbMix ? "Chorus" :
      i < Singers ? "Reverb" : i < Abyss ? "Voicing" : i < ChorusVoices ? "Layers" : i < Cutoff ? "Chorus" :
      i < Size ? "Character" : i < Shimmer ? "Reverb" : i < Amount ? "Shimmer" : "Motion";
    const char* const* names = i == ShiftMode ? shifts : i == Shape ? shapes : i == Sync ? divisions : nullptr;
    if (names) {
      GetParam(i)->InitEnum(s.name, 0, int(s.max)+1, "", 0, group);
      for (int j=0;j<=s.max;++j) GetParam(i)->SetDisplayText(j,names[j]);
    } else if (i==Freeze) GetParam(i)->InitBool(s.name,false,"",0,group);
    else if (i==Singers || i==ChorusVoices || i==ShiftPitch)
      GetParam(i)->InitInt(s.name,int(s.initial),int(s.min),int(s.max),s.unit,0,group);
    else GetParam(i)->InitDouble(s.name, s.initial, s.min, s.max, s.step, s.unit, 0, group, IParam::ShapePowCurve(s.power));
  }
  MakeDefaultPreset("Otherworld", 1);
#if IPLUG_EDITOR
  using namespace igraphics;
  mMakeGraphicsFunc = [this] {
    const float scale=std::clamp(GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT),minEditorScale,maxEditorScale);
    auto* graphics=MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS, scale);
    graphics->SetScaleConstraints(minEditorScale,maxEditorScale);
    return graphics;
  };
  mLayoutFunc = [](IGraphics* graphics) { LayoutChoirEditor(*graphics); };
#endif
}

#if IPLUG_EDITOR
bool OtherworldChoir::ConstrainEditorResize(int& width,int& height) const {
  const auto* graphics=GetUI();
  const double dpi=graphics ? graphics->GetPlatformWindowScale() : 1.;
  const double baseWidth=PLUG_WIDTH*dpi, baseHeight=PLUG_HEIGHT*dpi;
  const double x=width/baseWidth, y=height/baseHeight;
  const double scale=std::clamp(std::min(x,y),double(minEditorScale),double(maxEditorScale));
  // Pixel rounding is allowed for sizes already at the design aspect ratio.
  if (std::abs(width-baseWidth*scale)<=1. && std::abs(height-baseHeight*scale)<=1.) return true;
  width=int(std::lround(baseWidth*scale));
  height=int(std::lround(baseHeight*scale));
  return false;
}

void OtherworldChoir::OnParentWindowResize(int width,int height) {
  if (auto* graphics=GetUI()) {
    const int requestedWidth=width, requestedHeight=height;
    ConstrainEditorResize(width,height);
    const double dpi=graphics->GetPlatformWindowScale();
    // Match the rounded host dimensions with a single draw scale.
    const float scale=float(std::max(width/(PLUG_WIDTH*dpi),height/(PLUG_HEIGHT*dpi)));
    graphics->Resize(PLUG_WIDTH,PLUG_HEIGHT,std::nextafter(scale,maxEditorScale+1.f),false);
    const int actualWidth=int(graphics->WindowWidth()*dpi);
    const int actualHeight=int(graphics->WindowHeight()*dpi);

    // Some hosts send onSize/set_size without applying the aspect constraint.
    // Ask the wrapper to fit the view just as we do for an in-editor drag.
    if (!correctingHostResize_ &&
        (std::abs(requestedWidth-actualWidth)>1 || std::abs(requestedHeight-actualHeight)>1)) {
      correctingHostResize_=true;
      SetEditorSize(requestedWidth,requestedHeight);
      EditorResize(actualWidth,actualHeight);
      correctingHostResize_=false;
    }
    // iPlug2's host-driven resize path does not update getSize() on Windows.
    SetEditorSize(int(graphics->WindowWidth()*dpi),int(graphics->WindowHeight()*dpi));
  }
}
#endif

Params OtherworldChoir::readParams() const {
  Params p{};
  for (int i = 0; i < ParamCount; ++i) p[i] = static_cast<float>(GetParam(i)->Value());
  return p;
}

void OtherworldChoir::apply(const Params& p) {
  for (int i=0;i<ParamCount;++i) {
    const double value = GetParam(i)->ToNormalized(p[i]);
    BeginInformHostOfParamChangeFromUI(i);
    SendParameterValueFromUI(i,value);
    EndInformHostOfParamChangeFromUI(i);
  }
  SendCurrentParamValuesFromDelegate();
}

#if defined(VST3_API)
Steinberg::tresult PLUGIN_API OtherworldChoir::getMidiControllerAssignment(Steinberg::int32 busIndex,
    Steinberg::int16 channel, Steinberg::Vst::CtrlNumber cc, Steinberg::Vst::ParamID& tag) {
  if (busIndex == 0 && channel >= 0 && channel < 16 && cc == Steinberg::Vst::kCtrlModWheel) {
    tag = Vowel;
    return Steinberg::kResultTrue;
  }
  return iplug::Plugin::getMidiControllerAssignment(busIndex, channel, cc, tag);
}

Steinberg::tresult PLUGIN_API OtherworldChoir::setState(Steinberg::IBStream* stream) {
  // iPlug writes raw doubles followed by the 32-bit bypass flag. Keep v1's
  // sixteen-value prefix and accept a final short read even with kResultFalse.
  if (!stream) return Steinberg::kInvalidArgument;
  std::array<char,ParamCount*sizeof(double)+5> bytes{};
  int n = 0;
  while (n < int(bytes.size())) {
    Steinberg::int32 count = 0;
    stream->read(bytes.data()+n,int(bytes.size())-n,&count);
    if (count < 0 || count > int(bytes.size())-n) return Steinberg::kResultFalse;
    if (!count) break;
    n += count;
  }
  if (n != 16*sizeof(double)+4 && n != ParamCount*sizeof(double)+4) return Steinberg::kResultFalse;
  int bypass = 0;
  std::memcpy(&bypass,bytes.data()+n-4,4);
  if (bypass != 0 && bypass != 1) return Steinberg::kResultFalse;
  std::array<double,ParamCount> values{};
  for (int i=0;i<ParamCount;++i) values[i]=specs[i].initial;
  std::memcpy(values.data(),bytes.data(),n-4);
  for (double x : values) if (!std::isfinite(x)) return Steinberg::kResultFalse;
  for (int i=0;i<ParamCount;++i) GetParam(i)->Set(values[i]);
  SetBypassed(bypass!=0);
  UpdateParams(this,bypass);
  OnRestoreState();
  return Steinberg::kResultOk;
}
#endif

void OtherworldChoir::OnReset() {
  choir_.prepare(GetSampleRate(), readParams());
  stride_ = std::max(1, int(GetSampleRate() / 8000.));
  fall_ = float(std::exp(-1. / (.25 * GetSampleRate())));
  peakL_ = peakR_ = 0;
  column_ = skip_ = 0;
  for (auto& x : display_.mid) x.store(0);
  for (auto& x : display_.side) x.store(0);
  display_.notes = 0;
  display_.left = display_.right = 0.f;
  display_.sweep = cursor_ = 0;
  for (auto& x:display_.audio) x.store(0);
  display_.sampleRate = float(GetSampleRate());
  SetTailSize(static_cast<int>(GetSampleRate() * Choir::tailSeconds));
  count_ = 0;
  overflow_ = false;
}

void OtherworldChoir::ProcessMidiMsg(const IMidiMsg& msg) {
  switch (msg.StatusMsg()) {
    case IMidiMsg::kControlChange:
      switch (msg.mData1) {
#if defined(CLAP_API)
        case IMidiMsg::kModWheel:
#endif
        case 64: case 120: case 121: case 123: break;
        default: return;
      }
      [[fallthrough]];
    case IMidiMsg::kNoteOn: case IMidiMsg::kNoteOff: case IMidiMsg::kPitchWheel:
      if (count_ == events_.size()) overflow_ = true;
      else { events_[count_] = {msg, count_}; ++count_; }
      break;
    default: break;
  }
}

void OtherworldChoir::ProcessBlock(sample**, sample** out, int frames) {
  auto params = readParams();
  choir_.setParams(params);
  choir_.transport(GetTempo(),GetPPQPos(),GetTransportIsRunning());
  const int tail = params[Freeze] > .5f ? kTailInfinite : int(GetSampleRate()*Choir::tailSeconds);
  if (GetTailSize()!=tail) SetTailSize(tail);
  const auto due = [frames](const Event& e) { return std::clamp(e.midi.mOffset, 0, frames - 1); };
  if (frames > 0) {
    std::sort(events_.begin(), events_.begin() + count_, [&](const Event& a, const Event& b) {
      return due(a) != due(b) ? due(a) < due(b) : a.order < b.order;
    });
    unsigned next = 0;
#if defined(CLAP_API)
    bool movedWheel = false;
#endif
    for (int i = 0; i < frames; ++i) {
      while (next < count_ && due(events_[next]) == i) {
        const auto& event = events_[next++].midi;
#if defined(CLAP_API)
        // CLAP delivers the wheel as raw MIDI; use the same parameter the editor controls.
        if (event.StatusMsg() == IMidiMsg::kControlChange && event.mData1 == IMidiMsg::kModWheel) {
          auto* vowel = GetParam(Vowel);
          vowel->SetNormalized(event.mData2 / 127.);
          params[Vowel] = static_cast<float>(vowel->Value());
          choir_.setParams(params);
          movedWheel = true;
          continue;
        }
#endif
        choir_.midi(event.mStatus, event.mData1, event.mData2);
      }
      const auto frame = choir_.tick();
      display_.audio[cursor_++ & 1023].store(.5f*(frame.l+frame.r),std::memory_order_relaxed);
      peakL_ = std::max(peakL_ * fall_, std::abs(frame.l));
      peakR_ = std::max(peakR_ * fall_, std::abs(frame.r));
      if (++skip_ >= stride_) {
        skip_ = 0;
        display_.mid[column_].store((frame.l + frame.r) * .5f, std::memory_order_relaxed);
        display_.side[column_].store((frame.l - frame.r) * .5f, std::memory_order_relaxed);
        column_ = (column_ + 1) % display_.mid.size();
      }
      out[0][i] = frame.l;
      out[1][i] = frame.r;
    }
#if defined(CLAP_API)
    if (movedWheel) SendParameterValueFromAPI(Vowel, GetParam(Vowel)->Value(), false);
#endif
    if (peakL_ < 1e-7f) peakL_ = 0;
    if (peakR_ < 1e-7f) peakR_ = 0;
    display_.left.store(peakL_, std::memory_order_relaxed);
    display_.right.store(peakR_, std::memory_order_relaxed);
    display_.notes.store(choir_.activeNotes(), std::memory_order_relaxed);
    display_.phase.store(choir_.chorusPhase(), std::memory_order_relaxed);
    const auto view = choir_.view();
    for (int i=0;i<16;++i) {
      display_.pan[i].store(view.pan[i],std::memory_order_relaxed);
      display_.pitch[i].store(view.pitch[i],std::memory_order_relaxed);
      display_.expression[i].store(view.expression[i],std::memory_order_relaxed);
      display_.vowel[i].store(view.vowel[i],std::memory_order_relaxed);
      if (i<4) display_.layer[i].store(view.level[i],std::memory_order_relaxed);
    }
    display_.cycles.store(view.position,std::memory_order_relaxed);
    display_.tempo.store(view.tempo,std::memory_order_relaxed);
    display_.cursor.store(cursor_,std::memory_order_release);
    display_.sweep.store(column_, std::memory_order_release);
  }
  if (overflow_ || frames <= 0) choir_.panic();
  count_ = 0;
  overflow_ = false;
}
