#include "Choir.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace otherworld {
namespace {
constexpr float tau = 2 * std::numbers::pi_v<float>;
constexpr float percent = .01f;
constexpr float rootHalf = .70710678f;
float wrap(float phase) { return phase - std::floor(phase); }
float quiet(float x) { return std::abs(x) < 1e-18f ? 0.f : x; }

struct Peak { float hz, width, amount; };
// Effective formant widths are deliberately broader than a single singer's.
constexpr Peak formants[3][4] = {
  {{800, 185, 1.0f}, {1220, 225, .71f}, {2680, 345, .33f}, {3420, 460, .12f}}, // AAH
  {{325, 115, 1.0f}, {760, 145, .29f}, {2310, 320, .15f}, {3350, 460, .08f}},  // OOH
  {{300, 110, .85f}, {2320, 330, .9f}, {3070, 360, .44f}, {3660, 420, .12f}},  // EEH
};
}

void Choir::Delay::init(unsigned size) { data.assign(size, 0.f); index = 0; }
float Choir::Delay::read(float samples) const noexcept {
  const auto n = static_cast<unsigned>(data.size());
  const auto whole = static_cast<unsigned>(samples);
  const auto a = (index + n - whole) % n;
  return std::lerp(data[a], data[a == 0 ? n - 1 : a - 1], samples - whole);
}
void Choir::Delay::push(float sample) noexcept {
  data[index] = sample;
  if (++index == data.size()) index = 0;
}

void Choir::prepare(double sampleRate, const Params& params) {
  const auto rate = static_cast<float>(std::clamp(std::isfinite(sampleRate) ? sampleRate : 48000., 8000., 384000.));
  if (tables_.empty() || rate != fs_) {
    fs_ = rate;
    invFs_ = 1.f / fs_;
    buildTables();
  }
  setParams(params);
  smooth_ = target_;
  cycles_ = motionValue_ = 0;
  layerPeak_ = {};
  glide_ = 1.f - std::exp(-invFs_ / .016f);
  fade_ = std::exp(-invFs_ / .003f);
  settleRate_ = std::exp(-invFs_ / .115f);
  wanderRate_ = 1.f - std::exp(-invFs_ / .135f);
  breathLow_ = 1.f - std::exp(-tau * 850.f * invFs_);
  breathHigh_ = 1.f - std::exp(-tau * 4300.f * invFs_);
  voices_ = {};
  bend_.fill(1);
  bendTarget_.fill(1);
  pedal_.fill(false);
  stolen_ = {};
  chorusPhase_ = 0;
  age_ = cycle_ = 0;
  rng_ = 0x73dc49abu;
  for (auto& line : chorusLines_) line.init(unsigned(.052f * fs_) + 2);
  for (auto& line : pre_) line.init(unsigned(.31f * fs_) + 2);
  grain_.init(unsigned(.11f * fs_) + 2);
  constexpr float scatter[] = {.0047f, .0067f, .0097f, .0127f};
  for (int i = 0; i < 4; ++i) {
    room_[i].init(unsigned(.105f * fs_) + 2);
    diffuser_[i].init(unsigned(scatter[i]*fs_) | 1u);
  }
  filters_ = {}; roomLow_ = {}; grainPhase_ = {};
  roomPhase_ = shiftLow_ = shifted_ = shiftDC_ = 0;
  coefficients();
}

int Choir::activeNotes() const noexcept {
  int n = 0;
  for (const auto& v : voices_) n += v.stage != Stage::Off;
  return n;
}

float Choir::resonance(int vowel, float hz) noexcept {
  float response = .018f;
  for (const auto& formant : formants[vowel]) {
    const float z = (hz - formant.hz) / formant.width;
    response += formant.amount * std::exp(-.5f * z * z);
  }
  return response;
}

