# tenchu-nx

Buy me a coffee, and support my next project, Thanks

https://ko-fi.com/ipungsx | https://saweria.co/ipungsx

Tenchu Z (Xbox 360, FromSoftware / K2 / Microsoft Game Studios, 2006) ported to the Nintendo Switch as a homebrew NRO. This is a static recompilation, not an emulator: PowerPC code from `default.xex` is recompiled to C++ with [ReXGlue](https://github.com/rexglue/rexglue-sdk) v0.10.0 and built on [rexglue-sdk-nx](https://github.com/nx-mod/rexglue-sdk-nx) with a deko3d renderer.

The project structure, build scripts, and SDK patch series build on [condemned-nx](https://github.com/ipungsx/condemnedCOx360-Port-Switch).

> [!NOTE]
> You must supply your own legally obtained retail Xbox 360 copy of Tenchu Z. This repository does not include game assets, disc data, or `default.xex`.

## Status (v0.5.0)

Work in progress, running on Nintendo Switch hardware at ~30 FPS across menus, character creation, village hub, tutorial, mission select, and Mission 1 gameplay. Debug shortcuts, shader dumping, and automatic frame captures are disabled by default (`TZ_DEPURACION=OFF`).

<p align="center">
  <img src="docs/preview_title.jpg" alt="Tenchu Z title screen on Nintendo Switch" width="400" />
  <img src="docs/preview_gameplay.jpg" alt="Tenchu Z Mission 1 gameplay on Nintendo Switch" width="400" />
</p>

| Area | State |
|---|---|
| Disc extraction (`tenchu/tools/stage_sd.py`) | Extracts retail XISO (2,131 files, 4.70 GiB) |
| Static recompilation | 15,861 functions across 104 C++ units; all unresolved branch/call splits resolved automatically by `codegen.sh` |
| Threading (`sdk-patches/0035`, `0038`) | Switch thread reaper and isolated stack pool fix Horizon OS thread/stack exhaustion |
| deko3d rendering (`sdk-patches/0036`-`0042`) | Predicated tiling merge with bounds check, vertical tiles, tile-switch depth clear, 560-wide shadow depth tiles, and fuzzy alpha test for skin meshes |
| Shaders (`shaders/`) | Xenos microcode -> HLSL -> SPIR-V -> DKSH cache (`tz_shaders.dslib` + `shadercache_dksh.bin`) |
| Known limits | Further mission gameplay and late-stage areas still need hardware testing |

## SD Card Layout (Release v0.5.0)

Place the release files and your extracted game files under `/switch/tenchu-nx/` on the SD card:

```text
/switch/tenchu-nx/
  tenchu.nro
  tz_shaders.dslib
  shadercache_dksh.bin
  game/                  # extracted from your retail Tenchu Z disc via stage_sd.py
```

## Repo Layout

| Folder | Contents |
|---|---|
| `tenchu/` | CMake project, Switch glue (`src/`), codegen manifest (`recomp/`), helper scripts (`tools/`), and SDK patches (`sdk-patches/`) |
| `shaders/` | Shader pipeline : Xenos microcode -> HLSL -> SPIR-V -> `.dslib` and DKSH cache |
| `sdk/` | Submodule pointing to `rexglue-sdk-nx` (`switch` branch) |
| `toolchain/` | Scripts to build devkitA64 and libnx from source |
| `tools/switch/cmake/` | `switch-devkitA64.cmake` toolchain file |

## Building from Source

```bash
python3 tenchu/tools/stage_sd.py "Tenchu Z.iso" -o game
LD_LIBRARY_PATH=$PWD/tenchu/out/host-sdk/out/linux-amd64 tenchu/tools/codegen.sh game/default.xex
tenchu/tools/build_linux.sh
```

Output binary: `tenchu/out/sw/tenchu.nro`.

If you edit `tenchu/recomp/tenchu_manifest.toml.in`, rerun `codegen.sh` so `tenchu_manifest.toml` is regenerated from the template.

## Credits

Built on [condemned-nx](https://github.com/ipungsx/condemnedCOx360-Port-Switch) (ipungsx), [ReXGlue](https://github.com/rexglue/rexglue-sdk) (Tom Clay and contributors, based on Xenia), [rexglue-sdk-nx](https://github.com/nx-mod/rexglue-sdk-nx) (nx-mod), NFSMW-NX (StevensND), XenosRecomp (hedge-dev), SwitchWakerHD's uam (centollOS), devkitPro, switchbrew, Atmosphere, and FFmpeg. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Legal

Unofficial fan port with no affiliation to FromSoftware, K2, Acquire, Microsoft, or Ubisoft. "Tenchu" is a trademark of its respective owner.

You must provide your own legally obtained copy of the game. Running homebrew on a Nintendo Switch requires custom firmware, which is not supported by Nintendo and carries console ban risk.

Source code is licensed under GPL-3.0 (see [LICENSE](LICENSE)). SDK patches follow the SDK's BSD-3-Clause license, and shader translator changes follow MIT.
