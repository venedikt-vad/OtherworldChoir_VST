#include "OtherworldChoir.h"
#include "Editor.h"
#include "PresetLibrary.h"

#if IPLUG_EDITOR
#include "IControls.h"
#include <commctrl.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string_view>

namespace {
using namespace iplug::igraphics;
using namespace otherworld;
using Display = OtherworldChoir::Display;
namespace fs = std::filesystem;
struct Palette {
  IColor bg, diamond, paper, plot, popupPaper, gridLine, rim;
  IColor ink, muted, accent, accentWash, slateLine, slateInk;
  IColor conceptSlate, progressEdge, knobInner, knobMid, knobOuter;
  IColor scrim;
};
IColor rgb(unsigned hex) { return {255,int(hex>>16),int((hex>>8)&255),int(hex&255)}; }
const Palette light{
  rgb(0xF2F7FF),rgb(0x8899AD),rgb(0xFFFFFF),{156,237,243,251},rgb(0xF7FAFF),rgb(0xE0E6EE),rgb(0xAEB9C6),
  rgb(0x000000),rgb(0x434E5C),rgb(0xB5BDC6),rgb(0xE2E7ED),rgb(0x697582),rgb(0x434E59),
  rgb(0x5B6772),rgb(0x90A0B3),rgb(0xF0F5FD),rgb(0xDDE4EF),rgb(0xB6C2D0),rgb(0x2E3C4D)
};
const Palette dark{
  rgb(0x1C1D1F),rgb(0x353638),rgb(0x292A2C),{210,37,38,40},rgb(0x262729),rgb(0x393A3C),rgb(0x57595C),
  rgb(0xF3F3F2),rgb(0xBBBBBD),rgb(0x4A4B4E),rgb(0x333436),rgb(0xA0A1A4),rgb(0xD9DADC),
  rgb(0xC6C7C9),rgb(0x747679),rgb(0x232426),rgb(0x303133),rgb(0x454649),rgb(0x080809)
};

fs::path userDataFolder() {
  const wchar_t* dir=_wgetenv(L"LOCALAPPDATA");
  if (!dir || !*dir) dir=_wgetenv(L"APPDATA");
  return dir && *dir ? fs::path(dir)/"OtherworldChoir" : fs::path{};
}

struct EditorState {
  int page=0, active=0;
  Params saved=defaults();
  bool darkMode=false;
  std::vector<IVectorBase*> themedButtons;

  EditorState() {
    const auto folder=userDataFolder();
    if (!folder.empty()) {
      std::ifstream input(folder/"Theme.txt");
      std::string mode;
      darkMode=std::getline(input,mode) && mode=="dark";
    }
  }
  const Palette& colors() const { return darkMode ? dark : light; }
  void saveTheme() const {
    const auto folder=userDataFolder();
    if (folder.empty()) return;
    std::error_code ec;
    fs::create_directories(folder,ec);
    if (!ec) {
      std::ofstream output(folder/"Theme.txt");
      output << (darkMode ? "dark\n" : "light\n");
    }
  }
};
using State = std::shared_ptr<EditorState>;
constexpr const char* pages[]{"CHOIR","EFFECTS","MOTION"};
const IRECT tabBounds[]{{24,21,110,59},{116,21,202,59},{208,21,294,59}};
const IRECT vowelPanel{24,122,328,348}, singersPanel{344,122,896,348};
const IRECT envelopePanel{24,364,328,609}, layersPanel{344,364,896,609};
const IRECT chorusPanel{24,122,558,348}, characterPanel{574,122,896,348};
const IRECT motionPanel{24,122,896,609};
const IRECT outputPanel{24,623,896,694};
const IRECT themeBounds{24,639,62,677};
const IRECT previousPreset{622,21,662,59}, presetName{668,21,850,59}, nextPreset{856,21,896,59};
constexpr char bold[] = "ChoirTitle";
constexpr char corbel[] = "ConceptCorbel";
constexpr char valueFont[] = "ConceptValue";
constexpr float tau = 6.2831853f;
constexpr float progressStroke=.85f;
constexpr float logoCenter=PLUG_WIDTH*.5f, logoTop=12.f;
const IRECT logoBounds{logoCenter-118,logoTop,logoCenter+118,logoTop+63};
struct Point { float x, y; };

void diamondMarker(IGraphics& g, IColor color, float x, float y, float tip,
                   Point direction={0.f,-1.f}, const IBlend* blend=nullptr) {
  const float dx=tip*direction.x, dy=tip*direction.y;
  g.PathMoveTo(x+dx,y+dy);
  g.PathLineTo(x-dy,y+dx);
  g.PathLineTo(x-dx,y-dy);
  g.PathLineTo(x+dy,y-dx);
  g.PathClose();
  g.PathFill(color,{},blend);
}

void triangleMarker(IGraphics& g,IColor color,float x,float y,Point direction) {
  const auto [dx,dy]=direction;
  g.FillTriangle(color,x+4*dx,y+4*dy,x-3*dx-5*dy,y-3*dy+5*dx,x-3*dx+5*dy,y-3*dy-5*dx);
}

void text(IGraphics& g, const char* value, IRECT box, float size, IColor color,
          EAlign align = EAlign::Near, const char* font = DEFAULT_FONT) {
  g.DrawText(IText(size<15 ? size+4 : size+2,color,font,align),value,box);
}

void drawLogo(IGraphics& g,const Palette& c,bool hovered) {
  // Three silhouettes from Docs/SVG/Logo.svg, scaled to the header lockup.
  constexpr char title[]="OTHERWORLD CHOIR";
  const IText face(20,light.bg,corbel,EAlign::Center);
  const IRECT wordmark{logoBounds.L,logoTop+43,logoBounds.R,logoBounds.B};
  auto measured=wordmark;
  const float wordmarkLeft=logoCenter-g.MeasureText(face,title,measured)*.5f;
  const auto shape=[&](std::initializer_list<Point> points) {
    const auto x=[](float v) { return logoCenter+(v-165.43f)*.8f; };
    const auto y=[](float v) { return logoTop+(v-16.2f)*.8f; };
    auto i=points.begin();
    g.PathMoveTo(x(i->x),y(i->y));
    for (++i;i!=points.end();++i) g.PathLineTo(x(i->x),y(i->y));
    g.PathClose();
    g.PathFill(light.bg);
  };
  shape({{155.21f,67.6f},{175.65f,67.6f},{175.65f,26.41f},{165.43f,16.2f},{155.21f,26.42f}});
  shape({{178.18f,28.95f},{178.18f,67.6f},{191.13f,67.6f},{191.13f,41.9f}});
  shape({{152.67f,28.96f},{139.73f,41.9f},{139.73f,67.6f},{152.67f,67.6f}});
  g.DrawText(IText(8,hovered ? c.slateInk : c.conceptSlate,corbel,EAlign::Near),"VVAD",
             {wordmarkLeft,wordmark.T-8,wordmarkLeft+30,wordmark.T+2});
  g.DrawText(face,title,wordmark);
}

void backdrop(IGraphics& g, const Palette& c, IRECT bounds) {
  g.FillRect(c.bg,bounds);
  const float x=bounds.MW(), w=bounds.W()*.48f, h=bounds.H()*.5f;
  // Each visible half-diamond is split into two linear gradients, normal to its sloped edges.
  const float sum=w*w+h*h, dx=w*h*h/sum, dy=h*w*w/sum;
  const auto edgeDiamond=[&](float y,float direction) {
    for (float side : {-1.f,1.f}) {
      g.PathMoveTo(x-side,y);
      g.PathLineTo(x+side*w,y);
      g.PathLineTo(x,y+direction*h);
      g.PathLineTo(x-side,y+direction*h);
      g.PathClose();
      g.PathFill(IPattern::CreateLinearGradient(x,y,x+side*dx,y+direction*dy,
        {{c.diamond,0.f},{c.bg,1.f}}));
    }
  };
  edgeDiamond(bounds.T,1.f);
  edgeDiamond(bounds.B,-1.f);
}

void sectionDivider(IGraphics& g, const Palette& c, Point start, Point end) {
  const Point originalStart=start;
  start={std::lerp(originalStart.x,end.x,.25f),std::lerp(originalStart.y,end.y,.25f)};
  end={std::lerp(originalStart.x,end.x,.75f),std::lerp(originalStart.y,end.y,.75f)};
  const float length=std::hypot(end.x-start.x,end.y-start.y);
  const Point along{(end.x-start.x)/length,(end.y-start.y)/length};
  const Point across{-along.y*.35f,along.x*.35f};
  const float taper=std::min(36.f,length*.25f);
  const Point a{start.x+along.x*taper,start.y+along.y*taper};
  const Point b{end.x-along.x*taper,end.y-along.y*taper};
  g.PathMoveTo(start.x,start.y);
  g.PathLineTo(a.x+across.x,a.y+across.y);
  g.PathLineTo(b.x+across.x,b.y+across.y);
  g.PathLineTo(end.x,end.y);
  g.PathLineTo(b.x-across.x,b.y-across.y);
  g.PathLineTo(a.x-across.x,a.y-across.y);
  g.PathClose();
  g.PathFill(c.rim);
}

void sectionTitle(IGraphics& g, const Palette& c, IRECT r, const char* name) {
  text(g,name,{r.L+16,r.T+5,r.R-10,r.T+37},13,c.ink,EAlign::Near,bold);
}

void grid(IGraphics& g, const Palette& c, IRECT r) {
  g.FillRoundRect(c.plot,r,5);
  for (int i=1;i<4;++i) {
    const float x = r.L+i*r.W()/4, y = r.T+i*r.H()/4;
    g.DrawLine(c.gridLine,x,r.T+4,x,r.B-4);
    g.DrawLine(c.gridLine,r.L+4,y,r.R-4,y);
  }
}

template<class F>
void trace(IGraphics& g, IColor color, float start, float end, F y, float base=0, IColor shade=COLOR_TRANSPARENT) {
  float prev = y(0.f);
  const int steps = int(end-start);
  for (int i=1;i<=steps;++i) {
    const float x = start+i, next = y(float(i)/steps);
    if (base > 0) g.DrawLine(shade,x,base,x,next);
    g.DrawLine(color,x-1,prev,x,next,nullptr,1.5f);
    prev = next;
  }
}

void choirPage(IGraphics& g, const Palette& c, const Params& p, const Display& d) {
  sectionTitle(g,c,vowelPanel,"VOWEL MORPH");
  sectionTitle(g,c,singersPanel,"SINGERS");
  sectionTitle(g,c,envelopePanel,"ENVELOPE");
  sectionTitle(g,c,layersPanel,"OCTAVE LAYERS");
  grid(g,c,{38,163,314,253});
  const bool live = d.notes.load()>0;
  const float vowel = live ? d.vowel[0].load() : p[Vowel];
  const int a = vowel < 1 ? 0 : 1;
  const float scale = std::pow(1.34f,-p[Formant]*.01f);
  trace(g,c.ink,48,304,[&](float t) {
    const float hz = 5500*t*scale;
    return 246.f-68.f*std::lerp(Choir::resonance(a,hz),Choir::resonance(a+1,hz),vowel-a);
  },246,c.accent.WithOpacity(.42f));
  text(g,"FORMANTS",{218,168,305,186},10,c.muted,EAlign::Far);
  const char* vowels[]{"AAH","OOH","EEH"};
  for (int i=0;i<3;++i) text(g,vowels[i],{37+113.f*i,302,89+113.f*i,330},12,c.ink,EAlign::Center,bold);
  diamondMarker(g,c.conceptSlate,63+113*vowel,265,4.f);
  grid(g,c,{360,162,880,236});
  text(g,"L",{370,178,397,218},11,c.muted);
  text(g,"R",{840,178,870,218},11,c.muted,EAlign::Far);
  text(g,"PAN   /   PITCH",{714,129,876,157},10,c.muted,EAlign::Far);
  for (int i=0;i<int(p[Singers]);++i) {
    const float pan = live ? d.pan[i].load() : (i==0 ? 0.f : (i%2 ? -1.f : 1.f)*(1-.117f*((i-1)/2))*p[Width]*.01f);
    const float pitch = live ? d.pitch[i].load() : std::sin(i*2.4f)*p[Ensemble]*.0001f;
    const float x = 620+225*pan, y = 199-std::clamp(1300*pitch,-26.f,26.f);
    const float r = live ? 2.5f+3*d.expression[i].load() : 3.5f;
    auto marker = c.conceptSlate; marker.A = 32;
    diamondMarker(g,marker,x,y,2*r); marker.A = live ? 245 : 165;
    diamondMarker(g,marker,x,y,r*1.2f);
  }
  const char* layers[]{"+12    Heaven","    0    Main"," -12    Bass"," -24    Abyss"};
  for (int i=0;i<4;++i) {
    const float y = 430+i*46.f;
    text(g,layers[i],{366,y-17,459,y+17},13,c.ink);
    char value[20]; std::snprintf(value,sizeof(value),"%.0f %%",p[Heaven-i]);
    text(g,value,{814,y-17,872,y+17},12,c.ink,EAlign::Far);
    const float peak = d.layer[3-i].load();
    g.FillRoundRect(c.gridLine,{471,y+15,805,y+18},1);
    if (peak>.001f) g.FillRoundRect(c.slateLine,{471,y+15,471+334*std::tanh(peak*6),y+18},1);
  }
}

void spectrum(IGraphics& g, const Palette& colors, const Params& p, const Display& d) {
  grid(g,colors,{589,162,880,236});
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
    g.DrawLine(colors.ink,600+4.f*i,229,600+4.f*i,229-std::clamp((db+85)*.62f,0.f,58.f),nullptr,2);
  }
  trace(g,colors.slateLine,600,868,[&](float t) {
    const float f=hz(t), x=f/p[Cutoff], k=1.4142f-p[Resonance]*.012f;
    const float gain = 1.f/std::sqrt((1-x*x)*(1-x*x)+k*k*x*x);
    const float dark = p[Darkness]*.01f;
    const float shelf = std::lerp(1.f,1.3f/std::sqrt(1+f*f/(660*660)),dark);
    return 185.f-std::clamp(20.f*std::log10(gain*shelf),-43.f,15.f);
  });
}

