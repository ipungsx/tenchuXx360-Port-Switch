// tenchu - dumps the shaders the ring loads, to build the shader library from.
//
// Tenchu Z's Direct3D is statically linked into the XEX, so there is no import to hook and no per-game address to
// find: the shaders are taken where the command processor already sees them. An IM_LOAD / IM_LOAD_IMMEDIATE of
// type 0 (VS) or 1 (PS) carries the microcode and the physical address of its container, and the library is keyed
// by exactly those two things.
//
// Writing is off unless dump_shaders.flag sits next to the NRO.

#include "tenchu_pch.h"

#include "tz_shaders.h"

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>

#include <xxhash.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

std::mutex g_mutex;
std::unordered_set<uint64_t> g_seen;
std::filesystem::path g_dir;
uint32_t g_written = 0;
bool g_checked = false;
bool g_enabled = false;

bool Enabled() {
  if (!g_checked) {
    std::error_code ec;
    g_enabled = std::filesystem::exists(rex::filesystem::GetExecutableFolder() / "dump_shaders.flag", ec);
    g_checked = true;
    if (g_enabled) REXLOG_INFO("[shaders] dumping to shaders_dump/");
  }
  return g_enabled;
}

// 'TZMD', version, stage, physical address, word count, bytes of the container kept after the microcode.
struct Cabecera {
  char magia[4];
  uint32_t version;
  uint32_t vertices;
  uint32_t fisica;
  uint32_t palabras;
  uint32_t posteriores;
};

}  // namespace

namespace cco::shaders {

void DumpMicrocode(bool vertices, uint32_t fisica, const uint8_t* crudo,
                   const std::vector<uint32_t>& microcodigo) {
  if (microcodigo.empty() || !Enabled()) return;
  std::lock_guard<std::mutex> lock(g_mutex);
  const uint64_t hash = XXH3_64bits(microcodigo.data(), microcodigo.size() * sizeof(uint32_t)) ^
                        microcodigo.size();
  if (!g_seen.insert(hash).second) return;
  if (g_dir.empty()) {
    g_dir = rex::filesystem::GetExecutableFolder() / "shaders_dump";
    std::error_code ec;
    std::filesystem::create_directories(g_dir, ec);
  }
  char nombre[96];
  std::snprintf(nombre, sizeof(nombre), "%s_%016llx_%08X.bin", vertices ? "vs" : "ps",
                static_cast<unsigned long long>(hash), fisica);
  const auto ruta = g_dir / nombre;
  std::error_code ec;
  if (std::filesystem::exists(ruta, ec)) return;
  FILE* f = std::fopen(ruta.string().c_str(), "wb");
  if (!f) return;
  Cabecera cab = {{'T', 'Z', 'M', 'D'}, 1, vertices ? 1u : 0u, fisica,
                  static_cast<uint32_t>(microcodigo.size()), 512u};
  std::fwrite(&cab, sizeof(cab), 1, f);
  std::fwrite(microcodigo.data(), sizeof(uint32_t), microcodigo.size(), f);
  // The container's physical half, which the microcode in the ring does not carry.
  if (crudo) std::fwrite(crudo, 1, cab.posteriores, f);
  std::fclose(f);
  ++g_written;
  if (g_written <= 4 || g_written % 50 == 0) {
    REXLOG_INFO("[shaders] {} written: {} ({} words, phys {:08X})", g_written, nombre, microcodigo.size(),
                fisica);
  }
}

}  // namespace cco::shaders
