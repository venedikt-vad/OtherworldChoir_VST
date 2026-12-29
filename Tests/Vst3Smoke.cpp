#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "Parameters.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <objidl.h>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"gdi32.lib")

using namespace Steinberg;
using namespace Steinberg::Vst;
namespace {
void check(bool ok, const char* what) {
  if (!ok) { std::fprintf(stderr, "VST3: %s\n", what); std::exit(1); }
}
template<class T> struct Borrowed : T {
  tresult PLUGIN_API queryInterface(const TUID, void** out) override { *out = nullptr; return kNoInterface; }
  uint32 PLUGIN_API addRef() override { return 1; }
  uint32 PLUGIN_API release() override { return 1; }
};

struct ResizeFrame final : Borrowed<IPlugFrame> {
  ViewRect requested{};
  int calls=0;
  tresult PLUGIN_API resizeView(IPlugView* view,ViewRect* size) override {
    ++calls;
    requested=*size;
    return view->onSize(size);
  }
};

// Optional local snapshots of the plug-in client area, for layout review.
void capture(HWND child, RECT bounds, const wchar_t* name) {
  Gdiplus::GdiplusStartupInput input;
  ULONG_PTR token{};
  check(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok,"PNG initialization failed");
  HDC dc=GetDC(child), copy=CreateCompatibleDC(dc);
  auto bitmap=CreateCompatibleBitmap(dc,bounds.right,bounds.bottom);
  auto previous=SelectObject(copy,bitmap);
  check(BitBlt(copy,0,0,bounds.right,bounds.bottom,dc,0,0,SRCCOPY)!=0,"Client capture failed");
  SelectObject(copy,previous);
  {
    Gdiplus::Bitmap image(bitmap,nullptr);
    const CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    check(image.Save(name,&png,nullptr)==Gdiplus::Ok,"Could not save screenshot");
  }
  DeleteObject(bitmap); DeleteDC(copy); ReleaseDC(child,dc);
  Gdiplus::GdiplusShutdown(token);
}
struct Stream final : Borrowed<IBStream> {
  std::array<char, 4096> bytes{};
  int64 size = 0, pos = 0;
  tresult PLUGIN_API read(void* out, int32 n, int32* count) override {
    if (n < 0) return kInvalidArgument;
    const auto len = static_cast<int32>(std::min<int64>(size - pos, n));
    std::memcpy(out, bytes.data() + pos, len);
    pos += len;
    if (count) *count = len;
    return len == n ? kResultOk : kResultFalse;
  }
  tresult PLUGIN_API write(void* src, int32 n, int32* count) override {
    if (n < 0 || n > static_cast<int64>(bytes.size()) - pos) return kInvalidArgument;
    std::memcpy(bytes.data() + pos, src, n);
    pos += n; size = std::max(pos, size);
    if (count) *count = n;
    return kResultOk;
  }
  tresult PLUGIN_API seek(int64 n, int32 mode, int64* result) override {
    const auto next = mode == kIBSeekCur ? pos + n : mode == kIBSeekEnd ? size + n : n;
    if (next < 0 || next > size) return kInvalidArgument;
    pos = next;
    if (result) *result = pos;
    return kResultOk;
  }
  tresult PLUGIN_API tell(int64* result) override { *result = pos; return kResultOk; }
};
struct Notes final : Borrowed<IEventList> {
  std::array<Event, 3> events{};
  int32 count = 0;
  int32 PLUGIN_API getEventCount() override { return count; }
  tresult PLUGIN_API getEvent(int32 i, Event& event) override {
    if (i < 0 || i >= count) return kInvalidArgument;
    event = events[i]; return kResultOk;
  }
  tresult PLUGIN_API addEvent(Event& event) override {
    if (count == events.size()) return kResultFalse;
    events[count++] = event; return kResultOk;
  }
  void add(bool on, int pitch, int offset) {
    Event event{};
    event.sampleOffset = offset;
    if (on) {
      event.type = Event::kNoteOnEvent;
      event.noteOn = {0, static_cast<int16>(pitch), 0, 1.f, 0, pitch};
    } else {
      event.type = Event::kNoteOffEvent;
      event.noteOff.channel = 0;
      event.noteOff.pitch = static_cast<int16>(pitch);
      event.noteOff.noteId = pitch;
    }
    check(addEvent(event) == kResultOk, "Too many test notes");
  }
};
}

