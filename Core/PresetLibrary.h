#pragma once

#include "Presets.h"
#include <filesystem>
#include <string>
#include <vector>

namespace otherworld {
inline constexpr int AllPresets=-2, FavoritePresets=-1, FactoryPresets=0, UserPresets=1;
inline constexpr int PresetNameLimit=80;

struct LibraryPreset {
  int id, category;
  std::string name;
  Params values;
  bool favorite=false;
  bool factory() const { return id>0 && id<=int(patches.size()); }
  bool operator==(const LibraryPreset&) const = default;
};

class PresetLibrary {
public:
  enum class SaveResult { Saved, Changed, Error };
  PresetLibrary();
  const auto& categories() const { return categories_; }
  const auto& presets() const { return presets_; }
  const LibraryPreset* find(int id) const;
  std::vector<int> listed(int category) const;
  int addCategory(std::string name);
  bool removeCategory(int category);
  int addPreset(std::string name, int category, const Params& values);
  bool rename(int id, std::string name);
  bool remove(int id);
  bool move(int id, int category);
  bool reorder(int id, int anchor, bool after);
  bool toggleFavorite(int id);
  bool load(const std::filesystem::path& file);
  SaveResult save(const std::filesystem::path& file, const PresetLibrary& previous) const;
  bool operator==(const PresetLibrary&) const = default;

  static bool importPatch(const std::filesystem::path& file, Params& values);
  static bool exportPatch(const std::filesystem::path& file, const Params& values);
  static std::string cleanName(std::string name);

private:
  int index(int id) const;
  bool validCategory(int category) const;
  std::vector<std::string> categories_{"Factory","User"};
  std::vector<LibraryPreset> presets_;
  int nextId_=int(patches.size())+1;
};
}