void effectsPage(IGraphics& g, const Palette& c, const Params& p, const Display& d) {
  sectionTitle(g,c,chorusPanel,"CHORUS");
  sectionTitle(g,c,characterPanel,"CHARACTER");
  sectionTitle(g,c,{24,364,558,609},"REVERB");
  sectionTitle(g,c,{574,364,896,609},"SHIMMER");
  text(g,"OUTPUT  /  FILTER",{719,130,878,156},10,c.muted,EAlign::Far);
  spectrum(g,c,p,d);
  grid(g,c,{40,162,542,236});
  const IColor traces[]{c.ink,c.slateLine,c.muted};
  for (int i=0;i<int(p[ChorusVoices]);++i) {
    const float phase = d.phase.load()+.381966f*i;
    auto color = traces[(i+1)%3]; color.A = int(80+1.7f*p[ChorusMix]);
    const auto lfo = [&](float t) { return 193+12*(i+.5f)/p[ChorusVoices] - 1.3f*p[ChorusDepth]*std::sin(tau*(phase+t*p[ChorusRate]*2)); };
    trace(g,color,52,530,lfo);
    diamondMarker(g,c.conceptSlate,52,lfo(0),4.f);
  }
  grid(g,c,{40,406,542,497});
  const float start=50+p[PreDelay]*.19f;
  g.DrawLine(c.rim,start,413,start,490);
  const float decay = p[Freeze]>.5f ? 0 : 6.90775f/std::max(.3f,p[ReverbDecay]);
  for (int i=0;i<128;++i) {
    const float t = i/127.f, x = std::lerp(start,531.f,t);
    const float diffuse = .55f + p[Diffusion]*.0045f;
    const float early = i<15 ? .45f+.55f*std::abs(std::sin(i*(.25f+p[Size]*.032f))) : 1.f;
    const float h = (19+.19f*p[ReverbMix])*std::exp(-decay*t*5)*early*(diffuse+(1-diffuse)*std::sin(71.f*i));
    const float high = h*std::exp(-t*(100-p[ReverbTone])*.12f*(1-p[Freeze]));
    g.DrawLine(c.accent,x,451-h,x,451+h,nullptr,1.6f);
    g.DrawLine(c.ink,x,451-high*.7f,x,451+high*.7f,nullptr,1.6f);
  }
  grid(g,c,{590,406,880,497});
  const int mode = int(p[ShiftMode]);
  for (int j=0;j<(mode==3 ? 2 : 1);++j) {
    const float shift = (j || mode==1 ? -12.f : mode==2 ? 7.f : 12.f)+p[ShiftPitch];
    for (int i=0;i<9;++i) {
      auto color = j ? c.slateLine : c.ink;
      color.A = int(52 + 2*p[Shimmer]*std::pow(.55f+.005f*p[ShiftFeedback],i));
      const float x=612+i*30.f, y=451-shift*i*.17f;
      g.FillRoundRect(color,{x-9,y-2,x+9,y+2},2);
    }
  }
}

void motionPage(IGraphics& g, const Palette& c, const Params& p, const Display& d) {
  sectionTitle(g,c,motionPanel,"VOWEL MOTION");
  const float phase = d.cycles.load();
  const int sync = int(p[Sync]);
  char status[100];
  std::snprintf(status,sizeof(status),"%.1f BPM     /     %.3f Hz",d.tempo.load(),sync ? d.tempo.load()/(60*beats[sync]) : p[Rate]);
  text(g,status,{560,130,873,156},12,c.muted,EAlign::Far);
  grid(g,c,{112,176,874,410});
  const char* labels[]{"EEH","OOH","AAH"};
  for (int i=0;i<3;++i) text(g,labels[i],{44,178+i*101.f,95,206+i*101.f},13,c.ink,EAlign::Center,bold);
  g.DrawLine(c.slateLine,308,182,308,404);
  const IColor traces[]{c.ink,c.slateLine,c.muted};
  for (int i=2;i>=0;--i) {
    auto color = traces[i];
    if (i) color.A = 95;
    const float offset = (i==0 ? 0.f : i==1 ? .005f : -.005f)*p[Individuality];
    auto y = [&](float x) {
      const auto wave = Choir::motion(phase+offset+2*x-.5,int(p[Shape]));
      return 394.f-101*Choir::morph(p[Vowel],p[Amount],wave);
    };
    trace(g,color,124,860,y);
    diamondMarker(g,c.conceptSlate.WithOpacity(i ? .55f : 1.f),308,y(.25f),i ? 4.f : 6.f);
  }
  if (d.notes.load()) for (int i=0;i<int(p[Singers]);++i)
    diamondMarker(g,c.slateLine,308+d.pan[i].load()*12,394-101*d.vowel[i].load(),4.f);
  text(g,"BASE VOWEL",{46,439,185,472},12,c.muted);
  text(g,"AAH",{161,439,207,472},12,c.ink);
  text(g,"EEH",{830,439,870,472},12,c.ink);
  text(g,"SHAPE",{443,493,624,517},11,c.muted,EAlign::Center);
  text(g,"TEMPO SYNC",{652,493,835,517},11,c.muted,EAlign::Center);
  text(g,sync ? "Rate follows host tempo" : "Free rate",{652,562,835,590},11,c.slateInk,EAlign::Center);
}

