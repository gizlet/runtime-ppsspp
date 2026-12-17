# Gizlet PPSSPP v2.0 Runtime (runtime-ppsspp)

Package ID: `io.gizlet.runtime-ppsspp` (`kind = "runtime"`, Schema 3)

Shared `kind = "runtime"` PPSSPP v2.0 runtime (`io.gizlet.runtime-ppsspp`) built from pinned upstream PPSSPP v2.0 source with minimal SDL3 (KMSDRM/EGL/GLES/ALSA), reusing Gizlet OS `Runtime 1` (`20261208T000000Z` forky snapshot) without bundling duplicate `libc6`/Mesa/ALSA.

This revision uses FreeType and PNG from Runtime 1 in Gizlet OS v0.11.9 or later ([Gizlet OS #217](https://github.com/gizlet/os/pull/217)). Update the system before installing this release on an older card. SDL3 remains in the PPSSPP package.

## Handheld menus

Press **Fn** (the controller Guide button) for the Gizlet OS system menu. Press **L2** to open PPSSPP's pause menu and **R2** to fast-forward. The default keyboard pause keys are **Z** and **Escape**. The controller Back button remains PSP Select.

Starting with runtime 2.0.3, the runner removes the previous Guide binding from Pause when the game starts. Saved games and unrelated control entries stay in place. The SDL input handler also ignores Guide so opening the system menu while navigating PPSSPP does not send a Back action.

## Upstream 2.0.1 backports (2.0.4)

Starting with runtime 2.0.4, the build backports upstream PPSSPP 2.0.1 Mali/OpenGL ES and low-core ARM performance and rendering fixes onto pinned `v2.0`:

- Skip fragment shader depth clamp (`gl_FragDepth`) on skinned draws when hardware depth clamp is unavailable (PPSSPP #23384 / `f1be663a`).
- Copy color between distinct framebuffers with `glCopyTexSubImage2D` instead of `glCopyImageSubData` on OpenGL/GLES (PPSSPP #23464 / `9bb9b31b`).
- Align `GLRRenderPassAction` with `Draw::RPAction` and hoist depth blits before passes that have not used depth yet (PPSSPP #23465 / `e097327b`).
- Software-clip curved patches only at the near plane when `clip_distance` is unavailable (PPSSPP #23449 / `876ca841`).
- Mix SAS audio on the emulation thread by default and synchronize before channel mixing when threaded (PPSSPP #23416 / `0278d26b` and #23440 / `0b85bb79`).

## Per-SoC default profiles & Cortex-A35 tuning (2.0.5)

Starting with runtime 2.0.5, `runtime.sqfs` ships per-SoC/board PPSSPP default profiles under `/usr/share/gizlet-ppsspp/profiles/` (`default.ini`, `rockchip,rk3326.ini`, `rockchip,px30.ini`). At launch, `bin/launch` reads the host Device Tree `/sys/firmware/devicetree/base/compatible` list (ordered most-specific board to SoC, overridable with `GIZLET_PPSSPP_COMPATIBLE` for testing), selects the first matching `<compatible>.ini` or falls back to `default.ini`, and applies keys only when missing from `/save/PSP/SYSTEM/ppsspp.ini` so user changes made inside PPSSPP are always preserved.

For RK3326 / PX30 (Cortex-A35 + Mali-G31 Panfrost), `rockchip,rk3326.ini` seeds `AnisotropyLevel = 0`, `VerticalSync = False`, `BloomHack = 2`, `FrameSkip = 1`, and `AutoFrameSkip = True` alongside `GraphicsBackend = 0 (OPENGL)` and `InternalResolution = 1`. PPSSPP is also compiled with `-march=armv8-a -mtune=cortex-a35 -O3` (universal ARMv8-A ISA, tuned for in-order Cortex-A35 scheduling).

## Automatic one-time profile migration (2.0.6)

Starting with runtime 2.0.6, `bin/launch` records the applied profile and revision (`<profile>:<revision>`, from `[GizletProfile]` `Revision`) in `/save/PSP/SYSTEM/.gizlet-profile`. When an existing save has no `.gizlet-profile` stamp yet (for example, saves created under 2.0.4 or earlier) or its stamp differs from the matched profile/revision, `bin/launch` runs a one-time migration before starting PPSSPP:

- Missing keys are seeded from the matched profile.
- Existing keys that still hold PPSSPP 2.0's untouched upstream defaults (`AnisotropyLevel = 4`, `VerticalSync = True`, `BloomHack = 0`, and paired `FrameSkip = 0` with `AutoFrameSkip = False`) are upgraded to the matched profile's defaults.
- Any key already customized by the user (including either half of the `FrameSkip` / `AutoFrameSkip` pair) is preserved untouched.
- Once `.gizlet-profile` matches the current `<profile>:<revision>`, subsequent launches never re-migrate those keys, so reverting any setting inside PPSSPP always sticks.
