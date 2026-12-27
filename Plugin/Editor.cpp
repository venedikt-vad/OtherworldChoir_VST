#include "OtherworldChoir.h"
#include "Editor.h"
#include "Presets.h"

#if IPLUG_EDITOR
#include "IControls.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>

namespace {
using namespace iplug::igraphics;
using namespace otherworld;
using Display = OtherworldChoir::Display;
namespace fs = std::filesystem;
const IColor bg{255,13,16,28}, panel{255,23,28,45}, rim{255,49,57,80};
const IColor ink{255,245,248,255}, muted{255,200,211,232}, face{255,34,42,64};
const IColor mint{255,118,225,201}, violet{255,191,162,255}, blue{255,137,188,255};
const IColor accents[]{mint,violet,blue};
constexpr const char* pages[]{"CHOIR","EFFECTS","MOTION"};
constexpr char bold[] = "ChoirTitle";
constexpr float tau = 6.2831853f;

void text(IGraphics& g, const char* value, IRECT box, float size, IColor color,
          EAlign align = EAlign::Near, const char* font = DEFAULT_FONT) {
  g.DrawText(IText(size<15 ? size+4 : size+2,color,font,align),value,box);
}

void atmosphere(IGraphics& g, IRECT bounds, float t) {
  g.FillRect({255,4,6,15},bounds);
  t*=2.25f;
  const auto glow=[&](float x,float y,float radius,IColor color) {
    auto edge=color;
    edge.A=0;
    g.PathCircle(x,y,radius);
    g.PathFill(IPattern::CreateRadialGradient(x,y,radius,{{color,0.f},{edge,1.f}}));
  };
  glow(196+170*std::sin(t*.132f),155+144*std::sin(t*.103f),407,{74,32,162,153});
  glow(721+155*std::sin(t*.094f),245+206*std::cos(t*.115f),459,{86,141,74,217});
  glow(411+304*std::sin(t*.081f),613+123*std::sin(t*.148f),378,{80,48,105,209});
}

void sectionSurface(IGraphics& g, IRECT r) {
  constexpr float radius=8;
  g.FillRoundRect({44,4,7,21},{r.L,r.T+3,r.R,r.B+3},radius);
  g.PathRoundRect(r,radius);
  g.PathFill(IPattern::CreateLinearGradient(r.L,r.T,r.L+r.W()*.2f,r.B,
    {{{212,30,37,59},0.f},{{235,17,21,39},1.f}}));
}

void sectionTitle(IGraphics& g, IRECT r, const char* name, IColor c=ink) {
  text(g,name,{r.L+16,r.T+5,r.R-10,r.T+37},13,c,EAlign::Near,bold);
}

void section(IGraphics& g, IRECT r, const char* name) {
  sectionSurface(g,r);
  sectionTitle(g,r,name);
}

void grid(IGraphics& g, IRECT r) {
  g.FillRoundRect({209,9,14,30},r,5);
  for (int i=1;i<4;++i) {
    const float x = r.L+i*r.W()/4, y = r.T+i*r.H()/4;
    g.DrawLine(panel,x,r.T+4,x,r.B-4);
    g.DrawLine(panel,r.L+4,y,r.R-4,y);
  }
}

template<class F>
void trace(IGraphics& g, IColor color, float start, float end, F y, float base=0) {
  float prev = y(0.f);
  const int steps = int(end-start);
  for (int i=1;i<=steps;++i) {
    const float x = start+i, next = y(float(i)/steps);
    if (base > 0) {
      auto shade = color; shade.A = 40;
      g.DrawLine(shade,x,base,x,next);
    }
    g.DrawLine(color,x-1,prev,x,next,nullptr,1.5f);
    prev = next;
  }
}

void envelope(IGraphics& g, const Params& p) {
  grid(g,{38,406,314,497});
  const float scale = 158.f/(p[Attack]+p[Decay]+p[Release]);
  const float x[]{48,64+p[Attack]*scale,80+(p[Attack]+p[Decay])*scale,288-p[Release]*scale,304};
  const float s = p[Sustain]*.01f, level[]{0,1,s,s,0};
  const char* names[]{"A","D","S","R"};
  auto y = [](float value) { return 475.f-58.f*Choir::envelopeGain(value); };
  for (int i=0;i<4;++i) {
    const float a = std::round(x[i]), b = std::round(x[i+1]);
    g.DrawLine(rim,a,414,a,476);
    trace(g,mint,a,b,[&](float t) { return y(std::lerp(level[i],level[i+1],t)); },475);
    text(g,names[i],{a,477,b,495},10,muted,EAlign::Center);
  }
  for (int i=1;i<4;++i) {
    g.FillCircle(bg,x[i],y(level[i]),4);
    g.DrawCircle(mint,x[i],y(level[i]),3,nullptr,1.6f);
  }
}

void choirPage(IGraphics& g, const Params& p, const Display& d) {
  section(g,{24,122,328,348},"VOWEL MORPH");
  section(g,{344,122,896,348},"SINGERS");
  section(g,{24,364,328,609},"ENVELOPE");
  section(g,{344,364,896,609},"OCTAVE LAYERS");
  grid(g,{38,163,314,253});
  const bool live = d.notes.load()>0;
  const float vowel = live ? d.vowel[0].load() : p[Vowel];
  const int a = vowel < 1 ? 0 : 1;
  const float scale = std::pow(1.34f,-p[Formant]*.01f);
  trace(g,mint,48,304,[&](float t) {
    const float hz = 5500*t*scale;
    return 246.f-68.f*std::lerp(Choir::resonance(a,hz),Choir::resonance(a+1,hz),vowel-a);
  },246);
  text(g,"FORMANTS",{218,168,305,186},10,muted,EAlign::Far);
  const char* vowels[]{"AAH","OOH","EEH"};
  for (int i=0;i<3;++i) text(g,vowels[i],{37+113.f*i,302,89+113.f*i,330},12,mint,EAlign::Center,bold);
  g.FillCircle(blue,63+113*vowel,265,3);
  grid(g,{360,162,880,236});
  text(g,"L",{370,178,397,218},11,muted);
  text(g,"R",{840,178,870,218},11,muted,EAlign::Far);
  text(g,"PAN   /   PITCH",{714,129,876,157},10,muted,EAlign::Far);
  for (int i=0;i<int(p[Singers]);++i) {
    const float pan = live ? d.pan[i].load() : (i==0 ? 0.f : (i%2 ? -1.f : 1.f)*(1-.117f*((i-1)/2))*p[Width]*.01f);
    const float pitch = live ? d.pitch[i].load() : std::sin(i*2.4f)*p[Ensemble]*.0001f;
    const float x = 620+225*pan, y = 199-std::clamp(1300*pitch,-26.f,26.f);
    const float r = live ? 2.5f+3*d.expression[i].load() : 3.5f;
    auto c = accents[i%3]; c.A = 32;
    g.FillCircle(c,x,y,2*r); c.A = live ? 245 : 145;
    g.FillCircle(c,x,y,r);
  }
  envelope(g,p);
  const char* layers[]{"+12    Heaven","    0    Main"," -12    Bass"," -24    Abyss"};
  for (int i=0;i<4;++i) {
    const float y = 430+i*46.f;
    const auto color = i<2 ? mint : violet;
    text(g,layers[i],{366,y-17,459,y+17},13,ink);
    char value[20]; std::snprintf(value,sizeof(value),"%.0f %%",p[Heaven-i]);
    text(g,value,{814,y-17,872,y+17},12,color,EAlign::Far);
    const float peak = d.layer[3-i].load();
    g.FillRoundRect(face,{471,y+15,805,y+18},1);
    if (peak>.001f) g.FillRoundRect(color,{471,y+15,471+334*std::tanh(peak*6),y+18},1);
  }
}

void spectrum(IGraphics& g, const Params& p, const Display& d) {
  grid(g,{589,162,880,236});
  // Window the last 1024 output samples, evaluating just the displayed bands.
  const auto cursor = d.cursor.load(std::memory_order_acquire);
  float samples[1024];
  for (int i=0;i<1024;++i)
    samples[i] = d.audio[(cursor+i)&1023].load(std::memory_order_relaxed)*(.5f-.5f*std::cos(tau*i/1024));
  const float fs = d.sampleRate.load();
  const auto hz = [](float t) { return 40.f*std::pow(500.f,t); };
  for (int i=0;i<68;++i) {
    const float freq = hz(i/67.f);
    if (freq >= fs*.5f) break;
    const double c = 2*std::cos(double(tau)*freq/fs);
    double a=0,b=0;
    for (float value : samples) { const double y = value+c*a-b; b=a; a=y; }
    const float db = 10.f*std::log10(float(std::max(1.e-10,(a*a+b*b-c*a*b)/65536)));
    g.DrawLine(mint,600+4.f*i,229,600+4.f*i,229-std::clamp((db+85)*.62f,0.f,58.f),nullptr,2);
  }
  trace(g,blue,600,868,[&](float t) {
    const float f=hz(t), x=f/p[Cutoff], k=1.4142f-p[Resonance]*.012f;
    const float gain = 1.f/std::sqrt((1-x*x)*(1-x*x)+k*k*x*x);
    const float dark = p[Darkness]*.01f;
    const float shelf = std::lerp(1.f,1.3f/std::sqrt(1+f*f/(660*660)),dark);
    return 185.f-std::clamp(20.f*std::log10(gain*shelf),-43.f,15.f);
  });
}

void effectsPage(IGraphics& g, const Params& p, const Display& d) {
  section(g,{24,122,558,348},"CHORUS");
  section(g,{574,122,896,348},"CHARACTER");
  sectionSurface(g,{24,364,896,609});
  sectionTitle(g,{24,364,558,609},"REVERB",blue);
  sectionTitle(g,{574,364,896,609},"SHIMMER",violet);
  text(g,"OUTPUT  /  FILTER",{719,130,878,156},10,muted,EAlign::Far);
  spectrum(g,p,d);
  grid(g,{40,162,542,236});
  for (int i=0;i<int(p[ChorusVoices]);++i) {
    const float phase = d.phase.load()+.381966f*i;
    auto color = accents[(i+1)%3]; color.A = int(80+1.7f*p[ChorusMix]);
    const auto lfo = [&](float t) { return 193+12*(i+.5f)/p[ChorusVoices] - 1.3f*p[ChorusDepth]*std::sin(tau*(phase+t*p[ChorusRate]*2)); };
    trace(g,color,52,530,lfo);
    color.A=255; g.FillCircle(color,52,lfo(0),3);
  }
  grid(g,{40,406,542,497});
  const float start=50+p[PreDelay]*.19f;
  g.DrawLine(rim,start,413,start,490);
  const float decay = p[Freeze]>.5f ? 0 : 6.90775f/std::max(.3f,p[ReverbDecay]);
  for (int i=0;i<128;++i) {
    const float t = i/127.f, x = std::lerp(start,531.f,t);
    const float diffuse = .55f + p[Diffusion]*.0045f;
    const float early = i<15 ? .45f+.55f*std::abs(std::sin(i*(.25f+p[Size]*.032f))) : 1.f;
    const float h = (19+.19f*p[ReverbMix])*std::exp(-decay*t*5)*early*(diffuse+(1-diffuse)*std::sin(71.f*i));
    const float high = h*std::exp(-t*(100-p[ReverbTone])*.12f*(1-p[Freeze]));
    g.DrawLine(blue,x,451-h,x,451+h,nullptr,1.6f);
    g.DrawLine(mint,x,451-high*.7f,x,451+high*.7f,nullptr,1.6f);
  }
  grid(g,{590,406,880,497});
  const int mode = int(p[ShiftMode]);
  for (int j=0;j<(mode==3 ? 2 : 1);++j) {
    const float shift = (j || mode==1 ? -12.f : mode==2 ? 7.f : 12.f)+p[ShiftPitch];
    for (int i=0;i<9;++i) {
      auto c = j ? blue : violet;
      c.A = int(52 + 2*p[Shimmer]*std::pow(.55f+.005f*p[ShiftFeedback],i));
      const float x=612+i*30.f, y=451-shift*i*.17f;
      g.FillRoundRect(c,{x-9,y-2,x+9,y+2},2);
    }
  }
}

void motionPage(IGraphics& g, const Params& p, const Display& d) {
  section(g,{24,122,896,609},"VOWEL MOTION");
  const float phase = d.cycles.load();
  const int sync = int(p[Sync]);
  char status[100];
  std::snprintf(status,sizeof(status),"%.1f BPM     /     %.3f Hz",d.tempo.load(),sync ? d.tempo.load()/(60*beats[sync]) : p[Rate]);
  text(g,status,{560,130,873,156},12,muted,EAlign::Far);
  grid(g,{112,176,874,410});
  const char* labels[]{"EEH","OOH","AAH"};
  for (int i=0;i<3;++i) text(g,labels[i],{44,178+i*101.f,95,206+i*101.f},13,mint,EAlign::Center,bold);
  for (int i=2;i>=0;--i) {
    auto c = accents[i];
    if (i) c.A = 95;
    const float offset = (i==0 ? 0.f : i==1 ? .005f : -.005f)*p[Individuality];
    auto y = [&](float x) {
      const auto wave = Choir::motion(phase+offset+2*x-.5,int(p[Shape]));
      return 394.f-101*Choir::morph(p[Vowel],p[Amount],wave);
    };
    trace(g,c,124,860,y);
    g.FillCircle(c,308,y(.25f),i ? 3 : 5);
  }
  g.DrawLine(mint,308,182,308,404);
  if (d.notes.load()) for (int i=0;i<int(p[Singers]);++i)
    g.FillCircle(violet,308+d.pan[i].load()*12,394-101*d.vowel[i].load(),3);
  text(g,"BASE VOWEL",{46,439,185,472},12,muted);
  text(g,"AAH",{161,439,207,472},12,mint);
  text(g,"EEH",{830,439,870,472},12,mint);
  text(g,"SHAPE",{443,493,624,517},11,muted,EAlign::Center);
  text(g,"TEMPO SYNC",{652,493,835,517},11,muted,EAlign::Center);
  text(g,sync ? "Rate follows host tempo" : "Free rate",{652,562,835,590},11,blue,EAlign::Center);
}

void footer(IGraphics& g, const Display& d) {
  section(g,{24,623,896,694},"OUTPUT");
  char count[32]; std::snprintf(count,sizeof(count),"%d / 16 notes",d.notes.load());
  text(g,count,{42,657,142,683},11,muted);
  const unsigned start = d.sweep.load(std::memory_order_acquire);
  for (int i=0;i<2;++i) {
    const auto& signal = i ? d.side : d.mid;
    trace(g,i ? violet : mint,155,514,[&](float t) {
      const auto j=(start+unsigned(t*159))%160;
      return 658.f-25.f*std::tanh(7.f*signal[j].load(std::memory_order_relaxed));
    });
    const float peak=i ? d.right.load() : d.left.load();
    const float range=std::clamp(1.f+std::log10(std::max(.001f,peak))/3.f,0.f,1.f);
    const float y=647+i*17.f;
    text(g,i ? "R" : "L",{544,y-5,563,y+10},11,muted);
    g.FillRoundRect(face,{564,y,786,y+6},2);
    if (range>.01f) g.FillRoundRect(range>.95f ? violet : mint,{564,y,564+222*range,y+6},2);
  }
}

struct EditorState {
  int page=0, index=0;
  std::string name;
  Params saved=defaults();
};
using State = std::shared_ptr<EditorState>;
OtherworldChoir& plugin(IControl* c) { return *static_cast<OtherworldChoir*>(c->GetDelegate()); }

class PanelArt final : public IControl {
  using Clock=std::chrono::steady_clock;
  const Clock::time_point start=Clock::now();
  Clock::time_point nextFrame=start;
  State state;
  Params last{};
  unsigned cursor = 0;
public:
  PanelArt(IRECT r,State s) : IControl(r),state(s) { SetIgnoreMouse(true); }
  bool IsDirty() override {
    auto& p=plugin(this);
    const auto& d=p.display();
    return IControl::IsDirty() || Clock::now()>=nextFrame || p.readParams()!=last || d.cursor.load()!=cursor;
  }
  void Draw(IGraphics& g) override {
    const auto& d=plugin(this).display();
    cursor=d.cursor.load(); last=plugin(this).readParams();
    const auto now=Clock::now();
    nextFrame=now+std::chrono::milliseconds(30);
    atmosphere(g,mRECT,std::chrono::duration<float>(now-start).count());
    g.DrawCircle(mint,50,40,21);
    g.DrawEllipse(violet,50,40,25,8,-32);
    g.FillCircle(ink,64,26,2.75f); g.FillCircle(mint,50,40,3);
    text(g,"OtherworldChoir",{87,12,428,50},31,ink,EAlign::Near,bold);
    if (last[Freeze]>.5f) text(g,"ROOM FROZEN",{630,78,895,107},11,blue,EAlign::Far);
    if (state->page==0) choirPage(g,last,d);
    if (state->page==1) effectsPage(g,last,d);
    if (state->page==2) motionPage(g,last,d);
    footer(g,d);
  }
};

class CreatorInfo final : public IControl {
  const IRECT credit{89,48,205,69}, card{230,248,690,452};
  const IRECT link{416,346,504,374}, close{644,258,680,294};
  bool open=false;
public:
  CreatorInfo(IRECT bounds) : IControl(bounds) {}
  bool IsHit(float x,float y) const override { return open || credit.Contains(x,y); }
  void Draw(IGraphics& g) override {
    text(g,"created by VVAD",credit,10,GetMouseIsOver() && !open ? ink : mint);
    if (!open) return;
    g.FillRect(IColor{180,7,9,18},mRECT);
    g.FillRoundRect(panel,card,12);
    g.DrawRoundRect(rim,card,12);
    g.DrawLine(muted,656,270,668,282,nullptr,1.5f);
    g.DrawLine(muted,656,282,668,270,nullptr,1.5f);
    text(g,"OtherworldChoir",{270,266,650,302},21,mint,EAlign::Center,bold);
    text(g,"Created by: Kozlov Venedikt Vadimovich",{244,308,676,342},15,ink,EAlign::Center);
    text(g,"v-vad.ru",link,13,blue,EAlign::Center);
    g.DrawLine(blue,430,371,490,371);
    text(g,"Build date: " __DATE__,{250,392,670,424},11,muted,EAlign::Center);
  }
  void OnMouseDown(float x,float y,const IMouseMod& mod) override {
    if (!mod.L) return;
    if (!open) open=true;
    else if (link.Contains(x,y)) GetUI()->OpenURL("https://v-vad.ru/");
    else if (close.Contains(x,y) || !card.Contains(x,y)) open=false;
    SetDirty(false);
  }
};

class Navigation final : public IControl {
  State state;
  int action;
  IPopupMenu menu;
  void factory(int index) {
    state->index=(index+int(patches.size()))%int(patches.size());
    const auto& preset=patches[state->index];
    plugin(this).apply(preset.p);
    state->name=preset.name;
    state->saved=plugin(this).readParams();
  }
  void file(bool save) {
    WDL_String filename,path;
    GetUI()->PromptForFile(filename,path,save ? EFileAction::Save : EFileAction::Open,"owc");
    if (!filename.GetLength()) return;
    auto f=fs::u8path(filename.Get());
    if (!f.has_extension()) f.replace_extension("owc");
    auto values=plugin(this).readParams();
    bool ok=false;
    if (save) {
      std::ofstream stream(f);
      stream.imbue(std::locale::classic());
      stream << "OtherworldChoir-2\n" << std::setprecision(9);
      for (auto x : values) stream << x << '\n';
      stream.close(); ok=bool(stream);
    } else {
      std::ifstream stream(f);
      stream.imbue(std::locale::classic());
      std::string header;
      ok=bool(stream>>header) && header=="OtherworldChoir-2";
      for (int i=0;i<ParamCount && ok;++i)
        ok=bool(stream>>values[i]) && std::isfinite(values[i]) && values[i]>=float(specs[i].min) && values[i]<=float(specs[i].max);
      if (ok) plugin(this).apply(values);
    }
    if (ok) {
      auto name=f.stem().u8string();
      state->name.assign(reinterpret_cast<const char*>(name.data()),name.size());
      state->saved=plugin(this).readParams();
    } else GetUI()->ShowMessageBox(save ? "Could not save this preset." : "Invalid or unreadable preset.","OtherworldChoir",EMsgBoxType::kMB_OK);
  }
public:
  Navigation(IRECT r,State s,int a) : IControl(r),state(s),action(a) {}
  void Draw(IGraphics& g) override {
    const bool active=action==state->page;
    const auto color=active ? accents[action] : ink;
    g.FillRoundRect(GetMouseIsOver() || active ? face : IColor{167,27,33,56},mRECT,5);
    g.DrawRoundRect(active ? color : IColor{40,206,224,255},mRECT,5);
    const char* label=action<3 ? pages[action] : action==3 ? "<" : action==5 ? ">" : "SAVE";
    std::string current;
    if (action==4) {
      const auto values=plugin(this).readParams();
      current=state->name.empty() ? "Custom" : state->name + (state->saved==values ? "" : " *");
      for (const auto& patch : patches) if (patch.p==values) current=patch.name;
      label=current.c_str();
      g.PathClipRegion(mRECT.GetPadded(-3));
    }
    text(g,label,mRECT,action==4 ? 14 : 12,color,EAlign::Center,bold);
    if (action==4) g.PathClipRegion();
  }
  void OnMouseDown(float,float,const IMouseMod& mod) override {
    if (!mod.L) return;
    if (action<3) {
      state->page=action;
      for (int j=0;j<3;++j) GetUI()->ForControlInGroup(pages[j],[&](IControl* c){ c->Hide(j!=action); });
    } else if (action==4) {
      menu.Clear();
      using Item=IPopupMenu::Item;
      for (int i=0;i<int(patches.size());++i) menu.AddItem(new Item(patches[i].name,Item::kNoFlags,i));
      menu.AddItem(new Item("Open saved preset...",Item::kNoFlags,100));
      GetUI()->CreatePopupMenu(*this,menu,mRECT);
    } else if (action==6) file(true);
    else factory(state->index+(action==3 ? -1 : 1));
    GetUI()->SetAllControlsDirty();
  }
  void OnPopupMenuSelection(IPopupMenu* selected,int) override {
    const auto* item=selected ? selected->GetChosenItem() : nullptr;
    if (!item) return;
    if (item->GetTag()==100) file(false); else factory(item->GetTag());
    GetUI()->SetAllControlsDirty();
  }
};

IVStyle style(IColor accent) {
  return DEFAULT_STYLE.WithColor(kBG,COLOR_TRANSPARENT).WithColor(kFG,face)
    .WithColor(kPR,accent).WithColor(kFR,rim).WithColor(kX1,accent).WithRoundness(.24f)
    .WithColor(kHL,IColor{32,233,237,255}).WithDrawShadows(false)
    .WithLabelText(IText(16,muted)).WithValueText(IText(16,ink).WithTEColors(panel,ink));
}

class ChoirKnob final : public IVKnobControl {
  float previousY = 0;
  const float pointerScale;
public:
  ChoirKnob(IRECT bounds, Param param, const char* name, IColor accent, bool compact=false)
    : IVKnobControl(bounds,param,name,style(accent).WithShowLabel(!compact).WithShowValue(!compact)),
      pointerScale(compact ? .55f : 1.f) {
    mHideCursorOnDrag=false;
  }
  void DrawPointer(IGraphics& g,float angle,float cx,float cy,float radius) override {
    const float a=angle*tau/360.f;
    const float dx=std::sin(a), dy=-std::cos(a);
    const float x=cx+dx*(radius+3*pointerScale), y=cy+dy*(radius+3*pointerScale);
    const float x0=cx+dx*(radius-3*pointerScale), y0=cy+dy*(radius-3*pointerScale);
    g.DrawLine(bg,x0,y0,x,y,nullptr,5*pointerScale);
    g.FillCircle(bg,x,y,4*pointerScale);
    g.DrawLine(ink,x0,y0,x,y,nullptr,2.6f*pointerScale);
    g.FillCircle(ink,x,y,2.7f*pointerScale);
  }
  void OnMouseDown(float x,float y,const IMouseMod& mod) override {
    // The readout is part of the drag surface. IVKnobControl normally routes
    // clicks there to text entry, leaving the drag accumulator uninitialized.
    previousY=y;
    IKnobControlBase::OnMouseDown(x,y,mod);
    SetDirty(false);
  }
  void OnMouseDrag(float x,float y,float,float,const IMouseMod& mod) override {
    if (!mMouseDown || !mod.L) return;
    const float delta=y-previousY;
    previousY=y;
    if (delta!=0) IKnobControlBase::OnMouseDrag(x,y,0,delta,mod);
  }
};
}