void footer(IGraphics& g, const Palette& c, const Display& d) {
  sectionTitle(g,c,{themeBounds.R+4,outputPanel.T,outputPanel.R,outputPanel.B},"OUTPUT");
  char count[32]; std::snprintf(count,sizeof(count),"%d / 16 notes",d.notes.load());
  text(g,count,{82,657,171,683},11,c.muted);
  const unsigned start = d.sweep.load(std::memory_order_acquire);
  for (int i=0;i<2;++i) {
    const auto& signal = i ? d.side : d.mid;
    trace(g,i ? c.slateLine : c.ink,182,514,[&](float t) {
      const auto j=(start+unsigned(t*159))%160;
      return 658.f-25.f*std::tanh(7.f*signal[j].load(std::memory_order_relaxed));
    });
    const float peak=i ? d.right.load() : d.left.load();
    const float range=std::clamp(1.f+std::log10(std::max(.001f,peak))/3.f,0.f,1.f);
    const float y=647+i*17.f;
    text(g,i ? "R" : "L",{544,y-5,563,y+10},11,c.muted);
    g.FillRoundRect(c.gridLine,{564,y,786,y+6},2);
    if (range>.01f) g.FillRoundRect(range>.95f ? c.ink : c.slateLine,{564,y,564+222*range,y+6},2);
  }
}

OtherworldChoir& plugin(IControl* c) { return *static_cast<OtherworldChoir*>(c->GetDelegate()); }

class PanelArt final : public IControl {
  using Clock=std::chrono::steady_clock;
  Clock::time_point nextFrame=Clock::now();
  State state;
  ILayerPtr backdrops[3];
  bool darkBackdrop=false;
  Params last{};
  unsigned cursor = 0;
  void drawBackdrop(IGraphics& g) {
    if (darkBackdrop!=state->darkMode) {
      for (auto& layer : backdrops) layer.reset();
      darkBackdrop=state->darkMode;
    }
    auto& layer=backdrops[state->page];
    if (!g.CheckLayer(layer)) {
      const auto& c=state->colors();
      g.StartLayer(this,mRECT);
      backdrop(g,c,mRECT);
      if (state->page<2) {
        const float column=state->page==0 ? (vowelPanel.R+singersPanel.L)*.5f : (chorusPanel.R+characterPanel.L)*.5f;
        sectionDivider(g,c,{column,122},{column,348});
        sectionDivider(g,c,{column,364},{column,609});
      }
      layer=g.EndLayer();
    }
    g.DrawLayer(layer);
  }
public:
  PanelArt(IRECT r,State s) : IControl(r),state(s) { SetIgnoreMouse(true); }
  bool IsDirty() override {
    auto& p=plugin(this);
    const auto& d=p.display();
    return IControl::IsDirty() || Clock::now()>=nextFrame || p.readParams()!=last || d.cursor.load()!=cursor;
  }
  void Draw(IGraphics& g) override {
    const auto& c=state->colors();
    const auto& d=plugin(this).display();
    cursor=d.cursor.load(); last=plugin(this).readParams();
    nextFrame=Clock::now()+std::chrono::milliseconds(30);
    drawBackdrop(g);
    for (int i=0;i<2;++i) {
      const float x=(tabBounds[i].R+tabBounds[i+1].L)*.5f;
      g.DrawLine(c.rim,x,28,x,52);
    }
    for (float x : {(previousPreset.R+presetName.L)*.5f,(presetName.R+nextPreset.L)*.5f})
      g.DrawLine(c.rim,x,28,x,52);
    if (last[Freeze]>.5f) text(g,"ROOM FROZEN",{630,78,895,107},11,c.slateInk,EAlign::Far);
    if (state->page==0) choirPage(g,c,last,d);
    if (state->page==1) effectsPage(g,c,last,d);
    if (state->page==2) motionPage(g,c,last,d);
    footer(g,c,d);
  }
};

class EnvelopeGraph final : public IControl {
  static constexpr float timeWidth=158.f, attackX=64.f, decayX=80.f, releaseX=288.f;
  static constexpr float baseY=475.f, gainHeight=58.f;
  enum ValueIndex { AttackValue, DecayValue, SustainValue, ReleaseValue };
  State state;
  const OtherworldChoir* synth=nullptr;
  int grabbed=0, hovered=0;
  Point grabOffset{};

  static float yForLevel(float level) { return baseY-gainHeight*Choir::envelopeGain(level); }
  static std::array<Point,5> points(const Params& p) {
    const float scale=timeWidth/(p[Attack]+p[Decay]+p[Release]);
    const float sustainY=yForLevel(p[Sustain]*.01f);
    return {{{48,baseY},{attackX+p[Attack]*scale,yForLevel(1)},
             {decayX+(p[Attack]+p[Decay])*scale,sustainY},
             {releaseX-p[Release]*scale,sustainY},{304,baseY}}};
  }
  int hitHandle(float x,float y) const {
    if (!synth || !mRECT.Contains(x,y)) return 0;
    const auto shape=points(synth->readParams());
    for (int i=1;i<=3;++i)
      if (std::abs(x-shape[i].x)<=8.f && std::abs(y-shape[i].y)<=8.f) return i;
    return 0;
  }
  void set(int index,double value) {
    const auto* p=GetParam(index);
    SetValueFromUserInput(p->ToNormalized(value),index);
  }
  // Invert the graph's time ratio: fraction = time / (time + other times).
  static double timeAt(double fraction,double other) {
    fraction=std::clamp(fraction,0.,.9999);
    return other*fraction/(1.-fraction);
  }
public:
  explicit EnvelopeGraph(State s) : IControl({38,406,314,497},{Attack,Decay,Sustain,Release}),state(s) {}
  void OnAttached() override { synth=&plugin(this); }
  bool IsHit(float x,float y) const override { return hitHandle(x,y)!=0; }
  int GetValIdxForPos(float x,float y) const override {
    switch (hitHandle(x,y)) {
      case 1: return AttackValue;
      case 2: return DecayValue;
      case 3: return ReleaseValue;
      default: return iplug::kNoValIdx;
    }
  }
  void Draw(IGraphics& g) override {
    const auto& c=state->colors();
    const auto p=plugin(this).readParams();
    const auto shape=points(p);
    const float sustain=p[Sustain]*.01f, levels[]{0,1,sustain,sustain,0};
    constexpr const char* names[]{"A","D","S","R"};
    grid(g,c,mRECT);
    for (int i=0;i<4;++i) {
      const float a=std::round(shape[i].x), b=std::round(shape[i+1].x);
      g.DrawLine(c.rim,a,414,a,476);
      trace(g,c.ink,a,b,[&](float t) { return yForLevel(std::lerp(levels[i],levels[i+1],t)); },baseY,c.accent.WithOpacity(.42f));
      text(g,names[i],{a,477,b,495},10,c.muted,EAlign::Center);
    }
    for (int i=1;i<=3;++i) {
      const bool active=i==grabbed || i==hovered;
      diamondMarker(g,active ? c.slateInk : c.conceptSlate,shape[i].x,shape[i].y,active ? 5.5f : 4.5f);
    }
  }
  void OnMouseOver(float x,float y,const IMouseMod&) override { hovered=hitHandle(x,y); SetDirty(false); }
  void OnMouseOut() override { hovered=0; SetDirty(false); }
  void OnMouseDown(float x,float y,const IMouseMod& mod) override {
    if (!mod.L || !(grabbed=hitHandle(x,y))) return;
    const auto pt=points(plugin(this).readParams())[grabbed];
    grabOffset={x-pt.x,y-pt.y};
    SetDirty(false);
  }
  void OnMouseDblClick(float x,float y,const IMouseMod& mod) override { OnMouseDown(x,y,mod); }
  void OnMouseDrag(float x,float y,float dx,float dy,const IMouseMod&) override {
    if (!grabbed) return;
    const auto p=plugin(this).readParams();
    x-=grabOffset.x;
    y-=grabOffset.y;
    if (dx!=0.f) {
      if (grabbed==1) set(AttackValue,timeAt((x-attackX)/timeWidth,p[Decay]+p[Release]));
      if (grabbed==2) set(DecayValue,timeAt((x-decayX)/timeWidth,p[Release])-p[Attack]);
      if (grabbed==3) set(ReleaseValue,timeAt((releaseX-x)/timeWidth,p[Attack]+p[Decay]));
    }
    if (grabbed>=2 && dy!=0.f) {
      const double gain=std::clamp((baseY-y)/gainHeight,0.f,1.f);
      // Invert Choir::envelopeGain to make the diamond follow the pointer.
      set(SustainValue,100.*(std::sqrt(.36*.36+4.*.64*gain)-.36)/(2.*.64));
    }
  }
  void OnMouseUp(float x,float y,const IMouseMod&) override {
    grabbed=0;
    hovered=hitHandle(x,y);
    SetDirty(false);
  }
};

