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

#include <atomic>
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
std::atomic<bool> g_checked{false};
std::atomic<bool> g_enabled{false};

bool Enabled() {
#if !TZ_DEPURACION
  return false;
#else
  if (!g_checked.load(std::memory_order_acquire)) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_checked.load(std::memory_order_relaxed)) {
      std::error_code ec;
      const bool has_flag = std::filesystem::exists(rex::filesystem::GetExecutableFolder() / "dump_shaders.flag", ec);
      g_enabled.store(has_flag, std::memory_order_release);
      g_checked.store(true, std::memory_order_release);
      if (has_flag) REXLOG_INFO("[shaders] dumping to shaders_dump/");
    }
  }
  return g_enabled.load(std::memory_order_acquire);
#endif
}

// 'TZMD', version, stage, physical address, word count, bytes of the container kept after the microcode.
// Only for an IM_LOAD_IMMEDIATE, whose microcode never sat in a container in guest memory: it carries no
// constant or definition table, so ds_hlsl cannot translate it. Everything else is dumped as the container.
struct Cabecera {
  char magia[4];
  uint32_t version;
  uint32_t vertices;
  uint32_t fisica;
  uint32_t palabras;
  uint32_t posteriores;
};

constexpr uint32_t kMaxContenedor = 256 * 1024;

uint32_t LeerBE(const uint8_t* p) {
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

}  // namespace

namespace tz::shaders {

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

  // The container as it sits in guest memory is exactly what shaders/ds_hlsl reads, and it carries the constant
  // and definition tables the microcode alone does not. The 2005 containers are big-endian and self-describing
  // (virtual + physical is the whole thing), so the header is all that is needed to know how much to copy.
  std::vector<uint8_t> volcado;
  if (crudo) {
    const uint32_t firma = LeerBE(crudo);
    const uint32_t virtuales = LeerBE(crudo + 4);
    const uint32_t fisicos = LeerBE(crudo + 8);
    if (((firma & ~1u) == 0x102A0E00u || (firma & ~1u) == 0x102A1100u) && virtuales >= 24 && fisicos &&
        !(fisicos % 4) && virtuales + fisicos <= kMaxContenedor) {
      volcado.assign(crudo, crudo + virtuales + fisicos);
    }
  }
  if (volcado.empty()) {
    const Cabecera cab = {{'T', 'Z', 'M', 'D'}, 1, vertices ? 1u : 0u, fisica,
                          static_cast<uint32_t>(microcodigo.size()), 512u};
    const auto* inicio = reinterpret_cast<const uint8_t*>(&cab);
    volcado.insert(volcado.end(), inicio, inicio + sizeof(cab));
    inicio = reinterpret_cast<const uint8_t*>(microcodigo.data());
    volcado.insert(volcado.end(), inicio, inicio + microcodigo.size() * sizeof(uint32_t));
    // The container's physical half, which the microcode in the ring does not carry.
    if (crudo) volcado.insert(volcado.end(), crudo, crudo + cab.posteriores);
  }

  // Written aside and renamed: a guest that dies mid-write used to leave a 0-byte file behind, and the
  // exists() check above then treated it as a dumped shader forever.
  const std::string temporal = ruta.string() + ".parcial";
  FILE* f = std::fopen(temporal.c_str(), "wb");
  if (!f) return;
  const bool completo = std::fwrite(volcado.data(), 1, volcado.size(), f) == volcado.size();
  std::fclose(f);
  if (!completo) {
    std::remove(temporal.c_str());
    return;
  }
  std::filesystem::rename(temporal, ruta, ec);
  if (ec) return;
  ++g_written;
  if (g_written <= 4 || g_written % 50 == 0) {
    REXLOG_INFO("[shaders] {} written: {} ({} bytes, {} words, phys {:08X})", g_written, nombre,
                volcado.size(), microcodigo.size(), fisica);
  }
}

bool VolcadoActivo() { return Enabled(); }

bool AlternarVolcado() {
  const bool actual = Enabled();
  std::lock_guard<std::mutex> lock(g_mutex);
  const bool nuevo = !actual;
  if (nuevo) g_seen.clear();
  g_enabled.store(nuevo, std::memory_order_release);
  g_checked.store(true, std::memory_order_release);
  REXLOG_INFO("[shaders] runtime dump {}", nuevo ? "ENABLED -> shaders_dump/" : "DISABLED");
  return nuevo;
}

}  // namespace tz::shaders