void Choir::buildTables() {
  tables_.resize(128);
  std::array<float, tableLength> cosine{};
  for (unsigned i = 0; i < tableLength; ++i) cosine[i] = std::cos(tau * i / tableLength);
  for (int note = 0; note < 128; ++note) {
    const float f = pitch_[note] = 440.f * std::exp2((note - 69) / 12.f);
    // Reserve bandwidth for the full pitch bend range plus singer detune.
    const float ceiling = std::min(fs_ * .424f, 12000.f);
    const int harmonics = static_cast<int>(std::min(96.f, ceiling / f));
    // Vocal tract length varies independently of fundamental pitch.
    constexpr float tract[] = {1.34f, 1.f, .74627f};
    Table bank[3][3];
    for (int size = 0; size < 3; ++size) for (int vowel = 0; vowel < 3; ++vowel) {
      auto& table = bank[size][vowel];
      table.fill(0.f);
      float sumSquares = 0.f;
      for (int h = 1; h <= harmonics; ++h) {
        const float hz = f * h;
        const float response = resonance(vowel, hz * tract[size]);
        const float taper = std::clamp((1.f - hz / ceiling) * 6.f, 0.f, 1.f);
        // Voiced source tilt and a small fundamental floor for sparse high notes.
        const float amp = (response / std::pow(static_cast<float>(h), .83f) + (h == 1 ? .115f : 0.f)) * taper;
        sumSquares += amp * amp;
        const unsigned shift = (47u * h * h + 82u * h) & (tableLength - 1);
        for (unsigned j = 0; j < tableLength; ++j)
          table[j] += amp * cosine[(j * h + shift) & (tableLength - 1)];
      }
      const float normalization = .31f / std::max(.115f, std::sqrt(sumSquares * .5f));
      for (auto& sample : table) sample *= normalization;
    }
    // Contiguous neighbours for the four corners of each formant/vowel cell.
    for (int b=0;b<2;++b) for (int a=0;a<2;++a) {
      auto& wave=tables_[note][2*b+a];
      for (int j=0;j<tableLength;++j)
        wave[j]={{bank[b][a][j],bank[b][a+1][j],bank[b+1][a][j],bank[b+1][a+1][j]}};
      wave[tableLength]=wave[0];
    }
  }
}

void Choir::setParams(const Params& params) noexcept {
  for (int i = 0; i < ParamCount; ++i) {
    const auto& s = specs[i];
    target_[i] = std::clamp(std::isfinite(params[i]) ? params[i] : static_cast<float>(s.initial),
                            static_cast<float>(s.min), static_cast<float>(s.max));
    if (s.step == 1.) target_[i] = std::round(target_[i]);
  }
}

void Choir::transport(double tempo, double ppq, bool running) noexcept {
  tempo_ = std::isfinite(tempo) && tempo > 0 ? std::clamp(tempo, 10., 999.) : 120.;
  const int division = int(target_[Sync]);
  if (division && running && std::isfinite(ppq)) cycles_ = std::fmod(ppq / beats[division], 65536.);
}

float Choir::motion(double cycles, int shape) noexcept {
  const double floor = std::floor(cycles);
  const float t = float(cycles - floor);
  if (shape == 1) return 1.f - 4.f * std::abs(t - .5f);
  if (shape == 2) {
    // Hash the beat rather than consuming audio RNG; a transport seek repeats the shape.
    auto point = [](int n) {
      unsigned x = (unsigned(n) & 65535u) + 1357u;
      x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
      return float(x >> 8) / 8388608.f - 1.f;
    };
    return std::lerp(point(int(floor)), point(int(floor)+1), t*t*(3-2*t));
  }
  return std::sin(tau * t);
}

float Choir::morph(float base, float depth, float wave) noexcept {
  // Keep moving even at the end stops, without clipping half the cycle.
  return std::lerp(base, 1.f + wave, depth * .01f);
}

Choir::View Choir::view() const noexcept {
  View result;
  result.position = float(cycles_);
  result.tempo = float(tempo_);
  result.level = layerPeak_;
  const Voice* newest = nullptr;
  for (const auto& v : voices_) if (v.stage != Stage::Off && (!newest || v.order > newest->order)) newest = &v;
  if (newest) for (int i = 0; i < subvoices; ++i) {
    const auto& s = newest->singers[i];
    result.pitch[i] = s.detune;
    result.pan[i] = s.pan * smooth_[Width] * .01f;
    result.expression[i] = s.loudness * newest->env;
    result.vowel[i] = s.morph;
  }
  return result;
}