class PopupMotion {
  using Clock=std::chrono::steady_clock;
  static constexpr float duration=.14f, travel=8.f;
  Clock::time_point started{};
  float from=0, progress=0;
  bool opening=false;
public:
  bool visible() const { return opening || progress>0; }
  bool acceptsInput() const { return opening && progress==1; }
  void show(bool show) {
    if (opening==show) return;
    from=progress;
    opening=show;
    started=Clock::now();
  }
  bool advance() {
    const float target=opening ? 1.f : 0.f;
    if (progress==target) return false;
    const float elapsed=std::chrono::duration<float>(Clock::now()-started).count();
    progress=std::clamp(from+(opening ? elapsed : -elapsed)/duration,0.f,1.f);
    return true;
  }
  template<class DrawCard>
  void draw(IGraphics& g,IControl& owner,const IRECT& card,IColor scrim,DrawCard drawCard) const {
    if (progress==0) return;
    const float eased=progress*progress*(3.f-2.f*progress);
    const IBlend fade(EBlend::Default,eased);
    g.FillRect(scrim,owner.GetRECT(),&fade);
    if (progress==1) { drawCard(); return; }

    // Move and fade the whole card together, including text and clipped rows.
    g.StartLayer(&owner,card.GetPadded(2.f));
    drawCard();
    const auto layer=g.EndLayer();
    g.DrawFittedLayer(layer,layer->Bounds().GetTranslated(0,travel*(1.f-eased)),&fade);
  }
};

class CreatorInfo final : public IControl {
  State state;
  const IRECT card{230,248,690,452};
  const IRECT link{416,346,504,374}, close{644,258,680,294};
  PopupMotion motion;
  void drawCard(IGraphics& g) {
    const auto& c=state->colors();
    g.FillRoundRect(c.popupPaper,card,12);
    g.DrawLine(c.muted,656,270,668,282,nullptr,1.5f);
    g.DrawLine(c.muted,656,282,668,270,nullptr,1.5f);
    text(g,"OtherworldChoir",{270,266,650,302},21,c.ink,EAlign::Center,bold);
    text(g,"Created by: Kozlov Venedikt Vadimovich",{244,308,676,342},15,c.ink,EAlign::Center);
    text(g,"v-vad.ru",link,13,c.slateInk,EAlign::Center);
    g.DrawLine(c.slateLine,430,371,490,371);
    text(g,"Build date: " __DATE__,{250,392,670,424},11,c.muted,EAlign::Center);
  }
public:
  CreatorInfo(IRECT bounds,State s) : IControl(bounds),state(s) {}
  bool IsHit(float x,float y) const override { return motion.visible() || logoBounds.Contains(x,y); }
  bool IsDirty() override { return motion.advance() || IControl::IsDirty(); }
  void Draw(IGraphics& g) override {
    const auto& c=state->colors();
    drawLogo(g,c,GetMouseIsOver() && !motion.visible());
    motion.draw(g,*this,card,c.scrim.WithOpacity(.35f),[&] { drawCard(g); });
  }
  void OnMouseDown(float x,float y,const IMouseMod& mod) override {
    if (!mod.L) return;
    if (!motion.visible()) motion.show(true);
    else if (!motion.acceptsInput()) return;
    else if (link.Contains(x,y)) GetUI()->OpenURL("https://v-vad.ru/");
    else if (close.Contains(x,y) || !card.Contains(x,y)) motion.show(false);
    SetDirty(false);
  }
};

class PresetBrowser final : public IControl {
  enum class NameAction { Category, Save, Rename };
  static constexpr int renameTag=-2, deleteTag=-3, deleteCategoryTag=-4;
  const IRECT card{112,75,808,555}, closeBox{762,89,792,119};
  const IRECT categoryList{132,169,326,459}, presetList{350,169,788,459};
  const IRECT categoryScroll{327,169,337,430}, presetScroll{789,169,801,459};
  const IRECT saveBox{350,507,491,539}, saveEntry{350,507,788,539};
  const IRECT importBox{132,513,220,539}, exportBox{228,513,316,539};
  static constexpr int visibleRows=10, categoryRows=visibleRows-1, rowHeight=29;
  using Clock=std::chrono::steady_clock;
  State state;
  PopupMotion motion;
  PresetLibrary library;
  fs::path file;
  IPopupMenu contextMenu;
  std::vector<int> rows;
  int category=AllPresets, selected=0, pendingId=0, contextId=0;
  struct ListScroll {
    float offset=0, target=0;
    void jump(float row) { offset=target=row; }
    bool advance(float blend) {
      if (offset==target) return false;
      offset=std::lerp(offset,target,blend);
      if (std::abs(offset-target)*rowHeight<.25f) offset=target;
      return true;
    }
  } categoryPosition,presetPosition;
  NameAction pending=NameAction::Category;
  bool nameConfirmed=false;
  IRECT contextRow;
  int pressedId=0;
  bool writable=true, dragging=false;
  float hoverX=-1, hoverY=-1, pressX=0, pressY=0;
  enum class ScrollBar { None, Categories, Presets };
  ScrollBar grabbedBar=ScrollBar::None;
  float thumbGrab=0;
  Clock::time_point nextScroll{}, scrollFrame{};

