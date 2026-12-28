#include "PresetLibrary.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <mutex>
#include <random>
#include <unordered_set>

namespace otherworld {
namespace fs = std::filesystem;
namespace {
constexpr int categoryLimit=512, presetLimit=10000;
constexpr char libraryHeader[]="OtherworldChoir-Library-1", patchHeader[]="OtherworldChoir-2";

bool validValues(const Params& values) {
  for (int i=0;i<ParamCount;++i)
    if (!std::isfinite(values[i]) || values[i]<float(specs[i].min) || values[i]>float(specs[i].max)) return false;
  return true;
}

bool readValues(std::istream& in, Params& values) {
  for (auto& value : values) if (!(in>>value)) return false;
  return validValues(values);
}

void writeValues(std::ostream& out, const Params& values) {
  for (auto value : values) out << value << ' ';
  out << '\n';
}
}

PresetLibrary::PresetLibrary() {
  for (int i=0;i<int(patches.size());++i)
    presets_.push_back({i+1,FactoryPresets,patches[i].name,patches[i].p});
}

std::string PresetLibrary::cleanName(std::string name) {
  const auto first=name.find_first_not_of(" \t\r\n"), last=name.find_last_not_of(" \t\r\n");
  if (first==std::string::npos) return {};
  name=name.substr(first,last-first+1);
  if (name.size()>PresetNameLimit || std::any_of(name.begin(),name.end(),[](unsigned char c){ return c<32 || c==127; })) return {};
  return name;
}

int PresetLibrary::index(int id) const {
  const auto i=std::find_if(presets_.begin(),presets_.end(),[=](const auto& p){ return p.id==id; });
  return i==presets_.end() ? -1 : int(i-presets_.begin());
}

const LibraryPreset* PresetLibrary::find(int id) const {
  const int i=index(id);
  return i<0 ? nullptr : &presets_[i];
}

std::vector<int> PresetLibrary::listed(int category) const {
  std::vector<int> ids;
  for (const auto& p : presets_)
    if (category==AllPresets || category==p.category || (category==FavoritePresets && p.favorite)) ids.push_back(p.id);
  return ids;
}

int PresetLibrary::addCategory(std::string name) {
  name=cleanName(std::move(name));
  auto folded=[](std::string s) {
    for (auto& c : s) if (c>='A' && c<='Z') c=char(c-'A'+'a');
    return s;
  };
  const auto key=folded(name);
  if (key.empty() || key=="all presets" || key=="favorites" || int(categories_.size())>=categoryLimit ||
      std::any_of(categories_.begin(),categories_.end(),[&](const auto& c){ return folded(c)==key; })) return -1;
  categories_.push_back(std::move(name));
  return int(categories_.size())-1;
}

bool PresetLibrary::validCategory(int category) const { return category>=0 && category<int(categories_.size()); }

bool PresetLibrary::removeCategory(int category) {
  if (category<=UserPresets || !validCategory(category)) return false;
  categories_.erase(categories_.begin()+category);
  for (auto& preset : presets_) {
    if (preset.category==category) preset.category=UserPresets;
    else if (preset.category>category) --preset.category;
  }
  return true;
}

int PresetLibrary::addPreset(std::string name, int category, const Params& values) {
  name=cleanName(std::move(name));
  if (name.empty() || category==FactoryPresets || !validCategory(category) || !validValues(values) ||
      int(presets_.size())>=presetLimit || nextId_==std::numeric_limits<int>::max()) return 0;
  const int id=nextId_++;
  presets_.push_back({id,category,std::move(name),values});
  return id;
}

bool PresetLibrary::rename(int id, std::string name) {
  const int i=index(id);
  name=cleanName(std::move(name));
  if (i<0 || presets_[i].factory() || name.empty()) return false;
  presets_[i].name=std::move(name);
  return true;
}

bool PresetLibrary::remove(int id) {
  const int i=index(id);
  if (i<0 || presets_[i].factory()) return false;
  presets_.erase(presets_.begin()+i);
  return true;
}

bool PresetLibrary::move(int id, int category) {
  const int i=index(id);
  if (i<0 || !validCategory(category) || presets_[i].factory() || category==FactoryPresets || presets_[i].category==category) return false;
  auto p=std::move(presets_[i]);
  presets_.erase(presets_.begin()+i);
  p.category=category;
  presets_.push_back(std::move(p));
  return true;
}

bool PresetLibrary::reorder(int id, int anchor, bool after) {
  const int i=index(id), j=index(anchor);
  if (i<0 || j<0 || i==j) return false;
  const int slot=j+(after ? 1 : 0);
  if (slot==i || slot==i+1) return false;
  const auto begin=presets_.begin();
  if (i<slot) std::rotate(begin+i,begin+i+1,begin+slot);
  else std::rotate(begin+slot,begin+i,begin+i+1);
  return true;
}

bool PresetLibrary::toggleFavorite(int id) {
  const int i=index(id);
  if (i<0) return false;
  presets_[i].favorite=!presets_[i].favorite;
  return true;
}

bool PresetLibrary::load(const fs::path& file) {
  if (file.empty()) return false;
  std::error_code ec;
  if (!fs::exists(file,ec) && !ec) { *this=PresetLibrary{}; return true; }
  std::ifstream in(file);
  in.imbue(std::locale::classic());
  PresetLibrary loaded;
  std::string header;
  int cats=0, count=0;
  if (!(in>>header>>loaded.nextId_>>cats>>count) || header!=libraryHeader || cats<2 || cats>categoryLimit ||
      count<int(patches.size()) || count>presetLimit || loaded.nextId_<=int(patches.size())) return false;
  for (int i=2;i<cats;++i) {
    std::string name;
    if (!(in>>std::quoted(name)) || loaded.addCategory(name)<0) return false;
  }
  loaded.presets_.clear();
  std::unordered_set<int> ids;
  for (int i=0;i<count;++i) {
    LibraryPreset p{};
    if (!(in>>p.id>>p.category>>p.favorite) || p.id<=0 || p.id>=loaded.nextId_ ||
        !ids.insert(p.id).second || !loaded.validCategory(p.category)) return false;
    if (p.factory()) {
      if (p.category!=FactoryPresets) return false;
      p.name=patches[p.id-1].name;
      p.values=patches[p.id-1].p;
    } else if (p.category==FactoryPresets || !(in>>std::quoted(p.name)) || p.name.empty() ||
               cleanName(p.name)!=p.name || !readValues(in,p.values)) return false;
    loaded.presets_.push_back(std::move(p));
  }
  if (!(in>>std::ws).eof()) return false;
  for (int i=1;i<=int(patches.size());++i) if (!ids.contains(i)) return false;
  *this=std::move(loaded);
  return true;
}

PresetLibrary::SaveResult PresetLibrary::save(const fs::path& file, const PresetLibrary& previous) const {
  static std::mutex writeMutex;
  const std::lock_guard lock(writeMutex);
  PresetLibrary disk;
  if (!disk.load(file)) return SaveResult::Error;
  if (disk!=previous) return SaveResult::Changed;
  std::error_code ec;
  if (!file.parent_path().empty()) fs::create_directories(file.parent_path(),ec);
  if (ec) return SaveResult::Error;
  auto temp=file;
  const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
  temp+="."+std::to_string(stamp)+"-"+std::to_string(std::random_device{}())+".tmp";
  std::ofstream out(temp,std::ios::trunc);
  out.imbue(std::locale::classic());
  out << libraryHeader << ' ' << nextId_ << ' ' << categories_.size() << ' ' << presets_.size() << '\n';
  out << std::setprecision(std::numeric_limits<float>::max_digits10);
  for (int i=2;i<int(categories_.size());++i) out << std::quoted(categories_[i]) << '\n';
  for (const auto& p : presets_) {
    out << p.id << ' ' << p.category << ' ' << p.favorite;
    if (p.factory()) out << '\n';
    else { out << ' ' << std::quoted(p.name) << ' '; writeValues(out,p.values); }
  }
  out.close();
  if (out) {
    fs::rename(temp,file,ec);
    if (!ec) return SaveResult::Saved;
  }
  fs::remove(temp,ec);
  return SaveResult::Error;
}

bool PresetLibrary::importPatch(const fs::path& file, Params& values) {
  std::ifstream in(file);
  in.imbue(std::locale::classic());
  std::string header;
  Params imported{};
  if (!(in>>header) || header!=patchHeader || !readValues(in,imported) || !(in>>std::ws).eof()) return false;
  values=imported;
  return true;
}

bool PresetLibrary::exportPatch(const fs::path& file, const Params& values) {
  if (!validValues(values)) return false;
  std::ofstream out(file);
  out.imbue(std::locale::classic());
  out << patchHeader << '\n' << std::setprecision(std::numeric_limits<float>::max_digits10);
  writeValues(out,values);
  out.close();
  return bool(out);
}
}