float Choir::noise() noexcept {
  rng_ ^= rng_ << 13;
  rng_ ^= rng_ >> 17;
  rng_ ^= rng_ << 5;
  return static_cast<float>(rng_ >> 8) * (2.f / 16777216.f) - 1.f;
}

void Choir::start(int channel, int note, int velocity) noexcept {
  auto candidate = voices_.begin();
  for (auto it = voices_.begin(); it != voices_.end(); ++it) {
    if (it->stage == Stage::Off) { candidate = it; break; }
    const bool releasing = it->stage == Stage::Release;
    const bool candidateReleasing = candidate->stage == Stage::Release;
    if ((releasing && !candidateReleasing) || (releasing && candidateReleasing && it->env < candidate->env)
        || (!releasing && !candidateReleasing && it->order < candidate->order)) candidate = it;
  }
  auto& voice = *candidate;
  if (voice.stage != Stage::Off) {
    stolen_.l += voice.last.l;
    stolen_.r += voice.last.r;
  }
  voice = {};
  voice.stage = Stage::Attack;
  voice.held = true;
  voice.note = note;
  voice.channel = channel;
  voice.order = ++age_;
  voice.velocity = .22f + .78f * std::sqrt(velocity / 127.f);
  for (unsigned i = 0; i < subvoices; ++i) {
    const float side = i == 0 ? 0.f : (i%2 ? -1.f : 1.f);
    const float radius = 1.f - .117f * ((i ? i-1 : 0)/2);
    voice.singers[i] = {.5f + .49f * noise(), .5f + .49f * noise(),
                       5.1f + .94f * noise(), side * radius + .14f * noise(),
                       side * (.94f * radius + .045f * noise()), .89f + .1f * noise(),
                       i == 0 ? 0.f : .062f + .057f * noise(),
                       -.009f + .016f * noise(), noise(), noise(), .24f + .14f * noise(),
                       .5f * noise(), smooth_[Vowel], 0, 0};
  }
}

void Choir::release(Voice& voice) noexcept {
  if (voice.stage != Stage::Off && voice.stage != Stage::Release) {
    voice.releaseStart = voice.env;
    voice.stage = Stage::Release;
  }
}

void Choir::midi(int status, int data1, int data2) noexcept {
  const int channel = status & 15;
  data1 &= 127;
  data2 &= 127;
  switch (status & 0xf0) {
    case 0x90:
      if (data2 > 0) { start(channel, data1, data2); break; }
      [[fallthrough]];
    case 0x80: {
      Voice* oldest = nullptr;
      for (auto& voice : voices_)
        if (voice.held && voice.channel == channel && voice.note == data1 && (!oldest || voice.order < oldest->order))
          oldest = &voice;
      if (oldest) {
        oldest->held = false;
        if (!pedal_[channel]) release(*oldest);
      }
      break;
    }
    case 0xb0:
      if (data1 == 64 || data1 == 121) {
        if (data1 == 121) bendTarget_[channel] = 1.f;
        pedal_[channel] = data1 == 64 && data2 >= 64;
        if (!pedal_[channel]) for (auto& v : voices_) if (v.channel == channel && !v.held) release(v);
      } else if (data1 == 120 || data1 == 123) {
        for (auto& v : voices_) if (v.channel == channel) {
          v.held = false;
          if (data1 == 120) v = {};
          else if (!pedal_[channel]) release(v);
        }
      }
      break;
    case 0xe0:
      bendTarget_[channel] = std::exp2(((data1 + 128 * data2 - 8192) / 8192.f) / 6.f);
      break;
  }
}

void Choir::panic() noexcept {
  pedal_.fill(false);
  bendTarget_.fill(1);
  for (auto& v : voices_) { v.held = false; release(v); }
}