  static fs::path libraryPath() {
    const auto folder=userDataFolder();
    return folder.empty() ? fs::path{} : folder/"PresetLibrary.txt";
  }
  int categoryCount() const { return int(library.categories().size())+2; }
  const char* categoryName(int id) const {
    return id==AllPresets ? "All Presets" : id==FavoritePresets ? "Favorites" : library.categories()[id].c_str();
  }
  static int maxOffset(int count,int capacity=visibleRows) { return std::max(0,count-capacity); }
  static void reveal(ListScroll& scroll,int row,int capacity=visibleRows) {
    scroll.jump(std::clamp(scroll.offset,float(row-capacity+1),float(row)));
  }
  static void limit(ListScroll& scroll,int maximum) {
    scroll.offset=std::clamp(scroll.offset,0.f,float(maximum));
    scroll.target=std::clamp(scroll.target,0.f,float(maximum));
  }
  void refresh(bool revealSelected=false) {
    if (category>=int(library.categories().size())) category=AllPresets;
    if (!library.find(state->active)) state->active=0;
    rows=library.listed(category);
    const auto i=std::find(rows.begin(),rows.end(),selected);
    if (i==rows.end()) selected=0;
    else if (revealSelected) reveal(presetPosition,int(i-rows.begin()));
    limit(presetPosition,maxOffset(int(rows.size())));
    limit(categoryPosition,maxOffset(categoryCount(),categoryRows));
    GetUI()->SetAllControlsDirty();
  }
  void report(const char* message) {
    GetUI()->ReleaseMouseCapture();
    GetUI()->ShowMessageBox(message,"OtherworldChoir",kMB_OK);
  }
  void reload() { writable=library.load(file); }
  bool commit(const PresetLibrary& updated) {
    if (!writable) return false;
    switch (updated.save(file,library)) {
      case PresetLibrary::SaveResult::Saved:
        library=updated;
        return true;
      case PresetLibrary::SaveResult::Changed:
        reload();
        refresh();
        report(writable ? "Library changed in another editor. Please try again." : "Could not read the preset library.");
        break;
      case PresetLibrary::SaveResult::Error:
        report("Could not write the preset library.");
        break;
    }
    return false;
  }
  int exactMatch(const Params& values) const {
    for (const auto& p : library.presets()) if (values==p.values) return p.id;
    return 0;
  }
  void apply(int id) {
    if (const auto* p=library.find(id)) {
      auto& synth=plugin(this);
      const auto current=synth.readParams();
      if (current!=p->values && (state->active!=id || current!=state->saved)) synth.apply(p->values);
      state->active=selected=id;
      state->saved=synth.readParams();
    }
  }
  int destination() const { return category>=UserPresets ? category : UserPresets; }
  void showCategory(int id,int preset=0) {
    category=id;
    selected=preset;
    presetPosition.jump(0);
    reveal(categoryPosition,category+2,categoryRows);
    refresh(true);
  }
  void chooseCategory(int id) { showCategory(id,state->active); }
  void close() {
    motion.show(false);
    categoryPosition.jump(categoryPosition.offset);
    presetPosition.jump(presetPosition.offset);
    pressedId=0;
    dragging=false;
    grabbedBar=ScrollBar::None;
    hoverX=hoverY=-1;
    GetUI()->SetAllControlsDirty();
  }
  void add(std::string name,const Params& values,bool imported) {
    PresetLibrary updated=library;
    const int dest=destination();
    const int id=updated.addPreset(std::move(name),dest,values);
    if (!id) { report("Could not add the preset. Enter a shorter name or free library space."); return; }
    if (!commit(updated)) return;
    if (imported) apply(id);
    else { state->active=id; state->saved=values; }
    showCategory(dest,id);
  }
  static LRESULT CALLBACK confirmNameOnEnter(HWND edit,UINT message,WPARAM key,LPARAM data,UINT_PTR subclass,DWORD_PTR owner) {
    auto& browser=*reinterpret_cast<PresetBrowser*>(owner);
    if (message==WM_KEYDOWN && key==VK_RETURN) browser.nameConfirmed=true;
    if (message==WM_NCDESTROY || message==WM_KILLFOCUS ||
        (message==WM_KEYDOWN && (key==VK_RETURN || key==VK_ESCAPE)))
      RemoveWindowSubclass(edit,confirmNameOnEnter,subclass);
    return DefSubclassProc(edit,message,key,data);
  }
  void prompt(NameAction action,const char* initial,const IRECT& bounds,int id=0) {
    pending=action;
    pendingId=id;
    nameConfirmed=false;
    GetUI()->ReleaseMouseCapture();
    const auto& c=state->colors();
    GetUI()->CreateTextEntry(*this,IText(16,c.ink,DEFAULT_FONT,EAlign::Near).WithTEColors(c.bg,c.ink),bounds,initial);
    // iPlug's Windows edit sends the same completion callback on Enter and on focus loss.
    if (action!=NameAction::Rename) {
      const auto parent=static_cast<HWND>(GetUI()->GetWindow());
      if (const auto edit=FindWindowExW(parent,nullptr,L"EDIT",nullptr))
        SetWindowSubclass(edit,confirmNameOnEnter,1,reinterpret_cast<DWORD_PTR>(this));
    }
  }
  void chooseFile(bool exporting) {
    WDL_String filename,path;
    const auto* p=library.find(selected);
    const auto values=exporting && p ? p->values : defaults();
    GetUI()->ReleaseMouseCapture();
    GetUI()->PromptForFile(filename,path,exporting ? EFileAction::Save : EFileAction::Open,"owc");
    if (!filename.GetLength()) return;
    auto f=fs::u8path(filename.Get());
    if (exporting) {
      if (!f.has_extension()) f.replace_extension(".owc");
      if (!PresetLibrary::exportPatch(f,values)) report("Could not export this preset.");
    } else {
      Params imported{};
      if (!PresetLibrary::importPatch(f,imported)) { report("Invalid or unreadable .owc preset."); return; }
      const auto stem=f.stem().u8string();
      auto name=PresetLibrary::cleanName({reinterpret_cast<const char*>(stem.data()),stem.size()});
      add(name.empty() ? "Imported Preset" : name,imported,true);
    }
  }
  void showContext(int id,IRECT row,float x,float y) {
    const auto* p=library.find(id);
    if (!p) return;
    contextId=id;
    contextRow=row;
    const bool editable=writable && !p->factory();
    using Item=IPopupMenu::Item;
    const int flags=editable ? Item::kNoFlags : Item::kDisabled;
    contextMenu.Clear();
    contextMenu.AddItem(new Item("Rename",flags,renameTag));
    if (editable && library.categories().size()>2) {
      auto* destinations=contextMenu.AddItem("Change Category",new IPopupMenu())->GetSubmenu();
      for (int i=UserPresets;i<int(library.categories().size());++i)
        if (i!=p->category) destinations->AddItem(new Item(categoryName(i),Item::kNoFlags,i));
    } else contextMenu.AddItem("Change Category",-1,Item::kDisabled);
    contextMenu.AddItem(new Item("Delete",flags,deleteTag));
    GetUI()->CreatePopupMenu(*this,contextMenu,{x,y,x,y});
  }
  void showCategoryContext(int id,float x,float y) {
    if (!writable || id<=UserPresets) return;
    contextId=id;
    contextMenu.Clear();
    contextMenu.AddItem(new IPopupMenu::Item("Delete Category",IPopupMenu::Item::kNoFlags,deleteCategoryTag));
    GetUI()->CreatePopupMenu(*this,contextMenu,{x,y,x,y});
  }
  static IRECT rowBox(const IRECT& list,float i) {
    return {list.L,list.T+i*rowHeight,list.R,list.T+(i+1)*rowHeight-2};
  }
  static IRECT favoriteBox(const IRECT& row) { return {row.R-39,row.T,row.R-3,row.B}; }
  static int rowAt(const IRECT& list,float offset,int count,float x,float y) {
    if (!list.Contains(x,y)) return -1;
    const int i=int((y-list.T)/rowHeight+offset);
    return i<count ? i : -1;
  }
  IRECT plusBox() const { return rowBox(categoryList,float(std::min(categoryRows,categoryCount()))); }
  int dropSlot(float x,float y) const {
    if (!presetList.Contains(x,y) || rows.empty()) return -1;
    return std::clamp(int(std::lround((y-presetList.T)/rowHeight+presetPosition.offset)),0,int(rows.size()));
  }
  bool validDrop(int slot) const {
    const auto i=std::find(rows.begin(),rows.end(),pressedId);
    return slot>=0 && i!=rows.end() && slot!=i-rows.begin() && slot!=i-rows.begin()+1;
  }
  void label(IGraphics& g,const char* str,IRECT r,float size,IColor color,EAlign align=EAlign::Near,
             const char* font=DEFAULT_FONT,const IRECT& clip={}) {
    const auto masked=clip.Empty() ? r : r.Intersect(clip);
    if (masked.Empty()) return;
    g.PathClipRegion(masked);
    g.DrawText(IText(size,color,font,align),str,r);
    g.PathClipRegion();
  }
  void buttonSurface(IGraphics& g,IRECT r,bool enabled=true,bool primary=false) {
    const auto& c=state->colors();
    g.FillRoundRect(!enabled ? c.bg : r.Contains(hoverX,hoverY) ? c.accent : primary ? c.accentWash : c.bg,r,5);
    if (enabled) g.DrawRoundRect(c.rim,r,5);
  }
  void button(IGraphics& g,IRECT r,const char* title,bool enabled=true,bool primary=false,float size=14) {
    buttonSurface(g,r,enabled,primary);
    const auto& c=state->colors();
    label(g,title,r.GetPadded(-3),size,enabled ? c.ink : c.muted.WithOpacity(.52f),EAlign::Center,bold);
  }
  IRECT scrollThumb(IRECT track,float offset,int count,int capacity) const {
    const float h=std::max(24.f,track.H()*capacity/count);
    const float top=track.T+(track.H()-h)*offset/(count-capacity);
    return {track.L,top,track.R,top+h};
  }
  void drawScrollBar(IGraphics& g,bool categories) {
    const auto track=categories ? categoryScroll : presetScroll;
    const int count=categories ? categoryCount() : int(rows.size());
    const int capacity=categories ? categoryRows : visibleRows;
    if (count<=capacity) return;
    const auto thumb=scrollThumb(track,(categories ? categoryPosition : presetPosition).offset,count,capacity);
    const bool active=grabbedBar==(categories ? ScrollBar::Categories : ScrollBar::Presets);
    const float x=track.MW();
    const auto& c=state->colors();
    g.FillRoundRect(c.accentWash,{x-1.5f,track.T,x+1.5f,track.B},1.5f);
    g.FillRoundRect(active || thumb.Contains(hoverX,hoverY) ? c.slateInk : c.slateLine,
                    {x-1.5f,thumb.T,x+1.5f,thumb.B},1.5f);
  }
  void scrollBy(bool categories,float delta) {
    auto& scroll=categories ? categoryPosition : presetPosition;
    if (categoryPosition.offset==categoryPosition.target && presetPosition.offset==presetPosition.target)
      scrollFrame=Clock::now();
    const int maximum=categories ? maxOffset(categoryCount(),categoryRows) : maxOffset(int(rows.size()));
    scroll.target=std::clamp(scroll.target+delta,0.f,float(maximum));
    SetDirty(false);
  }
public:
  PresetBrowser(IRECT bounds,State s) : IControl(bounds),state(s),file(libraryPath()) { SetTextEntryLength(PresetNameLimit); }
  void OnAttached() override { reload(); }
  void open() {
    reload();
    const auto* active=library.find(state->active);
    const auto values=plugin(this).readParams();
    const int id=active ? active->id : exactMatch(values);
    if (id && !active) { state->active=id; state->saved=values; }
    motion.show(true);
    Hide(false);
    showCategory(category,id);
    if (!writable) report("Preset library is unavailable. Changes cannot be saved.");
  }
  std::string currentName() {
    const auto values=plugin(this).readParams();
    if (const auto* p=library.find(state->active)) return p->name+(state->saved==values ? "" : " *");
    if (const auto* p=library.find(exactMatch(values))) return p->name;
    return "Custom";
  }
  void step(int direction) {
    reload();
    const auto ids=library.listed(AllPresets);
    const int id=library.find(state->active) ? state->active : exactMatch(plugin(this).readParams());
    const auto i=std::find(ids.begin(),ids.end(),id);
    const int count=int(ids.size());
    const int from=i==ids.end() ? (direction>0 ? -1 : 0) : int(i-ids.begin());
    apply(ids[(from+direction+count)%count]);
  }
  void Draw(IGraphics& g) override {
    motion.draw(g,*this,card,state->colors().scrim.WithOpacity(.2f),[&] { drawCard(g); });
  }
private:
  void drawCard(IGraphics& g) {
    const auto& c=state->colors();
    g.FillRoundRect(c.popupPaper,card,12);
    g.DrawRoundRect(c.rim,card,12);
    label(g,"Preset Browser",{132,88,740,122},23,c.ink,EAlign::Near,bold);
    const float cx=closeBox.MW(), cy=closeBox.MH();
    const auto closeInk=closeBox.Contains(hoverX,hoverY) ? c.ink : c.slateInk;
    g.DrawLine(closeInk,cx-4,cy-4,cx+4,cy+4,nullptr,1.5f);
    g.DrawLine(closeInk,cx+4,cy-4,cx-4,cy+4,nullptr,1.5f);
    label(g,"CATEGORIES",{132,139,326,165},13,c.muted,EAlign::Near,bold);
    const auto heading=std::string(categoryName(category))+"  /  "+std::to_string(rows.size());
    label(g,heading.c_str(),{350,139,788,165},15,c.muted,EAlign::Near,bold);
    g.DrawLine(c.gridLine,338,139,338,539);
    g.FillRoundRect(c.bg.WithOpacity(.66f),categoryList,5);
    g.FillRoundRect(c.bg.WithOpacity(.66f),presetList,5);
    const IRECT categoryViewport{categoryList.L,categoryList.T,categoryList.R,categoryScroll.B};
    for (int i=int(categoryPosition.offset);i<categoryCount() && i<categoryPosition.offset+categoryRows;++i) {
      const int id=i-2;
      const auto r=rowBox(categoryList,i-categoryPosition.offset);
      g.PathClipRegion(categoryViewport);
      if (id==category || (categoryViewport.Contains(hoverX,hoverY) && r.Contains(hoverX,hoverY)))
        g.FillRoundRect(id==category ? c.accent : c.accentWash,r,4);
      g.PathClipRegion();
      label(g,categoryName(id),{r.L+10,r.T,r.R-8,r.B},15,c.ink,EAlign::Near,id==category ? bold : DEFAULT_FONT,categoryViewport);
    }
    const auto plus=plusBox();
    if (writable && plus.Contains(hoverX,hoverY)) g.FillRoundRect(c.accentWash,plus,4);
    const auto plusInk=writable ? c.slateInk : c.rim;
    g.DrawLine(plusInk,plus.L+9,plus.MH(),plus.L+21,plus.MH(),nullptr,1.5f);
    g.DrawLine(plusInk,plus.L+15,plus.MH()-6,plus.L+15,plus.MH()+6,nullptr,1.5f);
    for (int i=int(presetPosition.offset);i<int(rows.size()) && i<presetPosition.offset+visibleRows;++i) {
      const auto& p=*library.find(rows[i]);
      const auto r=rowBox(presetList,i-presetPosition.offset), favorite=favoriteBox(r);
      const bool source=dragging && p.id==pressedId;
      const bool hovered=presetList.Contains(hoverX,hoverY);
      g.PathClipRegion(presetList);
      if (source || p.id==selected || (!dragging && hovered && r.Contains(hoverX,hoverY)))
        g.FillRoundRect(source || p.id!=selected ? c.accentWash : c.accent,r,4);
      const float x=favorite.MW(), y=favorite.MH(), tip=6;
      if (p.favorite) diamondMarker(g,c.slateInk,x,y,tip);
      else {
        const auto color=hovered && favorite.Contains(hoverX,hoverY) ? c.ink : c.slateLine;
        g.DrawLine(color,x,y-tip,x+tip,y,nullptr,1.3f);
        g.DrawLine(color,x+tip,y,x,y+tip,nullptr,1.3f);
        g.DrawLine(color,x,y+tip,x-tip,y,nullptr,1.3f);
        g.DrawLine(color,x-tip,y,x,y-tip,nullptr,1.3f);
      }
      g.PathClipRegion();
      label(g,p.name.c_str(),{r.L+10,r.T,favorite.L-6,r.B},15,source ? c.muted : c.ink,EAlign::Near,p.id==selected ? bold : DEFAULT_FONT,presetList);
    }
    if (rows.empty()) label(g,category==FavoritePresets ? "No favorites yet." : "No presets in this category.",presetList,15,c.muted,EAlign::Center);
    if (dragging) {
      const int slot=dropSlot(hoverX,hoverY);
      if (validDrop(slot)) {
        const float y=std::clamp(presetList.T+rowHeight*(slot-presetPosition.offset)-1,presetList.T+1,presetList.B-1);
        g.DrawLine(c.slateInk,presetList.L+6,y,presetList.R-6,y,nullptr,2.f);
      }
    }
    drawScrollBar(g,true);
    drawScrollBar(g,false);
    button(g,saveBox,"Save Current",writable,true);
    button(g,importBox,"Import...",writable,false,12);
    button(g,exportBox,"Export...",selected!=0,false,12);
  }
public:
  bool IsDirty() override {
    if (IsHidden()) return IControl::IsDirty();
    const bool moving=motion.advance();
    if (!motion.visible()) Hide(true);
    if (!motion.acceptsInput()) return moving || IControl::IsDirty();
    const auto now=Clock::now();
    if (dragging && presetList.Contains(hoverX,hoverY) && now>=nextScroll) {
      const int delta=hoverY<presetList.T+10 ? -1 : hoverY>presetList.B-10 ? 1 : 0;
      if (delta) {
        nextScroll=now+std::chrono::milliseconds(135);
        scrollBy(false,delta);
      }
    }
    const float elapsed=std::chrono::duration<float>(now-scrollFrame).count();
    scrollFrame=now;
    const float blend=1.f-std::exp(-std::max(0.f,elapsed)*22.f);
    const bool categoriesMoved=categoryPosition.advance(blend);
    const bool presetsMoved=presetPosition.advance(blend);
    if (categoriesMoved || presetsMoved) SetDirty(false);
    return moving || IControl::IsDirty();
  }
  void OnMouseOver(float x,float y,const IMouseMod&) override {
    if (motion.acceptsInput()) { hoverX=x; hoverY=y; SetDirty(false); }
  }
  void OnMouseOut() override { hoverX=hoverY=-1; SetDirty(false); }
  void OnMouseWheel(float x,float y,const IMouseMod&,float delta) override {
    if (!motion.acceptsInput() || pressedId || grabbedBar!=ScrollBar::None) return;
    const bool categories=categoryList.Contains(x,y) || categoryScroll.Contains(x,y);
    if (delta!=0 && (categories || presetList.Contains(x,y) || presetScroll.Contains(x,y)))
      scrollBy(categories,-2.f*delta);
  }
  void OnMouseDown(float x,float y,const IMouseMod& mod) override {
    if (!motion.acceptsInput()) return;
    const IRECT categoryViewport{categoryList.L,categoryList.T,categoryList.R,categoryScroll.B};
    const int c=rowAt(categoryViewport,categoryPosition.offset,categoryCount(),x,y);
    const int p=rowAt(presetList,presetPosition.offset,int(rows.size()),x,y);
    if (mod.R) {
      if (c>=0) {
        categoryPosition.jump(categoryPosition.offset);
        showCategoryContext(c-2,x,y);
      } else if (p>=0) {
        presetPosition.jump(presetPosition.offset);
        showContext(rows[p],rowBox(presetList,p-presetPosition.offset).Intersect(presetList),x,y);
      }
      return;
    }
    if (!mod.L) return;
    pressedId=0;
    dragging=false;
    grabbedBar=ScrollBar::None;
    if (closeBox.Contains(x,y) || !card.Contains(x,y)) { close(); return; }
    if (writable && plusBox().Contains(x,y)) { prompt(NameAction::Category,"",plusBox()); return; }
    if (c>=0) {
      chooseCategory(c-2);
      return;
    }
    if (p>=0) {
      presetPosition.jump(presetPosition.offset);
      const int id=rows[p];
      if (favoriteBox(rowBox(presetList,p-presetPosition.offset)).Contains(x,y)) {
        PresetLibrary updated=library;
        if (writable && updated.toggleFavorite(id) && commit(updated)) refresh();
      } else { pressedId=id; pressX=x; pressY=y; }
      return;
    }
    for (const auto* r : {&categoryScroll,&presetScroll}) if (r->Contains(x,y)) {
      const bool categories=r==&categoryScroll;
      const int page=categories ? categoryRows : visibleRows;
      const int count=categories ? categoryCount() : int(rows.size());
      if (count>page) {
        auto& scroll=categories ? categoryPosition : presetPosition;
        const auto thumb=scrollThumb(*r,scroll.offset,count,page);
        if (thumb.Contains(x,y)) {
          scroll.jump(scroll.offset);
          grabbedBar=categories ? ScrollBar::Categories : ScrollBar::Presets;
          thumbGrab=y-thumb.T;
          SetDirty(false);
        } else scrollBy(categories,y<thumb.T ? -page : page);
      }
      return;
    }
    if (writable && saveBox.Contains(x,y)) prompt(NameAction::Save,"New Preset",saveEntry);
    else if (writable && importBox.Contains(x,y)) chooseFile(false);
    else if (selected && exportBox.Contains(x,y)) chooseFile(true);
  }
  void OnMouseDrag(float x,float y,float,float,const IMouseMod&) override {
    if (grabbedBar!=ScrollBar::None) {
      const bool categories=grabbedBar==ScrollBar::Categories;
      const auto track=categories ? categoryScroll : presetScroll;
      const int count=categories ? categoryCount() : int(rows.size());
      const int capacity=categories ? categoryRows : visibleRows;
      if (count>capacity) {
        const float travel=track.H()-scrollThumb(track,0,count,capacity).H();
        const float position=std::clamp((y-track.T-thumbGrab)/travel,0.f,1.f);
        (categories ? categoryPosition : presetPosition).jump(position*(count-capacity));
        SetDirty(false);
      }
      return;
    }
    if (!pressedId) return;
    if (!dragging && writable && rows.size()>1 && (std::abs(x-pressX)>4 || std::abs(y-pressY)>4)) {
      dragging=true;
      nextScroll=Clock::now()+std::chrono::milliseconds(220);
    }
    hoverX=x;
    hoverY=y;
    SetDirty(false);
  }
  void OnMouseUp(float x,float y,const IMouseMod&) override {
    if (grabbedBar!=ScrollBar::None) {
      grabbedBar=ScrollBar::None;
      SetDirty(false);
      return;
    }
    const int id=pressedId;
    if (!id) return;
    const int slot=dropSlot(x,y);
    const bool reorder=dragging && validDrop(slot);
    const bool click=!dragging;
    pressedId=0;
    dragging=false;
    presetPosition.jump(presetPosition.offset);
    SetDirty(false);
    if (reorder) {
      PresetLibrary updated=library;
      const bool after=slot==int(rows.size());
      if (updated.reorder(id,rows[after ? slot-1 : slot],after) && commit(updated)) refresh(true);
    } else if (click) {
      const int row=rowAt(presetList,presetPosition.offset,int(rows.size()),x,y);
      if (row>=0 && rows[row]==id) { apply(id); refresh(); }
    }
  }
  void OnMouseDblClick(float x,float y,const IMouseMod& mod) override {
    if (!motion.acceptsInput()) return;
    const int p=rowAt(presetList,presetPosition.offset,int(rows.size()),x,y);
    if (mod.L && p>=0 && !favoriteBox(rowBox(presetList,p-presetPosition.offset)).Contains(x,y)) {
      apply(rows[p]);
      close();
    }
  }
  bool OnKeyDown(float,float,const iplug::IKeyPress& key) override {
    if (key.VK==iplug::kVK_ESCAPE) {
      if (dragging) { pressedId=0; dragging=false; SetDirty(false); }
      else close();
      return true;
    }
    return false;
  }
  void OnTextEntryCompletion(const char* str,int) override {
    if (!motion.acceptsInput() || (pending!=NameAction::Rename && !nameConfirmed)) return;
    const auto name=PresetLibrary::cleanName(str);
    if (name.empty()) { report("Enter a valid name (up to 80 bytes)."); return; }
    if (pending==NameAction::Save) { add(name,plugin(this).readParams(),false); return; }
    PresetLibrary updated=library;
    if (pending==NameAction::Category) {
      const int id=updated.addCategory(name);
      if (id<0) { report("Category already exists, or the category limit has been reached."); return; }
      if (commit(updated)) showCategory(id);
    } else if (updated.rename(pendingId,name) && commit(updated)) refresh();
  }
  void OnPopupMenuSelection(IPopupMenu* menu,int) override {
    const auto* item=menu ? menu->GetChosenItem() : nullptr;
    if (!item || !item->GetEnabled() || !writable) return;
    const int tag=item->GetTag();
    if (tag==deleteCategoryTag) {
      const int id=contextId;
      auto updated=library;
      if (!updated.removeCategory(id)) return;
      const auto message=std::string("Delete category \"")+categoryName(id)+"\"? Its presets will move to User.";
      if (GetUI()->ShowMessageBox(message.c_str(),"OtherworldChoir",kMB_YESNO)==kYES && commit(updated)) {
        if (category==id) showCategory(UserPresets,selected);
        else {
          if (category>id) --category;
          refresh();
        }
      }
      return;
    }
    const auto* p=library.find(contextId);
    if (!p || p->factory()) return;
    if (tag==renameTag) {
      prompt(NameAction::Rename,p->name.c_str(),{contextRow.L,contextRow.T,contextRow.R-39,contextRow.B},contextId);
      return;
    }
    PresetLibrary updated=library;
    if (tag==deleteTag) {
      const auto message="Delete \""+p->name+"\" from your preset library?";
      if (GetUI()->ShowMessageBox(message.c_str(),"OtherworldChoir",kMB_YESNO)==kYES &&
          updated.remove(contextId) && commit(updated)) refresh();
    } else if (updated.move(contextId,tag) && commit(updated)) showCategory(tag,contextId);
  }
};

