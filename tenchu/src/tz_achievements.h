#pragma once

// Writes <user_data_root>/achievements/names.toml from the title's XDBF at startup so external launchers and tools can
// display achievement names, descriptions, locked text, and gamerscore next to the runtime's <TitleID>.toml.

namespace cco::achievements {

void WriteNames();

}  // namespace cco::achievements
