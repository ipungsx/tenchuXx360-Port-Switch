// Host builds link no Switch-only TU, so the CVars and hooks defined there must exist here too.
#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(switch_contador_fps, false, "UI/Switch", "FPS counter");
REXCVAR_DEFINE_BOOL(switch_atajo_contador_fps, true, "UI/Switch", "FPS counter shortcut");
REXCVAR_DEFINE_INT32(switch_fsr1, 0, "UI/Switch", "FSR 1 mode");
REXCVAR_DEFINE_INT32(switch_escala_resolucion, 100, "UI/Switch", "Resolution scale");
REXCVAR_DEFINE_INT32(nfsmw_nativo_anisotropico, 0, "GPU", "Anisotropic filtering");
REXCVAR_DEFINE_DOUBLE(input_vibracion_fuerza, 1.0, "Input", "Vibration strength");