// Slow modulation and interpolation weights run at control rate. Keep the
// oscillator and envelope sample accurate, even on a mid-block note start.
void Choir::updateSinger(Voice& v, unsigned i) noexcept {
  auto& s=v.singers[i];
  const float human=smooth_[Humanize]*percent;
  if ((s.changeIn-=16*invFs_)<=0.f) {
    s.destination=noise();
    s.changeIn=.36f+.22f*noise();
  }
  s.wander+=(s.destination-s.wander)*wanderRate_*16;
  const float individuality=smooth_[Individuality]*percent;
  const float wave=individuality>0 && smooth_[Amount]>0 ?
    motion(cycles_+s.lfoOffset*individuality,int(target_[Shape])) : motionValue_;
  const float dest=morph(smooth_[Vowel],smooth_[Amount],wave);
  s.morph+=(dest-s.morph)*(v.elapsed<=invFs_ ? 1.f : std::min(1.f,glide_*16));
  const int vowel=s.morph<1 ? 0 : 1;
  const float blend=s.morph-vowel;
  const float triangle=1.f-4.f*std::abs(s.driftPhase-.5f);
  const float drift=triangle*(1.5f-.5f*triangle*triangle);
  s.driftPhase=wrap(s.driftPhase+s.driftHz*(1.f+.13f*s.wander)*invFs_*16);
  const float vibrato=drift*(.008f+.003f*s.wander)*(1.f-v.settling);
  s.detune=s.cents*smooth_[Ensemble]*.0001f+vibrato*smooth_[Vibrato]*.01f+
           .00007f*smooth_[Drift]*s.wander+human*s.scoop*v.settling;
  const float entrance=i==0 || human<.001f ? 1.f : std::clamp((v.elapsed-s.entrance*human)*38.f,0.f,1.f);
  s.loudness=(1.f+human*(.18f*s.wander+.065f*drift))*entrance*s.gain*weights_[i];
  const float pan=s.pan*smooth_[Width]*.0077f;
  s.left=s.loudness*normalization_*(1-pan);
  s.right=s.loudness*normalization_*(1+pan);
  s.count=0;
  for (int k=0;k<4;++k) {
    const float volume=smooth_[Abyss+k]*percent;
    const int note=v.note+(k-2)*12;
    if (volume<.0001f || note<0 || note>127) continue;
    const float color=std::clamp(1.f+smooth_[Formant]*.01f+.19f*(k-2)+
        human*(.35f*s.lfoOffset+.09f*s.wander),0.f,2.f);
    const int bank=color<1 ? 0 : 1;
    const float high=(color-bank)*volume, low=volume-high;
    auto& r=s.registers[s.count++];
    r.weights={{low*(1-blend),low*blend,high*(1-blend),high*blend}};
    r.samples=tables_[note][bank*2+vowel].data();
    r.offset=float(i*17+k*137);
    r.multiplier=float(tableLength<<k);
    r.layer=k;
  }
}

