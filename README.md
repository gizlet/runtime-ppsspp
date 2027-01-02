# Gizlet PPSSPP v2.0 Runtime (runtime-ppsspp)

Package ID: `io.gizlet.runtime-ppsspp` (`kind = "runtime"`, Schema 3)

Shared `kind = "runtime"` PPSSPP v2.0 runtime for PSP games and homebrew, built from pinned upstream PPSSPP v2.0 source against SDL3 (KMSDRM/EGL/GLES/Vulkan/ALSA). It reuses Gizlet OS `Runtime 1` for glibc, Mesa, ALSA, SDL3 (`libSDL3.so.0`), FreeType, libpng16 and all other shared system libraries instead of bundling them. The Debian forky snapshot in `third_party/debian/packages.json` follows gizlet/os `runtime/packages.json`.

Invariants for contributors: [AGENTS.md](AGENTS.md). Cross-repo runtime contract: [runtimes.md](https://github.com/gizlet/skill/blob/main/skills/gizlet-dev/references/runtimes.md).

## Using it in an app

A PSP homebrew app is a `kind = "app"` package that names this runtime as its `runner` and points `entry` at the content file (`.elf`, `.pbp`, `.iso` or `.cso`); no `args` are needed:

```toml
platform = "psp"

[[packages]]
target = "aarch64-unknown-linux-gnu"
tier = "lite"
runner = "github.com/gizlet/runtime-ppsspp"
entry = "rom/game.elf"
```

Gizlet OS then starts the runner as:

```sh
bin/launch run --dir=<app_dir> --entry=<relpath> --save=<save_dir> [-- <args...>]
```

`--entry` must be relative without `..`. The app directory is mounted read-only at `/game` and the save directory read-write at `/save` (PPSSPP's Memory Stick); PPSSPP runs as `PPSSPPSDL --fullscreen --pause-menu-exit --memstick=/save /game/<entry>` followed by any extra args. `bin/launch --help` and `--version` are the only other flags. The environment it reads and sets (including `/run/pipewire`, bound read-only when present, with `PIPEWIRE_*`/`SPA_PLUGIN_DIR` pointing into Runtime 1) is listed in [AGENTS.md](AGENTS.md).

## Handheld menus

Press **Fn** (the controller Guide button) for the Gizlet OS system menu. Press **L2** to open PPSSPP's pause menu and **R2** to fast-forward. The default keyboard pause keys are **Z** and **Escape** (fast-forward: **C** and **Tab**). The controller Back button is PSP Select.

At every launch the runner rewrites the managed entries of `[ControlMapping]` from the Gizlet OS input mapping, so Guide is never bound to Pause; saved games and unrelated control entries stay in place. The SDL input handler also ignores Guide, so opening the system menu while navigating PPSSPP does not send a Back action.

## What `runtime.sqfs` contains

- `bin/launch`: the static C runner (`app/launch.c`, `app/ppsspp_cfg.c`).
- `usr/lib/ppsspp/PPSSPPSDL` and its assets, compiled with `-march=armv8-a -mtune=cortex-a35 -O3 -flto=auto -fno-semantic-interposition -fomit-frame-pointer` (universal ARMv8-A ISA, link-time optimized and tuned for in-order Cortex-A35 scheduling). `SDL3_ttf` is linked statically; `libSDL3.so.0` and every other shared library resolve from Gizlet OS Runtime 1.
- `usr/share/gizlet-ppsspp/profiles/*.ini`: per-SoC default profiles (below).
- `usr/share/doc/{ppsspp,sdl3-ttf}/copyright`, plus empty mountpoints and `/etc` placeholders for the private namespace.

The build and the smoke test reject any library Runtime 1 already provides (including `libSDL2*` and `libSDL3*`); the full list is in [AGENTS.md](AGENTS.md).

## Upstream patches

It applies these patches onto pinned PPSSPP `v2.0` (`patches/`):

- Use the Gizlet Sans fonts from `GIZLET_FONT_DIR` (Runtime 1) as text fallbacks, and map the controller Guide button to nothing so Fn stays with Gizlet OS.
- Mount a copy-on-write `OverlayFileSystem` on read-only `host0:` directories (`patches/host0_writable_overlay.patch`), redirecting writes to `<memstick>/PSP/HOST0` with plain `.wh.*` whiteout markers so directory-based PSP homebrew can save configs/progress while `/game` stays strictly read-only.
- Disable desktop-only file/folder/image dialogs and `xdg-open` helpers on non-X11/Wayland Linux sessions (`patches/sdl_no_desktop_dialogs.patch`), fix `portable-file-dialogs` calling `exit(1)` instead of `_exit(1)` after `fork()` in a multi-threaded process, and gate missing UI browse/editor actions so KMSDRM sessions never freeze on CWCheat Browse or PSP Firmware (XMB).
- Enable Vulkan direct-to-display on SDL3 KMSDRM via `VK_KHR_display` and `VK_EXT_acquire_drm_display` (`patches/vulkan_display_kmsdrm.patch`), using `dlopen` for `libvulkan.so.1` and Runtime 1 ICDs via `VK_DRIVER_FILES` with zero `libvulkan`/`libdrm` `DT_NEEDED`.
- Upstream PPSSPP 2.0.1 / 2.0.2 Mali/OpenGL ES, Vulkan and low-core ARM performance and rendering fixes:
  - Skip fragment shader depth clamp (`gl_FragDepth`) on skinned draws when hardware depth clamp is unavailable (PPSSPP #23384 / `f1be663a`) and on flat draws at the depth limits when clip-space Z is `[0, W]` (PPSSPP #23413 / `6045e258`).
  - Stop interpolating Vulkan texture coordinates and colors at `centroid` (PPSSPP #23379 / `db369113`) and disable Vulkan MSAA when `vkCreateRenderPass2` is missing (`71332629`).
  - Copy color between distinct framebuffers with `glCopyTexSubImage2D` instead of `glCopyImageSubData` on OpenGL/GLES (PPSSPP #23464 / `9bb9b31b`).
  - Align `GLRRenderPassAction` with `Draw::RPAction` and hoist depth blits before passes that have not used depth yet (PPSSPP #23465 / `e097327b`).
  - Skip converting a reinterpreted framebuffer back when only read (PPSSPP #23395 / `97307c5e`), share one self-texturing copy across downscale strips (PPSSPP #23399 / `48bab982`), and keep periodic framebuffers recreated soon after decimation (`087badec`).
  - Software-clip curved patches only at the near plane when `clip_distance` is unavailable (PPSSPP #23449 / `876ca841`).
  - Mix SAS audio on the emulation thread by default and synchronize before channel mixing when threaded (PPSSPP #23416 / `0278d26b` and #23440 / `0b85bb79`).

## Per-SoC default profiles

`runtime.sqfs` ships PPSSPP default profiles under `/usr/share/gizlet-ppsspp/profiles/` (`default.ini`, `allwinner,sun50i-a133.ini`, `allwinner,sun50i-h700.ini`, `rockchip,rk3326.ini`, `rockchip,px30.ini`, `rockchip,rk3566.ini`). At launch, `bin/launch` reads the host Device Tree `compatible` list (`/sys/firmware/devicetree/base/compatible`, ordered most-specific board to SoC; `GIZLET_PPSSPP_COMPATIBLE` overrides it for testing), selects the first matching `<compatible>.ini` or falls back to `default.ini`, and applies its keys to `/save/PSP/SYSTEM/ppsspp.ini`.

For Allwinner A133 / A133P (Cortex-A53 + PowerVR GE8300 Zink/Mesa), Allwinner H700 (Cortex-A53 + Mali-G31 MP2), Rockchip RK3566 (Cortex-A55 + Mali-G52 MP2 Panfrost), and RK3326 / PX30 (Cortex-A35 + Mali-G31 Panfrost), the profile seeds `AnisotropyLevel = 0`, `VerticalSync = False`, `BloomHack = 2`, `DepthRasterMode = 1`, `FrameSkip = 1` and `AutoFrameSkip = True` alongside `GraphicsBackend = 0 (OPENGL)` and `InternalResolution = 1`. `default.ini` sets only the backend and resolution.

### One-time profile migration

`bin/launch` records the applied profile and revision (`<profile>:<revision>`, from `[GizletProfile]` `Revision`) in `/save/PSP/SYSTEM/.gizlet-profile`. When a save has no stamp or its stamp differs from the matched profile/revision, `bin/launch` migrates `ppsspp.ini` once before starting PPSSPP:

- Missing keys are seeded from the matched profile.
- Existing keys that still hold PPSSPP 2.0's untouched upstream defaults (`AnisotropyLevel = 4`, `VerticalSync = True`, `BloomHack = 0`, paired `FrameSkip = 0` with `AutoFrameSkip = False` in Revision 1, and `DepthRasterMode = 0` in Revision 2) are migrated only when they were introduced after the save's previously stamped revision of the same profile.
- Any key the user has customized (including either half of the `FrameSkip` / `AutoFrameSkip` pair or any setting reverted after an earlier profile revision) is left untouched.
- Once `.gizlet-profile` matches the current `<profile>:<revision>`, later launches only seed missing keys, so a setting changed inside PPSSPP always sticks.

## Build, test and package

The build is Bazel only and runs the same on macOS (libkrun) and `ubuntu-24.04-arm` CI:

```sh
./scripts/dev.sh build    # bazel build of bin/launch, runtime.sqfs, PPSSPP, SDL3 and sources
./scripts/dev.sh test     # bazel test //... and tests/package_test.py
./scripts/dev.sh package  # build, then write dist/
./scripts/dev.sh all      # test, build and package (the default)
./scripts/ci.sh           # dev.sh all, plus the non-root UID 20001 check on ARM64 Linux CI
```

`package` writes `dist/io.gizlet.runtime-ppsspp-<version>-aarch64-unknown-linux-gnu-lite.gzl` and, under `dist/sources/`, `<id>-<version>-NOTICE.md` and `<id>-<version>-source.tar` (upstream PPSSPP, SDL3 and SDL3_ttf, Debian glibc source and the `bin/launch` static-glibc relink bundle).
