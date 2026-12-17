# tenchu-nx

Tenchu Z (Xbox 360, FromSoftware / Ubisoft, 2006) on the Nintendo Switch as a homebrew NRO. Not an emulator: the
game's PowerPC code is statically recompiled to C++ with [ReXGlue](https://github.com/rexglue/rexglue-sdk) v0.10.0
and built for the Switch on [rexglue-sdk-nx](https://github.com/nx-mod/rexglue-sdk-nx) with a deko3d renderer.

The project layout, build scripts and SDK patch series come from
[condemned-nx](https://github.com/ipungsx/condemnedCOx360-Port-Switch) (itself built on
[ds2-nx](https://github.com/VasilkovND/ds2-nx)), the only public example of this pipeline working end to end on
hardware. The game-specific pieces here — manifest, function lists, icon, naming — are Tenchu Z's.

> [!NOTE]
> You need your own copy of the game (the retail Xbox 360 disc). This repository contains no game data and no game
> code: the recompiled C++ is generated on your computer from your `default.xex`.

## Status

**0.2.0 — bring-up.** The game boots, mounts its disc, creates the D3D device and enters the render loop. It does
not draw a frame yet.

| Area | State |
|---|---|
| Disc extraction (`tools/stage_sd.py`) | works on the retail XISO: 2131 files, 4.70 GiB |
| XEX analysis and codegen | 16 302 functions -> 104 sources, 108 MB of C++ |
| CRT setjmp/longjmp | **fixed** — see *Bring-up log* |
| Switch glue (`src/tz_*.cpp`) | renamed from the condemned-nx base; game-specific parts still stubs |
| deko3d renderer (`src/tz_gpu.cpp`) | inherited; render-target format 0 is not mapped yet |
| Shader library (`shaders/`) | toolchain present; 5 shaders captured, none compiled into a `.dslib` |
| NRO build | 33 980 848 bytes, boots to the render loop |

## Layout

| Folder | Contents |
|---|---|
| `tenchu/` | The game project: CMake, Switch glue (`src/`), codegen manifest (`recomp/`), scripts (`tools/`), SDK patches |
| `shaders/` | Shader toolchain from ds2-nx: Xenos microcode -> HLSL -> SPIR-V -> shader library and DKSH cache |
| `sdk/` | **Submodule** -> `rexglue-sdk-nx` (`switch` branch). Not vendored here |
| `toolchain/` | `build_devkita64.sh`: devkitA64 from its GitHub sources, for machines that cannot reach devkitpro.org |
| `tools/switch/cmake/` | `switch-devkitA64.cmake`, the CMake toolchain file |

## Build

```
python3 tenchu/tools/stage_sd.py "Tenchu Z.iso" -o game   # extract your disc
tenchu/tools/codegen.sh game/default.xex                  # recompile it (~8 min, 108 MB of C++)
tenchu/tools/build_linux.sh                               # -> tenchu/out/sw/tenchu.nro
```

`codegen.sh` needs the host `rexglue` binary to find its shared library:

```
LD_LIBRARY_PATH=$PWD/tenchu/out/host-sdk/out/linux-amd64 tenchu/tools/codegen.sh game/default.xex
```

If you change `tenchu/recomp/tenchu_manifest.toml.in`, remember that `codegen.sh` regenerates
`tenchu_manifest.toml` from it with `sed` — edit the `.in`, not the generated file.

## Bring-up log

What the pipeline actually reports, so the next person does not start from zero:

```
default.xex
  Title ID: 465307D7
  Media ID: 7A0ADB06

  phase  default.xex: Register / Scan / Discover / GapFill / Validate / Write
Done in 6.2s (incremental).
Done: 104 sources
```

### The crash that looked like a null pointer

The first playable build died on a guest access violation, `ldr w1,[x2]` with `x2` derived from a zeroed register,
three call layers below the actual bug. The chain was:

```
sub_8247F9D0    state machine, r31 = this (valid)
 └ sub_8247F8E8    stream reader, calls vtable[2] to refill
    └ sub_82458C48   ends on `bl 0x826578C0` — no epilogue at all
       └ sub_826578C0   `ld r1,144(r7)` … `blr`
```

`0x826578C0` is the MSVC CRT **longjmp**. The game does a `setjmp`/`longjmp` round trip, and the recompiler emitted
it as an ordinary call. A C++ `return` cannot follow a longjmp, so the guest stack jumped by `+0x260`, `r31` was
replaced with stack garbage, and the next load read guest `0x1A4`.

The fix is configuration, not code. Both halves of the pair are declared in the manifest:

```toml
[entrypoint]
setjmp_address = 0x82657B00   # stores f14-f31@0x00-0x88, r1@0x90, r13-r31@0x98-0x128, lr@0x134
longjmp_address = 0x826578C0  # restores that block, ld r1,144(r7), blr
```

With those set, ReXGlue emits `ppc_setjmp`/`ppc_longjmp` at the call sites and the four round trips the game makes
during startup complete cleanly.

### Known recompiler artifact

25 functions in the generated tree open a `stwu` frame and contain no `return;` at all — every one ends on a call to
a terminator (`KeBugCheck`, `ExTerminateThread`, `XamLoaderTerminateTitle`, `0x826578C0`). They are the compiler's
noreturn paths. If one of them runs, the guest was already dying; do not "fix" them by synthesising an epilogue.

### Open problems

1. `draw: render target 0 format 0 not supported or not mapped` — the deko3d layer has no mapping for the guest's
   render-target format, so every draw is rejected.
2. `svcBreak Panic result 0xcb59` after repeated `unimplemented svc 0x31 GetResourceLimitCurrentValue` — a guest
   abort inside `sub_8281A8C8`, reached from the `0x8255`-`0x8257` framework region.
3. Shader library empty: five shaders captured so far (`vs_*`, `ps_*` microcode plus containers), none translated.

## Credits

Everything here stands on condemned-nx (ipungsx), ds2-nx (VasilkovND) and the projects they credit: ReXGlue (Tom
Clay and contributors, built on Xenia), rexglue-sdk-nx (nx-mod), NFSMW-NX (StevensND), XenosRecomp (hedge-dev),
SwitchWakerHD's uam (centollOS), devkitPro and switchbrew, Atmosphère, FFmpeg. See
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Legal

Unofficial fan port with no affiliation to FromSoftware, Ubisoft or Acquire. "Tenchu" is a trademark of its owner.
You provide your own legally obtained copy of the game. No prebuilt files are distributed: the NRO contains code
recompiled from the game, so it is made on your own computer from your copy. Running homebrew requires custom
firmware, which violates Nintendo's terms and can get a console banned.

Source code is under the GPL-3.0 license (see [LICENSE](LICENSE)), as ds2-nx. The SDK changes are under the SDK's
BSD-3-Clause license, and the shader translator changes under MIT.