Stereo Choir::renderVoice(Voice& v) noexcept {
  const float sustain = smooth_[Sustain] * percent;
  switch (v.stage) {
    case Stage::Attack:
      v.env += (1000.f * invFs_) / smooth_[Attack];
      if (v.env >= 1.f) { v.env = 1.f; v.stage = Stage::Decay; }
      break;
    case Stage::Decay: {
      const float step = (1000.f * invFs_) * (1.f - sustain) / smooth_[Decay];
      if (step == 0) { v.env = sustain; v.stage = Stage::Sustain; break; }
      if (std::abs(v.env - sustain) <= step) { v.env = sustain; v.stage = Stage::Sustain; }
      else v.env += v.env > sustain ? -step : step;
      break;
    }
    case Stage::Sustain: v.env = sustain; break;
    case Stage::Release:
      v.env -= v.releaseStart * (1000.f * invFs_) / smooth_[Release];
      if (v.env < 1e-6f) { v.stage = Stage::Off; return {}; }
      break;
    case Stage::Off: return {};
  }

  // A shared fundamental at -24 st keeps octave layers phase-continuous when faded in.
  const float pitch = .25f * pitch_[v.note] * bend_[v.channel] * invFs_;
  v.elapsed = std::min(1.f, v.elapsed + invFs_);
  v.settling = quiet(v.settling * settleRate_);
  const bool update=(cycle_&15)==1 || v.elapsed<=invFs_;
  Stereo out;
  std::array<float,4> layer{};
  for (unsigned i = 0; i < subvoices; ++i) {
    if (weights_[i] == 0) break;
    auto& singer = v.singers[i];
    if (update) updateSinger(v,i);
    float wave = 0;
    for (int k=0; k<singer.count; ++k) {
      const auto& r=singer.registers[k];
      const float pos=singer.phase*r.multiplier+r.offset;
      const auto* pair=r.samples+(int(pos)&(tableLength-1));
      const float f=pos-int(pos);
#if defined(_M_X64) || defined(__SSE2__)
      const auto a=_mm_load_ps(pair[0].x), b=_mm_load_ps(pair[1].x);
      const auto mixed=_mm_add_ps(a,_mm_mul_ps(_mm_sub_ps(b,a),_mm_set1_ps(f)));
      const auto weighted=_mm_mul_ps(mixed,_mm_load_ps(r.weights.x));
      const auto half=_mm_add_ps(weighted,_mm_movehl_ps(weighted,weighted));
      const float y=_mm_cvtss_f32(_mm_add_ss(half,_mm_shuffle_ps(half,half,1)));
#else
      float y=0;
      for (int n=0;n<4;++n) y+=r.weights.x[n]*std::lerp(pair[0].x[n],pair[1].x[n],f);
#endif
      if (update) layer[r.layer]+=y*singer.loudness;
      wave += y;
    }
    singer.phase+=pitch*(1+singer.detune);
    if (singer.phase>=1) singer.phase-=1;
    out.l+=wave*singer.left;
    out.r+=wave*singer.right;
  }
  // Band-limit the air and let the initial exhalation subside into the vowel.
  v.aspiration += breathHigh_ * (noise() - v.aspiration);
  v.breath += breathLow_ * (v.aspiration - v.breath);
  const float breath = (v.aspiration - v.breath) * smooth_[Air] * .0017f *
                       (1.f + 2.f * v.settling + .24f * v.singers[0].wander);
  const float amp = v.velocity * envelopeGain(v.env) * .39f;
  for (int k=0;k<4;++k) layerPeak_[k] = std::max(layerPeak_[k],std::abs(layer[k])*amp*normalization_);
  const float air = breath*std::min(1.f,(smooth_[Main]+smooth_[Heaven]+smooth_[Bass]+smooth_[Abyss])*.01f);
  v.last = {(out.l + air) * amp, (out.r + air) * amp};
  return v.last;
}

void Choir::coefficients() noexcept {
  gain_ = std::pow(10.f, smooth_[Level] * .05f);
  const auto pole = [&](float hz) { return 1.f - std::exp(-tau*hz*invFs_); };
  damping_ = pole(1500.f + 115.f * smooth_[ReverbTone]);
  shiftDamp_ = pole(12500.f - 115.f*smooth_[Damping]);
  lowCut_ = pole(smooth_[LowCut]);
  tilt_ = pole(660);
  g_ = std::tan(.5f*tau * std::min(.455f,smooth_[Cutoff]*invFs_));
  q_ = 1.4142f - .012f*smooth_[Resonance];
  constexpr float seconds[] = {.0293f, .0371f, .0437f, .0533f};
  for (int i=0;i<4;++i) {
    roomTime_[i] = seconds[i] * (.47f + .013f*smooth_[Size]) * fs_;
    feedback_[i] = std::exp(-6.907755f * roomTime_[i] * invFs_ / smooth_[ReverbDecay]);
  }
  for (int i=0;i<2;++i) {
    const float interval = target_[ShiftMode]==2 ? 7.f : target_[ShiftMode]==1 || i ? -12.f : 12.f;
    grainStep_[i] = (1.f - std::exp2((interval+smooth_[ShiftPitch])/12.f)) * invFs_ / .095f;
  }
}

