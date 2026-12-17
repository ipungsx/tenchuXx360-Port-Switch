// tenchu - exports achievement metadata from default.xex's XDBF to <user_data_root>/achievements/names.toml
// (adapted from fnxf_xiii's WriteNamesLocked() in renut_engine/gpu/backend/achievement_popup.cpp, GPL-3.0).

#include "tz_achievements.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>

#include <fmt/format.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/kernel_state.h>
#include <rex/system/util/xdbf_utils.h>
#include <rex/system/xcontent.h>
#include <toml++/toml.hpp>

namespace cco::achievements {

void WriteNames() {
  rex::system::KernelState* ks = rex::system::kernel_state();
  if (!ks || !ks->emulator()) {
    return;
  }
  const std::filesystem::path user_root = ks->emulator()->user_data_root();
  if (user_root.empty()) {
    return;
  }
  const rex::system::util::XdbfGameData db = ks->title_xdbf();
  if (!db.is_valid()) {
    return;
  }
  const auto entries = db.GetAchievements();
  if (entries.empty()) {
    return;
  }

  struct Lang {
    rex::system::XLanguage id;
    const char* key;
  };
  static constexpr Lang kLangs[] = {
      {rex::system::XLanguage::kEnglish, "english"},
      {rex::system::XLanguage::kGerman, "german"},
      {rex::system::XLanguage::kFrench, "french"},
      {rex::system::XLanguage::kSpanish, "spanish"},
      {rex::system::XLanguage::kItalian, "italian"},
  };

  toml::table root;
  root.insert("title_id", fmt::format("{:08X}", ks->title_id()));
  toml::array list;
  for (const auto& e : entries) {
    toml::table t;
    t.insert("id", int64_t(uint16_t(e.id)));
    t.insert("gamerscore", int64_t(uint16_t(e.gamerscore)));
    t.insert("flags", int64_t(uint32_t(e.flags)));
    for (const Lang& l : kLangs) {
      if (db.title(l.id).empty()) {
        continue;
      }
      t.insert(std::string("label_") + l.key, db.GetStringTableEntry(l.id, uint16_t(e.label_id)));
      t.insert(std::string("description_") + l.key, db.GetStringTableEntry(l.id, uint16_t(e.description_id)));
      t.insert(std::string("locked_") + l.key, db.GetStringTableEntry(l.id, uint16_t(e.unachieved_id)));
    }
    list.push_back(std::move(t));
  }
  root.insert("achievements", std::move(list));

  std::ostringstream text;
  text << "# The game's achievements (tenchu-nx writes this from default.xex at each start).\n\n"
       << root << "\n";

  const std::filesystem::path path = user_root / "achievements" / "names.toml";
  {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream old;
    if (in) {
      old << in.rdbuf();
    }
    if (in && old.str() == text.str()) {
      return;
    }
  }

  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  std::filesystem::path tmp = path;
  tmp += ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    out << text.str();
    if (!out.good()) {
      REXLOG_WARN("cco: could not write {}", tmp.string());
      return;
    }
  }
  std::filesystem::remove(path, ec);
  std::filesystem::rename(tmp, path, ec);
  REXLOG_INFO("cco: {} achievements written to {}{}", entries.size(), path.string(),
              ec ? " (rename failed: " + ec.message() + ")" : "");
}

}  // namespace cco::achievements