void LayoutChoirEditor(iplug::igraphics::IGraphics& g) {
  if (g.NControls()) return;
  if (!g.LoadFont(DEFAULT_FONT,"Segoe UI",ETextStyle::Normal)) g.LoadFont(DEFAULT_FONT,"Arial",ETextStyle::Normal);
  if (!g.LoadFont(bold,"Segoe UI",ETextStyle::Bold)) g.LoadFont(bold,"Arial",ETextStyle::Bold);
  g.EnableMouseOver(true);
  auto state=std::make_shared<EditorState>();
  g.AttachControl(new PanelArt(g.GetBounds(),state));
  for (int i=0;i<3;++i) g.AttachControl(new Navigation({24+i*133.f,76,149+i*133.f,108},state,i));
  g.AttachControl(new Navigation({440,21,480,59},state,3));
  g.AttachControl(new Navigation({486,21,754,59},state,4));
  g.AttachControl(new Navigation({760,21,800,59},state,5));
  g.AttachControl(new Navigation({812,21,896,59},state,6));
  g.AttachControl(new ChoirKnob({812,626,885,692},Level,"Output",mint));
  int page=0;
  const auto add=[&](IControl* c) { g.AttachControl(c,-1,pages[page]); c->Hide(page!=0); };
  const auto slider=[&](IRECT r,Param param,IColor c) {
    add(new IVSliderControl(r,param,"",style(c).WithShowLabel(false).WithShowValue(false).WithColor(kFG,c),false,
                            EDirection::Horizontal,1.,7,3,true));
  };
  struct Entry { Param param; const char* name; };
  const auto row=[&](float start,float end,float y,IColor c,std::initializer_list<Entry> items) {
    const float width=(end-start)/items.size();
    for (const auto& item : items) {
      add(new ChoirKnob({start+2,y,start+width-2,y+91},item.param,item.name,c));
      start+=width;
    }
  };
  slider({56,270,296,303},Vowel,mint);
  for (int i=0;i<4;++i) slider({464,416+i*46.f,812,444+i*46.f},Param(Heaven-i),i<2 ? mint : violet);
  row(352,888,246,mint,{{Singers,"Singers"},{Ensemble,"Ensemble"},{Humanize,"Humanize"},{Drift,"Drift"},
      {Vibrato,"Vibrato"},{Formant,"Formant"},{Air,"Air"},{Width,"Width"}});
  row(31,321,505,mint,{{Attack,"Attack"},{Decay,"Decay"},{Sustain,"Sustain"},{Release,"Release"}});
  page=1;
  add(new ChoirKnob({100,129,128,157},ChorusMix,"",violet,true));
  row(31,551,246,violet,{{ChorusVoices,"Voices"},{ChorusRate,"Rate"},{ChorusDepth,"Depth"},
      {ChorusFeedback,"Feedback"},{Spread,"Spread"}});
  row(580,890,246,blue,{{Cutoff,"Cutoff"},{Resonance,"Resonance"},{Warmth,"Warmth"},{Darkness,"Darkness"}});
  add(new ChoirKnob({95,371,123,399},ReverbMix,"",blue,true));
  row(29,553,505,blue,{{Size,"Size"},{ReverbDecay,"Decay"},{PreDelay,"Pre-delay"},
      {Diffusion,"Diffusion"},{ReverbTone,"Tone"},{LowCut,"Low Cut"},{Modulation,"Modulate"}});
  add(new IVToggleControl({405,370,543,400},Freeze,"",style(blue).WithShowLabel(false),"Freeze","FROZEN"));
  row(580,890,505,violet,{{Shimmer,"Amount"},{ShiftFeedback,"Feedback"},{ShiftPitch,"Pitch trim"},{Damping,"Damping"}});
  add(new IVMenuButtonControl({721,370,880,400},ShiftMode,"",style(violet).WithShowLabel(false)));
  page=2;
  slider({208,438,808,473},Vowel,mint);
  row(60,403,493,blue,{{Amount,"Amount"},{Rate,"Free rate"},{Individuality,"Individuality"}});
  add(new IVMenuButtonControl({443,522,624,559},Shape,"",style(blue).WithShowLabel(false)));
  add(new IVMenuButtonControl({652,522,835,559},Sync,"",style(blue).WithShowLabel(false)));
  g.AttachControl(new CreatorInfo(g.GetBounds()));
}
#endif