Stereo Choir::character(Stereo in) noexcept {
  const float tilt = smooth_[Darkness]*.01f, drive = smooth_[Warmth]*.01f;
  auto channel = [&](Filter& f, float input) {
    // Trapezoidal state-variable low pass, followed by a low shelf and soft drive.
    const float band = (f.a + g_*(input-f.b)) / (1+g_*(g_+q_));
    const float lp = g_*band + f.b;
    f.a = quiet(2*band - f.a); f.b = quiet(2*lp - f.b);
    const float dry = std::clamp((smooth_[Cutoff]-19000)*.001f,0.f,1.f) * (1-smooth_[Resonance]*.01f);
    const float x = std::lerp(lp,input,dry);
    f.tilt = quiet(f.tilt + tilt_*(x-f.tilt));
    const float y = std::lerp(x,1.3f*f.tilt,tilt);
    return drive == 0 ? y : std::lerp(y,.33f*std::tanh(y*(3.f+6.f*drive)),drive);
  };
  return {channel(filters_[0],in.l),channel(filters_[1],in.r)};
}

Stereo Choir::chorus(Stereo in) noexcept {
  const float depth = smooth_[ChorusDepth] * .001f;
  const float count = smooth_[ChorusVoices], spread = smooth_[Spread]*.01f;
  Stereo wet{};
  for (int i=0;i<count && i<8;++i) {
    const float phase = chorusPhase_ + i*.381966f;
    const float base = .022f + i*.0009f;
    const float weight = std::min(1.f,count-i)/count;
    wet.l += weight * chorusLines_[0].read((base + depth*std::sin(tau*phase))*fs_);
    wet.r += weight * chorusLines_[1].read((base + depth*std::sin(tau*(phase+.5f*spread)))*fs_);
  }
  const float fb = smooth_[ChorusFeedback]*.01f;
  chorusLines_[0].push(quiet(in.l + fb*wet.l));
  chorusLines_[1].push(quiet(in.r + fb*wet.r));
  chorusPhase_ = wrap(chorusPhase_ + smooth_[ChorusRate] * invFs_);
  const float mix = smooth_[ChorusMix] * percent;
  return {std::lerp(in.l, wet.l, mix), std::lerp(in.r, wet.r, mix)};
}

float Choir::shift(float input) noexcept {
  // Two overlapping, complementary Hann grains per interval. A rising pitch
  // reads the history faster by decreasing the delay on each sample.
  shiftLow_ = quiet(shiftLow_ + shiftDamp_*(input-shiftLow_));
  shiftDC_ = quiet(shiftDC_ + 200.f*invFs_*(shiftLow_-shiftDC_));
  grain_.push(shiftLow_-shiftDC_);
  const auto read = [&](float p) { return grain_.read((.004f + .095f*p)*fs_); };
  const int heads = target_[ShiftMode] == 3 ? 2 : 1;
  float result = 0;
  for (int i=0;i<heads;++i) {
    const float p = grainPhase_[i];
    const float weight = .5f - .5f*std::cos(tau*p);
    result += std::lerp(read(wrap(p+.5f)),read(p),weight);
    grainPhase_[i] = wrap(p+grainStep_[i]);
  }
  return result/heads;
}