class Navigation final : public IControl {
  State state;
  PresetBrowser& browser;
  int action;
public:
  Navigation(IRECT r,State s,PresetBrowser& b,int a) : IControl(r),state(s),browser(b),action(a) {}
  void Draw(IGraphics& g) override {
    const auto& c=state->colors();
    if (action!=4) {
      if (action<3) {
        const bool active=action==state->page;
        text(g,pages[action],mRECT,12,active || GetMouseIsOver() ? c.ink : c.slateInk,EAlign::Center,
             active ? bold : DEFAULT_FONT);
      } else triangleMarker(g,GetMouseIsOver() ? c.ink : c.slateInk,mRECT.MW(),mRECT.MH(),{action==3 ? -1.f : 1.f,0});
      return;
    }
    auto name=browser.currentName();
    const IRECT nameBox=mRECT.GetHPadded(-12.f);
    const IText face(18,c.ink,bold,EAlign::Center);
    auto measured=nameBox;
    if (g.MeasureText(face,name.c_str(),measured)>nameBox.W()) {
      const bool edited=name.ends_with(" *");
      if (edited) name.resize(name.size()-2);
      const char* suffix=edited ? "\xE2\x80\xA6 *" : "\xE2\x80\xA6";
      do {
        // Drop one UTF-8 code point at a time.
        auto end=name.size()-1;
        while (end>0 && (static_cast<unsigned char>(name[end])&0xC0)==0x80) --end;
        name.resize(end);
        measured=nameBox;
      } while (!name.empty() && g.MeasureText(face,(name+suffix).c_str(),measured)>nameBox.W());
      name+=suffix;
    }
    g.PathClipRegion(nameBox);
    g.DrawText(face,name.c_str(),nameBox);
    g.PathClipRegion();
  }
  void OnMouseDown(float,float,const IMouseMod& mod) override {
    if (!mod.L) return;
    if (action<3) {
      state->page=action;
      for (int j=0;j<3;++j) GetUI()->ForControlInGroup(pages[j],[&](IControl* c){ c->Hide(j!=action); });
    } else if (action==4) browser.open();
    else browser.step(action==3 ? -1 : 1);
    GetUI()->SetAllControlsDirty();
  }
};

