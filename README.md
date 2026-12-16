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
