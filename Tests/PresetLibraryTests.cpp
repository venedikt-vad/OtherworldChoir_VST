#include "PresetLibrary.h"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace otherworld;
namespace fs=std::filesystem;

void check(bool pass,const char* message) {
  if (!pass) { std::cerr << message << '\n'; std::exit(1); }
}

int main(int argc,char** argv) {
  check(argc==2,"Expected a legacy .owc fixture");
  const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
  const auto root=fs::temp_directory_path()/("otherworld-preset-test-"+std::to_string(stamp));
  const auto file=root/"library.txt", patchFile=root/"export.owc";
  PresetLibrary original;
  check(original.load(file) && original.listed(FactoryPresets).size()==patches.size(),"Missing library did not seed factory presets");
  auto edited=original;
  const int category=edited.addCategory(" My Choirs ");
  check(category>=2 && edited.addCategory("my choirs")==-1,"Category validation failed");
  auto values=defaults();
  values[Vowel]=1.23f;
  const int saved=edited.addPreset("Edited choir",category,values);
  Params imported{};
  check(PresetLibrary::importPatch(fs::u8path(argv[1]),imported),"Existing .owc could not be imported");
  const int broughtIn=edited.addPreset("Legacy preset",UserPresets,imported);
  check(saved && broughtIn && edited.move(broughtIn,category) && edited.reorder(broughtIn,saved,false),"Move or reorder failed");
  check(edited.rename(saved,"Choir \"A\" \\ Take 2") && edited.toggleFavorite(saved) && edited.toggleFavorite(1),"Rename or favorite failed");
  check(!edited.remove(1) && edited.reorder(1,2,true) && !edited.reorder(1,2,true),"Factory protection or reorder failed");
  check(edited.save(file,original)==PresetLibrary::SaveResult::Saved,"First save failed");

  PresetLibrary reopened;
  check(reopened.load(file) && reopened==edited,"Library did not survive reopening");
  check(reopened.categories()[category]=="My Choirs" && reopened.listed(category)==std::vector<int>{broughtIn,saved},"Category/order did not persist");
  check(reopened.listed(FavoritePresets)==std::vector<int>{1,saved} && reopened.find(saved)->values==values,"Favorite or values did not persist");
  check(original.save(file,original)==PresetLibrary::SaveResult::Changed,"A stale editor overwrote the library");
  check(reopened.remove(saved) && reopened.save(file,edited)==PresetLibrary::SaveResult::Saved,"Delete could not replace existing library");
  check(edited.load(file) && edited.find(saved)==nullptr && edited.find(broughtIn),"Deletion did not persist");

  const auto beforeCategoryDelete=edited;
  const int later=edited.addCategory("Later category");
  const int laterPreset=edited.addPreset("Keep my category",later,values);
  check(laterPreset && !edited.removeCategory(UserPresets) && !edited.removeCategory(FactoryPresets) &&
        !edited.removeCategory(AllPresets) && !edited.removeCategory(FavoritePresets),"Built-in category protection failed");
  check(edited.toggleFavorite(broughtIn) && edited.removeCategory(category) &&
        edited.save(file,beforeCategoryDelete)==PresetLibrary::SaveResult::Saved,"Category deletion could not be saved");
  check(reopened.load(file) && reopened==edited && reopened.listed(UserPresets)==std::vector<int>{broughtIn} &&
        reopened.find(broughtIn)->favorite && reopened.find(broughtIn)->values==imported &&
        reopened.categories()[category]=="Later category" && reopened.listed(category)==std::vector<int>{laterPreset},
        "Category deletion lost presets or broke surviving categories");

  Params roundTrip{};
  check(PresetLibrary::exportPatch(patchFile,values) && PresetLibrary::importPatch(patchFile,roundTrip) && roundTrip==values,
        "Export/import did not round-trip parameters");
  std::ofstream(patchFile) << "OtherworldChoir-2\n123";
  check(!PresetLibrary::importPatch(patchFile,roundTrip) && roundTrip==values,"Invalid patch changed current parameters");
  std::ofstream(file) << "OtherworldChoir-Library-1 40 0 0";
  check(!edited.load(file) && edited==reopened && edited.save(file,reopened)==PresetLibrary::SaveResult::Error,
        "Corrupt library was accepted or overwritten");
  fs::remove_all(root);
}
