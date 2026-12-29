# Third-Party Notices

This package distributes **io.gizlet.runtime-ppsspp** (`PPSSPP Runtime`), a
standalone emulator runtime for Gizlet OS built on upstream PPSSPP 2.0 and SDL3.

Corresponding source code (including build recipes, patches, upstream archives,
and Debian source package versions) is published alongside each release as
`io.gizlet.runtime-ppsspp-<version>-source.tar`.

## Components

### PPSSPP 2.0
- Upstream: <https://github.com/hrydgard/ppsspp> (release `v2.0`)
- License: GNU General Public License v2.0 or later (`GPL-2.0-or-later`), with
  vendored FFmpeg 3.0.2 subset under `LGPL-2.1-or-later` and other permissively
  licensed third-party components in `ext/`.
- Full license text and FFmpeg notice are included in upstream source archive
  (`LICENSE.TXT`, `ext/ffmpeg/COPYING.LGPLv2.1`).

### SDL3 (`3.4.22`) ABI Headers & Static SDL3_ttf (`3.2.2`)
- Upstream: <https://github.com/libsdl-org/SDL> (`release-3.4.22`) and
  <https://github.com/libsdl-org/SDL_ttf> (`release-3.2.2`)
- License: `Zlib`
- `libSDL3.so.0` is supplied at run time by Gizlet OS Runtime 1 (never bundled
  in `runtime.sqfs`); SDL3 `3.4.22` is used only at build time for ABI headers
  and linking, while `libSDL3_ttf.a` is linked statically into `PPSSPPSDL`.

### Gizlet Runtime Launcher (`bin/launch`)
- Repository: <https://github.com/gizlet/runtime-ppsspp>
- License: GNU General Public License v2.0 or later (`GPL-2.0-or-later`)
- Statically linked against Debian `forky` `glibc` (`libc6-dev`, `LGPL-2.1-or-later`).
  Relocatable object files (`launch.o`, `ppsspp_cfg.o`), full C sources, and
  `relink.sh` are shipped under `relink/launch-relink.tar` inside the source
  archive alongside the exact Debian `glibc` source package so `bin/launch` can
  be relinked against modified `glibc` builds.

FreeType and PNG are supplied by Gizlet OS Runtime 1. Their notices are installed with the system runtime.

### Debian `forky` (`20261208T000000Z`) Statically Linked Packages
- `libc6` / `libc6-dev` (GNU Lesser General Public License v2.1 or later) — source
  package `glibc` (statically linked into `bin/launch`)
- The exact Debian glibc `.dsc`, `.orig.*`, and `.debian.tar.*` files are
  included under `debian-source/` inside `io.gizlet.runtime-ppsspp-<version>-source.tar`.
- Per-package runtime copyright files are preserved under `/usr/share/doc/*/copyright`
  inside `runtime.sqfs` and aggregated into the release `NOTICE.md`.