int wmain(int argc, wchar_t** argv) {
  check(argc > 1, "Pass the VST3 module path");
  const bool screens=argc>2 && std::wcscmp(argv[2],L"--screens")==0;
  const bool editor=screens || (argc>2 && std::wcscmp(argv[2],L"--editor")==0);
  std::filesystem::path profile;
  if (editor) {
    profile=std::filesystem::temp_directory_path()/(L"otherworld-editor-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    check(SetEnvironmentVariableW(L"LOCALAPPDATA",profile.c_str())!=0,"Cannot isolate test preset library");
  }
  const auto module = LoadLibraryW(argv[1]);
  check(module != nullptr, "Module could not load");
  const auto init = reinterpret_cast<bool (PLUGIN_API*)()>(GetProcAddress(module, "InitDll"));
  const auto exitDll = reinterpret_cast<bool (PLUGIN_API*)()>(GetProcAddress(module, "ExitDll"));
  const auto getFactory = reinterpret_cast<IPluginFactory* (PLUGIN_API*)()>(GetProcAddress(module, "GetPluginFactory"));
  check(init && exitDll && getFactory && init(), "Module initialization failed");
  auto* factory = getFactory();
  PClassInfo cls{};
  check(factory && factory->getClassInfo(0, &cls) == kResultOk && std::strcmp(cls.name, "OtherworldChoir") == 0,
        "Instrument class missing");
  IComponent* component = nullptr;
  IAudioProcessor* audio = nullptr;
  IEditController* ctrl = nullptr;
  check(factory->createInstance(cls.cid, INLINE_UID_OF(IComponent), reinterpret_cast<void**>(&component)) == kResultOk &&
    component && component->initialize(nullptr) == kResultOk, "Component initialization failed");
  check(component->queryInterface(INLINE_UID_OF(IAudioProcessor), reinterpret_cast<void**>(&audio)) == kResultOk &&
    component->queryInterface(INLINE_UID_OF(IEditController), reinterpret_cast<void**>(&ctrl)) == kResultOk,
    "Missing audio or edit interface");
  IMidiMapping* mapping = nullptr;
  ParamID mapped = kNoParamId;
  check(ctrl->queryInterface(INLINE_UID_OF(IMidiMapping), reinterpret_cast<void**>(&mapping)) == kResultOk && mapping &&
    mapping->getMidiControllerAssignment(0, 0, kCtrlModWheel, mapped) == kResultOk && mapped == otherworld::Vowel,
    "Mod wheel does not map to Vowel Morph");
  mapping->release();
  check(ctrl->setParamNormalized(otherworld::Vowel, .75) == kResultOk, "Vowel cannot be edited");
  ctrl->setParamNormalized(otherworld::Sync,1.);
  Stream state;
  check(component->getState(&state) == kResultOk && state.size > 0, "State save failed");
  ctrl->setParamNormalized(otherworld::Vowel, 0);
  ctrl->setParamNormalized(otherworld::Sync,0.);
  state.pos = 0;
  check(component->setState(&state) == kResultOk && std::abs(ctrl->getParamNormalized(otherworld::Vowel) - .75) < .002 &&
        ctrl->getParamNormalized(otherworld::Sync)>.999,"State did not restore vowel morph and sync");
  auto legacy = state;
  legacy.pos=0;
  legacy.size=16*sizeof(double)+4;
  std::memset(legacy.bytes.data()+legacy.size-4,0,4);
  ctrl->setParamNormalized(otherworld::Singers,1.);
  ctrl->setParamNormalized(otherworld::Vowel,0.);
  check(component->setState(&legacy)==kResultOk && std::abs(ctrl->getParamNormalized(otherworld::Vowel)-.75)<.002 &&
        std::abs(ctrl->getParamNormalized(otherworld::Singers)-.2)<.002,"Legacy state did not restore old parameters and initialize new ones");
  state.pos=0; --state.size;
  check(component->setState(&state)!=kResultOk,"Truncated state accepted");

  SpeakerArrangement stereo = SpeakerArr::kStereo;
  constexpr int block = 1024;
  ProcessSetup setup{kRealtime, kSample32, block, 48000.};
  check(component->getBusCount(kAudio, kInput) == 0 && component->getBusCount(kEvent, kInput) == 1 &&
    audio->setBusArrangements(nullptr, 0, &stereo, 1) == kResultOk &&
    audio->setupProcessing(setup) == kResultOk && component->activateBus(kAudio, kOutput, 0, true) == kResultOk &&
    component->activateBus(kEvent, kInput, 0, true) == kResultOk && component->setActive(true) == kResultOk &&
    audio->setProcessing(true) == kResultOk, "Expected a stereo instrument and MIDI input");
  std::array<float, block> l{}, r{};
  float* channels[] = {l.data(), r.data()};
  AudioBusBuffers bus;
  bus.numChannels = 2;
  bus.channelBuffers32 = channels;
  ProcessData data;
  data.symbolicSampleSize = kSample32;
  data.numSamples = block;
  data.numOutputs = 1;
  data.outputs = &bus;
  Notes notes;
  notes.add(true, 60, 64); notes.add(true, 64, 91); notes.add(true, 67, 128);
  data.inputEvents = &notes;
  check(audio->process(data) == kResultOk && std::all_of(l.begin(), l.begin()+64, [](float x){return x == 0;}) &&
    std::any_of(l.begin()+64, l.end(), [](float x){return std::abs(x) > .0001f;}), "Note offsets or audio output failed");
  data.inputEvents = nullptr;
  for (int i = 0; i < 40; ++i) check(audio->process(data) == kResultOk, "Held chord processing failed");
  check(l != r && std::any_of(l.begin(), l.end(), [](float x){return std::abs(x) > .01f;}), "Held chord is silent or mono");
  notes.count = 0;
  notes.add(false, 60, 0); notes.add(false, 64, 0); notes.add(false, 67, 0);
  data.inputEvents = &notes;
  check(audio->process(data) == kResultOk, "Note-off failed");
  data.inputEvents = nullptr;
  for (int i = 0; i < 375; ++i) check(audio->process(data) == kResultOk, "Release block failed");
  check(std::all_of(l.begin(), l.end(), [](float x){return std::abs(x) < .0001f;}), "Notes did not release");
  check(audio->getLatencySamples() == 0 && audio->getTailSamples() >= 48000, "Unexpected latency or tail report");

  if (editor) {
    HWND parent = CreateWindowExW(0, L"STATIC", L"OtherworldChoir test host", WS_OVERLAPPEDWINDOW,
      0, 0, 960, 760, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    auto* view = ctrl->createView(ViewType::kEditor);
    check(parent && view && view->isPlatformTypeSupported(kPlatformTypeHWND) == kResultOk &&
      view->attached(parent, kPlatformTypeHWND) == kResultOk, "Editor could not attach");
    HWND child = GetWindow(parent, GW_CHILD);
    check(child != nullptr, "Editor window not created");
    RECT bounds{};
    check(GetClientRect(child, &bounds) && bounds.right > 0 &&
          std::abs(double(bounds.bottom)/bounds.right - 706./920.) < .01, "Editor aspect ratio is wrong");
    ShowWindow(parent, SW_SHOWNOACTIVATE);
    const auto pump = [] {
      MSG msg{};
      for (int i = 0; i < 12; ++i) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
          TranslateMessage(&msg);
          DispatchMessageW(&msg);
        }
        Sleep(8);
      }
    };
    pump();
    const auto point = [&](int x, int y) { return MAKELPARAM(x*bounds.right/920, y*bounds.bottom/706); };
    const auto click = [&](int x,int y) {
      SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, point(x,y));
      SendMessageW(child, WM_LBUTTONUP, 0, point(x,y));
      pump();
    };
    const auto checkEnvelopeDrag = [&](otherworld::Param param,int x,int y,int dx,int dy,bool increases) {
      const auto before=ctrl->getParamNormalized(param);
      SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,point(x,y));
      SendMessageW(child,WM_MOUSEMOVE,MK_LBUTTON,point(x+dx,y+dy));
      SendMessageW(child,WM_LBUTTONUP,0,point(x+dx,y+dy));
      const auto after=ctrl->getParamNormalized(param);
      check((increases ? after-before : before-after)>.01,"Envelope graph drag did not edit the expected parameter");
      ctrl->setParamNormalized(param,before);
      pump();
    };
    checkEnvelopeDrag(otherworld::Attack,86,417,20,0,true);
    checkEnvelopeDrag(otherworld::Decay,146,433,16,0,true);
    checkEnvelopeDrag(otherworld::Sustain,146,433,0,16,false);
    checkEnvelopeDrag(otherworld::Release,196,433,-16,0,true);
    const double before = ctrl->getParamNormalized(otherworld::Attack);
    // A grab through the numeric readout must start from the current value,
    // even when the last pointer event was on a different control.
    for (int x : {67,46}) {
      SendMessageW(child, WM_MOUSEMOVE, 0, point(848,665));
      SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, point(x,559));
      SendMessageW(child, WM_MOUSEMOVE, MK_LBUTTON, point(x,561));
      const double nudged = ctrl->getParamNormalized(otherworld::Attack);
      check(nudged<before && before-nudged<.035,"Small downward grab jumped or failed to move");
      SendMessageW(child, WM_MOUSEMOVE, MK_LBUTTON, point(x,559));
      SendMessageW(child, WM_LBUTTONUP, 0, point(x,559));
      check(std::abs(ctrl->getParamNormalized(otherworld::Attack)-before)<.001,"Return drag changed pickup value");
    }
    SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, point(67,550));
    SendMessageW(child, WM_MOUSEMOVE, MK_LBUTTON, point(67,520));
    SendMessageW(child, WM_LBUTTONUP, 0, point(67,520));
    pump();
    check(std::abs(ctrl->getParamNormalized(otherworld::Attack) - before) > .001, "Envelope knob did not respond");
    click(750,40); // Open the browser from the preset name.
    pump(); // Let the popup settle before interacting with it.
    const auto wheel = [&](int delta) {
      POINT cursor{430*bounds.right/920,183*bounds.bottom/706};
      ClientToScreen(child,&cursor);
      SendMessageW(child,WM_MOUSEWHEEL,MAKEWPARAM(0,delta),MAKELPARAM(cursor.x,cursor.y));
      for (int i=0;i<4;++i) pump();
    };
    wheel(-WHEEL_DELTA);
    click(430,183); // The top row after scrolling is Fallen Angels.
    check(std::abs(ctrl->getParamNormalized(otherworld::Bass)-.42)<.01,"Scrolled preset row did not load");
    wheel(WHEEL_DELTA);
    click(430,212); // Dark Monastery; the browser should remain open.
    check(ctrl->getParamNormalized(otherworld::Bass)>.71 && ctrl->getParamNormalized(otherworld::Formant)<.22,
          "Single click in the preset browser did not load Dark Monastery");
    if (screens) capture(child,bounds,L"preset-browser.png");
    SendMessageW(child, WM_LBUTTONDBLCLK, MK_LBUTTON, point(430,241));
    SendMessageW(child, WM_LBUTTONUP, 0, point(430,241));
    pump();
    pump(); // Let the closing animation release the modal hitbox.
    check(std::abs(ctrl->getParamNormalized(otherworld::Bass)-.42)<.01,
          "Double click in the open browser did not load Fallen Angels");
    click(642,40); // The previous-preset arrow must be reachable after closing.
    check(ctrl->getParamNormalized(otherworld::Bass)>.71, "Double click did not close the preset browser");
    click(750,40);
    pump();
    click(430,241); // Load Fallen Angels, then save it to the user library.
    const auto library=profile/L"OtherworldChoir"/L"PresetLibrary.txt";
    const auto dismissName=[&](int x,int y) {
      click(x,y);
      const HWND edit=FindWindowExW(child,nullptr,L"Edit",nullptr);
      check(edit!=nullptr,"Browser did not open the name field");
      SetWindowTextW(edit,L"Discard this name");
      SendMessageW(edit,WM_KILLFOCUS,reinterpret_cast<WPARAM>(parent),0);
      pump();
      check(!FindWindowExW(child,nullptr,L"Edit",nullptr) && !std::filesystem::exists(library),
            "Losing focus did not discard the pending name");
    };
    dismissName(147,299); // New category.
    dismissName(420,523); // Save Current.
    const auto nameEntry=[&](const wchar_t* name) {
      const HWND edit=FindWindowExW(child,nullptr,L"Edit",nullptr);
      check(edit!=nullptr,"Browser did not open the name field");
      SetWindowTextW(edit,name);
      SendMessageW(edit,WM_KEYDOWN,VK_RETURN,0);
      pump();
    };
    click(147,299); // Plus row immediately after User.
    nameEntry(L"Smoke Category");
    click(420,523);
    nameEntry(L"Smoke Preset");
    check(std::filesystem::exists(profile/L"OtherworldChoir"/L"PresetLibrary.txt"),"Save Current did not persist the library");
    click(770,183); // Favorite the new preset in the custom category.
    click(160,241); // Factory.
    SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,point(430,212)); // Drag Dark Monastery above Otherworld.
    SendMessageW(child,WM_MOUSEMOVE,MK_LBUTTON,point(430,175));
    SendMessageW(child,WM_LBUTTONUP,0,point(430,175));
    pump();
    check(std::abs(ctrl->getParamNormalized(otherworld::Bass)-.42)<.01,"Reordering changed the active sound");
    click(430,183);
    check(ctrl->getParamNormalized(otherworld::Bass)>.71,"Factory category did not expose Dark Monastery");
    click(160,212); // Favorites.
    click(430,183); // Saved user preset.
    check(std::abs(ctrl->getParamNormalized(otherworld::Bass)-.42)<.01,"Saved preset was not available in Favorites");
    if (screens) {
      click(160,241); // Show a factory sound rather than the test fixture.
      click(430,241); // Fallen Angels after reordering.
    }
    click(776,104);
    pump();
    check(std::filesystem::exists(library),"Preset library disappeared after editing");
    if (screens) {
      notes.count=0;
      notes.add(true,55,0);
      data.inputEvents=&notes;
      for (int i=0;i<36;++i) {
        check(audio->process(data)==kResultOk,"Editor audition failed");
        data.inputEvents=nullptr;
      }
      pump();
      capture(child,bounds,L"choir.png");
      click(43,658);
      capture(child,bounds,L"dark-mode.png");
      click(43,658);
    }
    click(159,40);
    if (screens) capture(child,bounds,L"effects.png");
    const auto checkMix = [&](otherworld::Param param, int x, int y, const char* message) {
      const auto oldMix = ctrl->getParamNormalized(param);
      SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, point(x,y));
      SendMessageW(child, WM_MOUSEMOVE, MK_LBUTTON, point(x,y-10));
      SendMessageW(child, WM_LBUTTONUP, 0, point(x,y-10));
      check(ctrl->getParamNormalized(param)>oldMix,message);
    };
    checkMix(otherworld::ChorusMix,114,143,"Chorus header knob did not adjust the wet mix");
    checkMix(otherworld::ReverbMix,109,385,"Reverb header knob did not adjust the wet mix");
    click(474,385);
    check(ctrl->getParamNormalized(otherworld::Freeze)>.9,"Effects page did not enable freeze");
    click(474,385);
    click(251,40);
    if (screens) capture(child,bounds,L"motion.png");
    const auto oldAmount = ctrl->getParamNormalized(otherworld::Amount);
    SendMessageW(child, WM_MOUSEMOVE, 0, point(117,538));
    SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, point(117,538));
    SendMessageW(child, WM_MOUSEMOVE, MK_LBUTTON, point(117,494));
    SendMessageW(child, WM_LBUTTONUP, 0, point(117,494));
    pump();
    std::printf("Motion drag: %.3f -> %.3f\n",oldAmount,ctrl->getParamNormalized(otherworld::Amount));
    check(std::abs(ctrl->getParamNormalized(otherworld::Amount)-oldAmount)>.001,"Motion amount did not respond");
    click(67,40);
    ViewRect smaller(0,0,bounds.right*3/4,bounds.bottom);
    check(view->canResize()==kResultOk && view->checkSizeConstraint(&smaller)==kResultOk &&
          smaller.getHeight()<bounds.bottom &&
          std::abs(double(smaller.getHeight())/smaller.getWidth()-706./920.)<.002,
          "Host resize did not preserve editor aspect ratio");
    check(view->onSize(&smaller)==kResultOk && GetClientRect(child,&bounds) &&
          std::abs(bounds.right-smaller.getWidth())<=1 && std::abs(bounds.bottom-smaller.getHeight())<=1,
          "Editor window did not resize to fit the host request");
    click(159,40);
    click(474,385);
    check(ctrl->getParamNormalized(otherworld::Freeze)>.9,"Controls were not clickable after proportional resize");
    ViewRect reported;
    check(view->getSize(&reported)==kResultOk && reported.getWidth()==bounds.right &&
          reported.getHeight()==bounds.bottom,"Editor reported stale dimensions after a host resize");
    ResizeFrame frame;
    check(view->setFrame(&frame)==kResultOk,"Could not attach the test host frame");
    ViewRect unconstrained(0,0,bounds.right*9/8,bounds.bottom*5/4);
    check(view->onSize(&unconstrained)==kResultOk && frame.calls==1 &&
          std::abs(double(frame.requested.getHeight())/frame.requested.getWidth()-706./920.)<.002,
          "Editor did not ask the host wrapper to match a proportional view");
    check(view->getSize(&reported)==kResultOk && GetClientRect(child,&bounds) &&
          reported.getWidth()==bounds.right && reported.getHeight()==bounds.bottom &&
          std::abs(frame.requested.getWidth()-bounds.right)<=1 && std::abs(frame.requested.getHeight()-bounds.bottom)<=1,
          "Host wrapper, reported dimensions, and editor view disagree after correction");
    view->setFrame(nullptr);
    const auto detach = [&] {
      check(view->removed() == kResultOk, "Editor could not detach");
      view->release();
    };
    const auto reopen = [&] {
      detach();
      view=ctrl->createView(ViewType::kEditor);
      check(view && view->attached(parent,kPlatformTypeHWND)==kResultOk,"Editor could not reopen");
      child=GetWindow(parent,GW_CHILD);
      check(child && GetClientRect(child,&bounds),"Reopened editor has no client area");
      pump();
    };
    const auto backgroundIsDark = [&] {
      const HDC dc=GetDC(child);
      const auto color=GetPixel(dc,8*bounds.right/920,200*bounds.bottom/706);
      ReleaseDC(child,dc);
      check(color!=CLR_INVALID,"Could not sample the editor background");
      return GetRValue(color)<128;
    };
    check(!backgroundIsDark(),"Editor should default to light mode");
    const auto output=ctrl->getParamNormalized(otherworld::Level);
    click(43,658);
    check(backgroundIsDark(),"Theme button did not switch to dark mode");
    click(251,40);
    check(backgroundIsDark(),"Changing tabs restored a light backdrop");
    reopen();
    check(backgroundIsDark(),"Reopened editor did not restore dark mode");
    click(43,658);
    check(!backgroundIsDark(),"Theme button did not switch back to light mode");
    reopen();
    check(!backgroundIsDark(),"Reopened editor did not restore light mode");
    check(ctrl->getParamNormalized(otherworld::Level)==output,"Theme button changed the output level");
    detach();
    std::filesystem::remove_all(profile);
    DestroyWindow(parent);
  }
  audio->setProcessing(false);
  component->setActive(false);
  ctrl->release(); audio->release();
  component->terminate(); component->release();
  factory->release();
  exitDll();
  FreeLibrary(module);
}
