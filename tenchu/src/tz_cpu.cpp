// tenchu - the recompiled code's "interrupts off" regions and the first lines of the log.
// From ds2-nx's ds2_cpu.cpp, without its EA-engine hooks (Tenchu Z is LithTech; its hooks will come from profiling).

#include "tenchu_pch.h"

#include <rex/cvar.h>
#include <rex/logging.h>

#include "tz_cpu.h"

#if defined(__SWITCH__)
#include <switch.h>
#endif

REXCVAR_DECLARE(bool, switch_atajos_depuracion);  // the SDK's ZL + ZR shortcuts

REXCVAR_DEFINE_BOOL(tz_msr_cerrojo_global, false, "DI",
                    "mtmsrd regions of the recompiled code as one process-wide mutex, as the codegen makes them. "
                    "false = per-thread state (the atomics are already compare-and-swap)");

namespace cco::cpu {

void Configurar() {
#if !TZ_DEPURACION
  if (REXCVAR_GET(switch_atajos_depuracion)) {
    REXCVAR_SET(switch_atajos_depuracion, false);
    REXLOG_INFO("[cpu] switch_atajos_depuracion ignored: release build (FPS counter only)");
  }
#endif
  ppc_msr_cerrojo_global_() = REXCVAR_GET(tz_msr_cerrojo_global);
  REXLOG_INFO("[cpu] mtmsrd regions: {}", ppc_msr_cerrojo_global_() ? "global mutex (codegen)" : "per thread");
}

void InformarSistema() {
#if defined(__SWITCH__)
  const u32 hos = hosversionGet();
  const bool aplicacion = appletGetAppletType() == AppletType_Application;
  REXLOG_INFO("tenchu-nx {} (commit {}), firmware {}.{}.{}{}, {}, {}", TZ_VERSION, TZ_COMMIT, HOSVER_MAJOR(hos),
              HOSVER_MINOR(hos), HOSVER_MICRO(hos), hosversionIsAtmosphere() ? " (Atmosphere)" : "",
              aplicacion ? "title takeover" : "APPLET MODE",
              appletGetOperationMode() == AppletOperationMode_Handheld ? "handheld" : "docked");
  if (!aplicacion) {
    REXLOG_WARN("tenchu-nx: started as an applet (from the album?): not enough memory. Start any game while "
                "holding R and open the Homebrew Menu from there");
  }
#else
  REXLOG_INFO("tenchu-nx {} (commit {})", TZ_VERSION, TZ_COMMIT);
#endif
}

}  // namespace cco::cpu

// The PCH declares the check hook of patch_local_regs.py; that pass is off in this port for now.
extern "C" void tz_regcheck_fail(const char*, const char*, int, const char*, const uint64_t*, const PPCContext*) {}

// Diagnostic hook for DiskErrorUIJob spawner (sub_82E5BFE8)
REX_EXTERN(__imp__sub_82E5BFE8);
REX_EXTERN(sub_82E5BFE8) {
  static uint32_t n = 0;
  if (++n <= 10) {
    REXLOG_WARN("[dirtydisc] sub_82E5BFE8 called #{}: lr={:08X} r24={:08X} r29={:08X} r30={:08X} r31={:08X}",
                n, (uint32_t)ctx.lr, ctx.r24.u32, ctx.r29.u32, ctx.r30.u32, ctx.r31.u32);
  }
}