IVStyle style(const Palette& c) {
  return DEFAULT_STYLE.WithColor(kBG,COLOR_TRANSPARENT).WithColor(kFG,c.paper)
    .WithColor(kPR,c.accent).WithColor(kFR,c.muted).WithColor(kX1,c.slateLine).WithRoundness(.24f)
    .WithColor(kSH,c.gridLine).WithColor(kHL,c.accent.WithOpacity(.22f)).WithDrawShadows(false)
    .WithLabelText(IText(16,c.muted)).WithValueText(IText(16,c.ink).WithTEColors(c.paper,c.ink));
}

IVStyle buttonStyle(const Palette& c) {
  return style(c).WithShowLabel(false).WithDrawFrame(false).WithColor(kFG,c.plot.WithOpacity(1.f));
}

class ShimmerTypeMenu final : public IVMenuButtonControl {
  State state;
public:
  static IVStyle appearance(const Palette& c) {
    return buttonStyle(c).WithColor(kFG,COLOR_TRANSPARENT).WithColor(kPR,COLOR_TRANSPARENT)
                         .WithColor(kHL,COLOR_TRANSPARENT);
  }
  ShimmerTypeMenu(IRECT bounds,State s)
    : IVMenuButtonControl(bounds,ShiftMode,"",appearance(s->colors())),state(s) {}

  void Draw(IGraphics& g) override {
    triangleMarker(g,state->colors().slateInk,mRECT.R-17.f,mRECT.MH(),{0,1});
  }
};

class ThemeToggle final : public IControl {
  State state;
  ShimmerTypeMenu& shimmer;
public:
  ThemeToggle(State s,ShimmerTypeMenu& menu) : IControl(themeBounds),state(s),shimmer(menu) {
    SetTooltip("Switch light / dark mode");
  }
  void Draw(IGraphics& g) override {
    const auto& c=state->colors();
    const float x=mRECT.MW(), y=mRECT.MH(), tip=8.f;
    if (GetMouseIsOver()) g.FillRoundRect(c.accentWash,mRECT.GetPadded(-3.f),6.f);
    const auto color=GetMouseIsOver() ? c.ink : c.slateInk;
    g.FillTriangle(color,x,y-tip,x+(state->darkMode ? tip : -tip),y,x,y+tip);
    g.PathMoveTo(x,y-tip);
    g.PathLineTo(x+tip,y);
    g.PathLineTo(x,y+tip);
    g.PathLineTo(x-tip,y);
    g.PathClose();
    g.PathStroke(color,1.4f);
  }
  void OnMouseDown(float,float,const IMouseMod& mod) override {
    if (!mod.L) return;
    state->darkMode=!state->darkMode;
    state->saveTheme();
    const auto& c=state->colors();
    for (auto* button : state->themedButtons) button->SetStyle(buttonStyle(c));
    shimmer.SetStyle(ShimmerTypeMenu::appearance(c));
    GetUI()->SetAllControlsDirty();
  }
};

class ChoirSlider final : public IVSliderControl {
  State state;
public:
  ChoirSlider(IRECT bounds, Param param, State s)
    : IVSliderControl(bounds,param,"",style(s->colors()).WithShowLabel(false).WithShowValue(false),
                      false,EDirection::Horizontal,1.,7,3,true),state(s) {}

  void DrawTrack(IGraphics& g,const IRECT& filled) override {
    const float y=mTrackBounds.MH();
    const auto color=state->colors().progressEdge;
    g.DrawLine(color,mTrackBounds.L,y,mTrackBounds.R,y,&mBlend,progressStroke);
    constexpr float fillHalfHeight=1.25f*1.5f;
    if (filled.R>mTrackBounds.L)
      g.FillRect(color,{mTrackBounds.L,y-fillHalfHeight,filled.R,y+fillHalfHeight},&mBlend);
  }

  void DrawHandle(IGraphics& g,const IRECT& bounds) override {
    const auto& c=state->colors();
    const auto color=mMouseDown || GetMouseIsOver() ? c.slateInk : c.conceptSlate;
    diamondMarker(g,color,bounds.MW(),bounds.MH(),bounds.W()*.5f,{0.f,-1.f},&mBlend);
  }
};