Stereo Choir::reverb(Stereo in) noexcept {
  const float freeze = smooth_[Freeze] > .999f ? 1.f : smooth_[Freeze];
  const float amount = smooth_[Shimmer]*.01f;
  const float predelay = smooth_[PreDelay]*.001f*fs_;
  auto early = [&](int ch,float x) {
    auto& low = filters_[ch].low;
    low = quiet(low + lowCut_*(x-low));
    auto& line = pre_[ch];
    line.push(quiet(x-low));
    float y = line.read(predelay+1);
    const float scatter = .74f*smooth_[Diffusion]*.01f;
    for (int j=ch;j<4;j+=2) {
      auto& ap = diffuser_[j];
      const float diffused = ap.data[ap.index] - scatter*y;
      ap.push(quiet(y + scatter*diffused));
      y = diffused;
    }
    return y * (1-freeze);
  };
  const Stereo source{early(0,in.l),early(1,in.r)};
  roomPhase_ = wrap(roomPhase_ + .21f*invFs_);
  std::array<float, 4> t{};
  for (int i = 0; i < 4; ++i) {
    const float mod = .000014f*fs_*smooth_[Modulation]*std::sin(tau*(roomPhase_+.23f*i));
    const float delay = std::lerp(roomTime_[i]+mod,std::round(roomTime_[i]),freeze);
    t[i] = room_[i].read(delay);
    roomLow_[i] = quiet(roomLow_[i] + std::lerp(damping_,1.f,freeze) * (t[i] - roomLow_[i]));
  }
  // Orthogonal four-line feedback matrix: each row has unit energy.
  const float a = (roomLow_[0] + roomLow_[1]) * .5f, b = (roomLow_[0] - roomLow_[1]) * .5f;
  const float c = (roomLow_[2] + roomLow_[3]) * .5f, d = (roomLow_[2] - roomLow_[3]) * .5f;
  // Project the room onto a unit vector, then replace part of that component
  // with shifted audio. Freeze bypasses injection and damping at integer delays.
  const float projection = a+c;
  // Keep feeding fresh room audio at every setting. Budget the shifter's
  // own feedback and its return to the room together (.7 / (1 - .25) < 1).
  const float fb = .25f*smooth_[ShiftFeedback]/float(specs[ShiftFeedback].max);
  shifted_ = shift(projection + fb*shifted_);
  const float pitchReturn = amount*(1-freeze)*(.7f*shifted_ - projection);
  const auto loop = [&](int i,float src,float sample) {
    room_[i].push(quiet(src + std::lerp(feedback_[i],1.f,freeze)*sample));
  };
  loop(0,.38f*source.l,projection+pitchReturn);
  loop(1,.38f*source.r,b+d);
  loop(2,.25f*source.r,a-c);
  loop(3,-.25f*source.l,b-d);
  const Stereo wet{.53f * (t[0] - t[1] + t[2] + t[3]), .53f * (t[0] + t[1] - t[2] + t[3])};
  const float mix = smooth_[ReverbMix] * percent;
  return {std::lerp(in.l, wet.l, mix), std::lerp(in.r, wet.r, mix)};
}

Stereo Choir::tick() noexcept {
  if (tables_.empty()) return {};
  for (int i = 0; i < ParamCount; ++i) {
    const float delta = target_[i] - smooth_[i];
    const float next = smooth_[i]+glide_*delta;
    smooth_[i] = std::abs(delta)<.0001f || next==smooth_[i] ? target_[i] : next;
  }
  const int division = int(target_[Sync]);
  cycles_ += invFs_ * (division ? tempo_ / (60.*beats[division]) : smooth_[Rate]);
  if (cycles_ >= 65536.) cycles_ -= 65536.;
  if ((cycle_ & 15) == 0) {
    motionValue_ = motion(cycles_,int(target_[Shape]));
    for (auto& peak : layerPeak_) peak = quiet(peak*(1.f - 80.f*invFs_));
    float energy = 0;
    for (int i=0; i<subvoices; ++i) {
      weights_[i] = std::clamp(smooth_[Singers]-i,0.f,1.f);
      energy += weights_[i]*weights_[i];
    }
    normalization_ = .74f/std::sqrt(energy);
  }
  for (unsigned channel = 0; channel < bend_.size(); ++channel)
    bend_[channel] += glide_ * (bendTarget_[channel] - bend_[channel]);
  if ((cycle_++ & 31) == 0) {
    coefficients();
  }
  Stereo sum = stolen_;
  stolen_ = {quiet(stolen_.l * fade_), quiet(stolen_.r * fade_)};
  for (auto& voice : voices_) if (voice.stage != Stage::Off) {
    const auto s = renderVoice(voice);
    sum.l += s.l;
    sum.r += s.r;
  }
  sum = reverb(chorus(character(sum)));
  // Transparent at normal levels; protect the host from heavily stacked chords.
  const auto limit = [](float x) { return x / std::sqrt(1.f + x * x); };
  return {limit(sum.l * gain_ * rootHalf), limit(sum.r * gain_ * rootHalf)};
}
}
