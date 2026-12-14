# Gizlet PPSSPP v2.0 Runtime (runtime-ppsspp)

Package ID: `io.gizlet.runtime-ppsspp` (`kind = "runtime"`, Schema 3)

Shared `kind = "runtime"` PPSSPP v2.0 runtime (`io.gizlet.runtime-ppsspp`) built from pinned upstream PPSSPP v2.0 source with minimal SDL3 (KMSDRM/EGL/GLES/ALSA), reusing Gizlet OS `Runtime 1` (`20261208T000000Z` forky snapshot) without bundling duplicate `libc6`/Mesa/ALSA.

This revision uses FreeType and PNG from Runtime 1 in Gizlet OS v0.11.9 or later ([Gizlet OS #217](https://github.com/gizlet/os/pull/217)). Update the system before installing this release on an older card. SDL3 remains in the PPSSPP package.

## Handheld menus

Press **Fn** (the controller Guide button) for the Gizlet OS system menu. Press **L2** to open PPSSPP's pause menu and **R2** to fast-forward. The default keyboard pause keys are **Z** and **Escape**. The controller Back button remains PSP Select.

Starting with runtime 2.0.3, the runner removes the previous Guide binding from Pause when the game starts. Saved games and unrelated control entries stay in place. The SDL input handler also ignores Guide so opening the system menu while navigating PPSSPP does not send a Back action.