// Keep the compact formatting local to the knob face; the host still uses the
// parameter's own display text and precision.
std::string knobValue(double value, std::string_view unit) {
  int decimals=0;
  if (unit=="Hz") {
    if (value>=1000.) {
      value/=1000.;
      unit="kHz";
      decimals=1;
    } else if (value<100.) {
      decimals=value<1. ? 2 : 1;
    }
  } else if (unit=="ms" && value>=1000.) {
    value/=1000.;
    unit="s";
    decimals=1;
  } else if (unit=="dB" || unit=="s" || (unit=="ms" && value<10.)) {
    decimals=1;
  }

  // Round first so values near zero never show up as "-0%" or "-0dB".
  const double scale=decimals==2 ? 100. : decimals==1 ? 10. : 1.;
  value=std::round(value*scale)/scale;
  if (value==0.) value=0.;
  char number[32];
  auto [end,error]=std::to_chars(number,number+sizeof number,value,std::chars_format::fixed,decimals);
  if (error!=std::errc{}) return {};
  if (decimals) {
    while (end[-1]=='0') --end;
    if (end[-1]=='.') --end;
  }
  return std::string(number,end).append(unit);
}

class ChoirKnob final : public IVKnobControl {
  State state;
  float previousY = 0;
  const bool compact;

  void drawReadout(IGraphics& g, const char* value, IRECT box, float size, const char* font) {
    auto appearance=IText(size,state->colors().conceptSlate,font,EAlign::Center);
    auto measured=box;
    const float width=g.MeasureText(appearance,value,measured);
    if (width>box.W()) appearance=appearance.WithSize(size*box.W()/width);
    g.DrawText(appearance,value,box,&mBlend);
  }
public:
  ChoirKnob(IRECT bounds, Param param, const char* name, State s, bool compact=false)
    : IVKnobControl(bounds,param,name,style(s->colors()).WithShowLabel(!compact).WithShowValue(!compact)),
      state(s),compact(compact) {
    mHideCursorOnDrag=false;
  }
  void Draw(IGraphics& g) override {
    const auto& c=state->colors();
    // Scale the 114-unit concept from Docs/SVG/Knob.svg into each control slot.
    const float s=std::min(mRECT.W()/96.f,mRECT.H()/(compact ? 98.f : 110.f));
    const float cx=mRECT.MW(), cy=mRECT.MH()+(compact ? 0.f : 12.f*s);
    constexpr float start=-120.f, end=120.f;
    const float angle=std::lerp(start,end,std::clamp(float(GetValue()),0.f,1.f));
    const float body=32.62f*s, track=40.7f*s;
    const auto radial=[&](float degrees) {
      const float a=degrees*tau/360.f;
      return Point{std::sin(a),-std::cos(a)};
    };

    if (angle>start) g.DrawArc(c.progressEdge,cx,cy,track,start,angle,&mBlend,compact ? .6f : progressStroke);
    const float marker=std::max(.85f,1.11f*s);
    for (float a : {start,end}) {
      const auto d=radial(a);
      const float x=cx+d.x*track, y=cy+d.y*track;
      g.FillRect(c.conceptSlate,{x-marker,y-marker,x+marker,y+marker},&mBlend);
    }

    // NanoVG accepts two gradient stops at a time. Concentric segments keep the
    // reference's gently lit center and its much steeper falloff at the rim.
    const IColor shades[]{c.bg,c.knobInner,c.knobMid,c.knobOuter,c.progressEdge};
    constexpr float stops[]{0.f,.45f,.73f,.90f,1.f};
    for (int i=4;i>0;--i) {
      const float r=body*stops[i];
      g.PathCircle(cx,cy,r);
      g.PathFill(IPattern::CreateRadialGradient(cx,cy,r,
        {{shades[i-1],stops[i-1]/stops[i]},{shades[i],1.f}}),{},&mBlend);
    }
    const auto outline=mMouseDown || GetMouseIsOver() ? c.slateInk : c.conceptSlate;
    g.DrawCircle(outline,cx,cy,body,&mBlend,std::max(.85f,2.f*s));

    const auto d=radial(angle);
    diamondMarker(g,outline,cx+31.92f*s*d.x,cy+31.92f*s*d.y,9.02f*s,d,&mBlend);

    if (!compact) {
      const float labelY=cy-54.5f*s;
      drawReadout(g,mLabelStr.Get(),{mRECT.L,labelY-8,mRECT.R,labelY+8},
                  std::clamp(20*s,12.f,16.f),corbel);
      const auto* param=GetParam();
      const auto value=knobValue(param->FromNormalized(GetValue()),param->GetLabel());
      drawReadout(g,value.c_str(),{cx-body*.86f,cy-10,cx+body*.86f,cy+10},17.f,valueFont);
    }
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
  g.AttachCornerResizer(EUIResizerMode::Scale,false,light.slateLine,rgb(0x798BA1),rgb(0x879BB5),14.f);
  if (!g.LoadFont(DEFAULT_FONT,"Segoe UI",ETextStyle::Normal)) g.LoadFont(DEFAULT_FONT,"Arial",ETextStyle::Normal);
  if (!g.LoadFont(bold,"Segoe UI",ETextStyle::Bold)) g.LoadFont(bold,"Arial",ETextStyle::Bold);
  if (!g.LoadFont(corbel,"Corbel",ETextStyle::Bold)) g.LoadFont(corbel,"Segoe UI",ETextStyle::Bold);
  if (!g.LoadFont(valueFont,"Jost Medium",ETextStyle::Normal)) g.LoadFont(valueFont,"Segoe UI",ETextStyle::Normal);
  g.EnableMouseOver(true);
  g.EnableTooltips(true);
  auto state=std::make_shared<EditorState>();
  g.AttachControl(new PanelArt(g.GetBounds(),state));
  auto browser=std::make_unique<PresetBrowser>(g.GetBounds(),state);
  for (int i=0;i<3;++i) g.AttachControl(new Navigation(tabBounds[i],state,*browser,i));
  g.AttachControl(new Navigation(previousPreset,state,*browser,3));
  g.AttachControl(new Navigation(presetName,state,*browser,4));
  g.AttachControl(new Navigation(nextPreset,state,*browser,5));
  g.AttachControl(new ChoirKnob({812,626,885,692},Level,"Output",state));
  int page=0;
  const auto add=[&](IControl* c) { g.AttachControl(c,-1,pages[page]); c->Hide(page!=0); };
  const auto addButton=[&](auto* button) { add(button); state->themedButtons.push_back(button); };
  const auto slider=[&](IRECT r,Param param) { add(new ChoirSlider(r,param,state)); };
  struct Entry { Param param; const char* name; };
  const auto row=[&](float start,float end,float y,std::initializer_list<Entry> items) {
    const float width=(end-start)/items.size();
    for (const auto& item : items) {
      add(new ChoirKnob({start+2,y,start+width-2,y+91},item.param,item.name,state));
      start+=width;
    }
  };
  add(new EnvelopeGraph(state));
  slider({56,270,296,303},Vowel);
  for (int i=0;i<4;++i) slider({464,416+i*46.f,812,444+i*46.f},Param(Heaven-i));
  row(352,888,246,{{Singers,"Singers"},{Ensemble,"Ensemble"},{Humanize,"Humanize"},{Drift,"Drift"},
      {Vibrato,"Vibrato"},{Formant,"Formant"},{Air,"Air"},{Width,"Width"}});
  row(31,321,505,{{Attack,"Attack"},{Decay,"Decay"},{Sustain,"Sustain"},{Release,"Release"}});
  page=1;
  add(new ChoirKnob({100,129,128,157},ChorusMix,"",state,true));
  row(31,551,246,{{ChorusVoices,"Voices"},{ChorusRate,"Rate"},{ChorusDepth,"Depth"},
      {ChorusFeedback,"Feedback"},{Spread,"Spread"}});
  row(580,890,246,{{Cutoff,"Cutoff"},{Resonance,"Resonance"},{Warmth,"Warmth"},{Darkness,"Darkness"}});
  add(new ChoirKnob({95,371,123,399},ReverbMix,"",state,true));
  row(29,553,505,{{Size,"Size"},{ReverbDecay,"Decay"},{PreDelay,"Pre-delay"},
      {Diffusion,"Diffusion"},{ReverbTone,"Tone"},{LowCut,"Low Cut"},{Modulation,"Modulate"}});
  addButton(new IVToggleControl({405,370,543,400},Freeze,"",buttonStyle(state->colors()),"Freeze","FROZEN"));
  row(580,890,505,{{Shimmer,"Amount"},{ShiftFeedback,"Feedback"},{ShiftPitch,"Pitch trim"},{Damping,"Damping"}});
  auto* shimmer=new ShimmerTypeMenu({721,370,880,400},state);
  add(shimmer);
  page=2;
  slider({208,438,808,473},Vowel);
  row(60,403,493,{{Amount,"Amount"},{Rate,"Free rate"},{Individuality,"Individuality"}});
  addButton(new IVMenuButtonControl({443,522,624,559},Shape,"",buttonStyle(state->colors())));
  addButton(new IVMenuButtonControl({652,522,835,559},Sync,"",buttonStyle(state->colors())));
  g.AttachControl(new ThemeToggle(state,*shimmer));
  g.AttachControl(new CreatorInfo(g.GetBounds(),state));
  g.AttachControl(browser.release())->Hide(true);
}
#endif
