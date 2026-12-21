// tenchu - Tenchu Z (Xbox 360) on the Nintendo Switch.
//
// Based on ds2-nx's deadspace2/src/ds2_app.h (itself from halo3-nx).
//
// Where the game is, next to the NRO (sdmc:/switch/tenchu-nx/ on the console):
//   game/     the extracted disc: default.xex, default.archcfg, autoexec.cfg, Layer0.Arch00, Layer1.Arch00,
//             StartupAssets/   (tools/stage_sd.py makes it from your ISO)
//
// One disc, no title update: the recompiled code is the retail default.xex (Title ID 534507D2, version 0.0.0.2).

#pragma once

#include "tz_achievements.h"
#include "tz_menu.h"
#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>
#include <rex/system.h>
#include <rex/ui/overlay/achievement_notification.h>

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>

#include "tz_cpu.h"
#if TZ_DEKO3D
#include "tz_gpu.h"
#endif

#if defined(__SWITCH__)
#include <rex/ui/switch_apm.h>
#endif

// Handheld GPU clock through Horizon's own performance profiles (not an overclock), as ds2-nx and ds3-nx do.
REXCVAR_DEFINE_INT32(tz_gpu_portatil_mhz, 460, "DI",
                     "GPU in handheld mode through Horizon's performance profiles: 460 or 384 MHz; 0 = leave it "
                     "(307.2 MHz stock)")
    .range(0, 460);

REXCVAR_DEFINE_STRING(tz_game_dir, "", "DI", "Extracted disc folder. Empty: game/ next to the executable.");
REXCVAR_DEFINE_BOOL(tz_single_tile, true, "DI",
                    "Use built-in 1280x720 single-tile 1x mode instead of 2xMSAA horizontal split");

class TenchuApp : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<TenchuApp>(new TenchuApp(ctx, "tenchu", PPCImageConfig));
  }

 protected:
#if TZ_DEKO3D
  // No Xenos emulation plugin in the deko3d build: tz_gpu.cpp answers the game's Direct3D and reads its ring.
  void OnPreSetup(rex::RuntimeConfig& config) override {
    if (!config.graphics) config.graphics = tz::gpu::CreateGraphicsSystem();
  }
#endif

  // game_data_root is the folder with default.xex: game/ next to the NRO (or tz_game_dir).
  void OnConfigurePaths(rex::PathConfig& paths) override {
    if (!paths.game_data_root.empty()) return;
    std::error_code ec;
    if (const std::string flag = REXCVAR_GET(tz_game_dir); !flag.empty()) {
      paths.game_data_root = flag;
      return;
    }
    const auto folder = rex::filesystem::GetExecutableFolder();
    if (folder.empty()) return;
    for (const auto& candidate : {folder / "game", folder / "disc1", folder}) {
      if (std::filesystem::is_regular_file(candidate / "default.xex", ec)) {
        paths.game_data_root = candidate;
        return;
      }
    }
  }

  void OnPostInitLogging() override {
    tz::cpu::InformarSistema();
    tz::menu::CargarOpciones();  // the options menu's saved choices, over tz.toml (before the cvars are final)
    DefaultFlag("input_vibracion", "true");
    DefaultFlag("input_vibracion_fuerza", "0.5");
#if !TZ_DEKO3D
    DefaultFlag("gpu_plugin", "xenos");
#endif
  }

  void OnLoadXexImage(std::string& xex_image) override {
    std::error_code ec;
    const auto root = game_data_root();
    for (const char* f : {"DATA", "default.xex"}) {
      if (!std::filesystem::exists(root / f, ec)) {
        Fail(std::string("tenchu: ") + f + " is missing from " + root.string() +
             " (extract the whole disc with tools/stage_sd.py)");
      }
    }
    REXLOG_INFO("tenchu: disc at {}; loading {}", root.string(), xex_image);
  }

  void OnPreLaunchModule() override {
    tz::cpu::Configurar();
    tz::menu::Instalar();
#if TZ_DEKO3D
    // deko3d already renders at 1x, so switching MultiSampleType (0x829BF1C8) from 2xMSAA to 0 lets Tenchu Z pick
    // its built-in single-tile 1280x720 table entry at 0x82A28800, halving scene draws/resolves and removing the x=640 seam.
    if (REXCVAR_GET(tz_single_tile) && runtime() && runtime()->memory()) {
      auto* mem = runtime()->memory();
      auto* msaa_ptr = mem->TranslateVirtual<uint32_t*>(0x829BF1C8u);
      auto* entry0 = mem->TranslateVirtual<uint32_t*>(0x82A28800u);
      if (msaa_ptr && entry0) {
        const uint32_t msaa = __builtin_bswap32(*msaa_ptr);
        const uint32_t tile_count = __builtin_bswap32(entry0[0]);
        const uint32_t tile_x2 = __builtin_bswap32(entry0[5]);
        const uint32_t tile_y2 = __builtin_bswap32(entry0[6]);
        if (msaa == 1 && tile_count == 1 && tile_x2 == 1280 && tile_y2 == 720) {
          *msaa_ptr = 0;
          std::memcpy(mem->TranslateVirtual<uint8_t*>(0x82A2884Cu), entry0, 76);
          REXLOG_INFO("[gpu] single-tile 1x enabled (0x829BF1C8: 1 -> 0, entry0/1 1 tile {}x{})", tile_x2, tile_y2);
        } else {
          REXLOG_INFO("[gpu] single-tile 1x skipped (msaa={}, entry0 count={} {}x{})", msaa, tile_count, tile_x2, tile_y2);
        }
      }
    }
#endif
#if defined(__SWITCH__)
    if (const int32_t mhz = REXCVAR_GET(tz_gpu_portatil_mhz); mhz > 0) {
      RexSwitchApmPedirGpuMhz(mhz);
      RexSwitchApmAplicar();
    }
#endif
  }

  void OnPostLaunchModule(rex::system::XThread* thread) override {
    (void)thread;
    tz::achievements::WriteNames();
  }

  // No achievement toast: on the Switch it moves presentation to the UI thread (ds2-nx, ds3-nx).
  std::unique_ptr<rex::ui::AchievementNotificationDialog> CreateAchievementNotificationDialog() override {
    return nullptr;
  }

 private:
  static void DefaultFlag(const char* name, const char* value) {
    if (!rex::cvar::GetFlagInfo(name) || rex::cvar::GetFlagSource(name) != rex::cvar::Source::kDefault) return;
    rex::cvar::SetFlagByName(name, value);
  }

  [[noreturn]] static void Fail(const std::string& msg) {
    REXLOG_ERROR("{}", msg);
    rex::ShowSimpleMessageBox(rex::SimpleMessageBoxType::Error, msg);
    rex::FlushLogging();
    std::_Exit(1);
  }
};
