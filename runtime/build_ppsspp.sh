#!/bin/sh
# Builds PPSSPP 2.0 (PPSSPPSDL + PPSSPPHeadless) inside the pinned Debian forky
# sysroot against our slim SDL3 + static SDL3_ttf.
set -eu

sdl_bin_out=$1
headless_bin_out=$2
assets_tar_out=$3
tests_tar_out=$4
copyright_out=$5

work=/tmp/ppsspp-work
sdl_stage=/tmp/sdl3-stage
rm -rf "$work" "$sdl_stage"
mkdir -p "$work" "$sdl_stage"

tar -xf /in/sdl3-install.tar -C "$sdl_stage"
tar -xf /in/ppsspp.tar.xz -C "$work"

src=$(find "$work" -mindepth 1 -maxdepth 1 -type d -name 'ppsspp-*' | head -n 1)
[ -n "$src" ] || { echo "missing PPSSPP source dir" >&2; exit 1; }

if [ -d /in/patches ]; then
    for p in /in/patches/*.patch; do
        [ -f "$p" ] || continue
        patch -d "$src" -p1 < "$p"
    done
fi

# Note: CMake passes FindSDL3/FindSDL3_ttf via CMAKE_PREFIX_PATH inside $sdl_stage/usr.
# PKG_CONFIG_PATH lets CMake find sdl3.pc / sdl3-ttf.pc if needed.
export PKG_CONFIG_PATH="$sdl_stage/usr/lib/aarch64-linux-gnu/pkgconfig"

#PPSSPP uses OpenGL ES 2/3 through SDL3's KMSDRM context (USING_EGL=OFF so
#SDLGLGraphicsContext lets SDL3 create the native KMSDRM/GBM/EGL surface) and
#Vulkan direct-to-display via VK_KHR_display / VK_EXT_acquire_drm_display.
GCC_AR=$(command -v gcc-ar)
GCC_RANLIB=$(command -v gcc-ranlib)
GCC_NM=$(command -v gcc-nm)
OPT_FLAGS="-march=armv8-a -mtune=cortex-a35 -O3 -flto=auto -fno-semantic-interposition -fomit-frame-pointer -ffunction-sections -fdata-sections"

cmake -S "$src" -B "$work/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_DATADIR=lib \
    -DCMAKE_AR="$GCC_AR" \
    -DCMAKE_RANLIB="$GCC_RANLIB" \
    -DCMAKE_NM="$GCC_NM" \
    -DCMAKE_PREFIX_PATH="$sdl_stage/usr" \
    -DCMAKE_INCLUDE_PATH="$sdl_stage/usr/include" \
    -DCMAKE_LIBRARY_PATH="$sdl_stage/usr/lib/aarch64-linux-gnu" \
    -DCMAKE_DISABLE_FIND_PACKAGE_X11=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_Wayland=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_Fontconfig=TRUE \
    -DCMAKE_C_FLAGS="$OPT_FLAGS" \
    -DCMAKE_CXX_FLAGS="$OPT_FLAGS" \
    -DCMAKE_EXE_LINKER_FLAGS="-flto=auto -Wl,-O1,--gc-sections,-rpath-link,$sdl_stage/usr/lib/aarch64-linux-gnu" \
    -DCMAKE_INSTALL_RPATH='$ORIGIN/lib' \
    -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON \
    -DOPENGL_LIBRARIES="-Wl,--push-state,--no-as-needed,-lGLESv2,-lEGL,--pop-state" \
    -DUSING_GLES2=ON \
    -DUSING_EGL=OFF \
    -DPPSSPP_NO_X11=ON \
    -DUSING_X11_VULKAN=OFF \
    -DUSE_WAYLAND_WSI=OFF \
    -DUSE_VULKAN_DISPLAY_KHR=ON \
    -DHEADLESS=ON \
    -DUSE_FFMPEG=ON \
    -DUSE_SYSTEM_FFMPEG=OFF \
    -DUSE_DISCORD=OFF \
    -DUSE_MINIUPNPC=ON \
    -DUSE_SYSTEM_MINIUPNPC=OFF \
    -DUSE_SYSTEM_SNAPPY=OFF \
    -DUSE_SYSTEM_LIBZIP=OFF \
    -DUSE_SYSTEM_LIBCHDR=OFF \
    -DUSE_SYSTEM_LIBPNG=ON \
    -DUSE_SYSTEM_ZSTD=ON \
    -DUNITTEST=OFF

cmake --build "$work/build" --target PPSSPPSDL PPSSPPHeadless

# Unit-test patched SDL/SDLUtil.cpp KMSDRM Vulkan window-system detection, including
# Vulkan windows where SDL3 omits KMSDRM-specific window properties.
mkdir -p "$work/sdlutil-test/SDL3"
cat <<'EOF' > "$work/sdlutil-test/SDL3/SDL.h"
#pragma once
#include <cstdint>
#include <cstring>
using Sint64 = int64_t;
using SDL_PropertiesID = uint32_t;
struct SDL_Window { int dummy; };
#define SDL_PROP_WINDOW_X11_DISPLAY_POINTER "x11.display"
#define SDL_PROP_WINDOW_X11_WINDOW_NUMBER "x11.window"
#define SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER "wayland.display"
#define SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER "wayland.surface"
#define SDL_PROP_WINDOW_KMSDRM_DEVICE_INDEX_NUMBER "kmsdrm.devindex"
#define SDL_PROP_WINDOW_KMSDRM_DRM_FD_NUMBER "kmsdrm.drmfd"
inline int SDL_strcmp(const char *a, const char *b) { return std::strcmp(a, b); }
SDL_PropertiesID SDL_GetWindowProperties(SDL_Window *w);
void *SDL_GetPointerProperty(SDL_PropertiesID props, const char *name, void *def);
Sint64 SDL_GetNumberProperty(SDL_PropertiesID props, const char *name, Sint64 def);
const char *SDL_GetCurrentVideoDriver(void);
EOF
cat <<'EOF' > "$work/sdlutil-test/test_sdlutil.cpp"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include <SDL3/SDL.h>
#include "Common/GPU/GraphicsContext.h"
#include "SDL/SDLUtil.h"

static const char *g_driver = nullptr;
static Sint64 g_dev_idx = -1;
static Sint64 g_drm_fd = -1;
SDL_PropertiesID SDL_GetWindowProperties(SDL_Window *) { return 1; }
void *SDL_GetPointerProperty(SDL_PropertiesID, const char *, void *def) { return def; }
Sint64 SDL_GetNumberProperty(SDL_PropertiesID, const char *name, Sint64 def) {
    if (std::strcmp(name, SDL_PROP_WINDOW_KMSDRM_DEVICE_INDEX_NUMBER) == 0 && g_dev_idx >= 0) return g_dev_idx;
    if (std::strcmp(name, SDL_PROP_WINDOW_KMSDRM_DRM_FD_NUMBER) == 0 && g_drm_fd >= 0) return g_drm_fd;
    return def;
}
const char *SDL_GetCurrentVideoDriver(void) { return g_driver; }

int main() {
    SDL_Window win{0};
    WindowDesc desc{};
    std::string err;

    // Case 1: Vulkan window on kmsdrm with no KMSDRM window properties set.
    g_driver = "kmsdrm"; g_dev_idx = -1; g_drm_fd = -1;
    assert(DetermineVulkanWindowSystem(&win, &desc, &err));
    assert(desc.winsys == WINDOWSYSTEM_DISPLAY);
    assert((intptr_t)desc.data1 == -1);
    assert((intptr_t)desc.data2 == -1);

    // Case 2: KMSDRM window exposing explicit device index and DRM fd properties.
    g_driver = "kmsdrm"; g_dev_idx = 1; g_drm_fd = 7;
    desc = {};
    assert(DetermineVulkanWindowSystem(&win, &desc, &err));
    assert(desc.winsys == WINDOWSYSTEM_DISPLAY);
    assert((intptr_t)desc.data1 == 1);
    assert((intptr_t)desc.data2 == 7);

    // Case 3: Non-kmsdrm driver with no X11/Wayland properties must still fail.
    g_driver = "dummy"; g_dev_idx = -1; g_drm_fd = -1;
    desc = {}; err.clear();
    assert(!DetermineVulkanWindowSystem(&win, &desc, &err));
    assert(!err.empty());
    return 0;
}
EOF
g++ -std=c++17 -DVK_USE_PLATFORM_DISPLAY_KHR -I"$work/sdlutil-test" -I"$src" -I"$work/build" \
    "$src/SDL/SDLUtil.cpp" "$work/sdlutil-test/test_sdlutil.cpp" -o "$work/sdlutil-test/test_sdlutil"
"$work/sdlutil-test/test_sdlutil"

# Stage outputs
cp "$work/build/PPSSPPSDL" "/out/$sdl_bin_out"
cp "$work/build/PPSSPPHeadless" "/out/$headless_bin_out"
strip --strip-unneeded "/out/$sdl_bin_out" "/out/$headless_bin_out"
chmod 755 "/out/$sdl_bin_out" "/out/$headless_bin_out"

# Verify assets and replacement fonts exist in CMake's staged assets directory.
[ -f "$work/build/assets/ppge_atlas.zim" ] || { echo "missing ppge_atlas.zim" >&2; exit 1; }
[ -f "$work/build/assets/flash0/font/ltn0.pgf" ] || { echo "missing flash0/font/ltn0.pgf" >&2; exit 1; }
rm -rf "$work/build/assets/.git"* "$work/build/assets/mime" "$work/build/assets/lang/README.md"

tar --sort=name --mtime="@${SOURCE_DATE_EPOCH}" --owner=0 --group=0 --numeric-owner \
    -cf "/out/$assets_tar_out" -C "$work/build" assets

# Stage pspautotests (CPU/ALU/FPU/LSU + test harness) for smoke tests.
[ -f "$src/pspautotests/tests/cpu/cpu_alu/cpu_alu.prx" ] || { echo "missing pspautotests cpu_alu.prx" >&2; exit 1; }
tar --sort=name --mtime="@${SOURCE_DATE_EPOCH}" --owner=0 --group=0 --numeric-owner \
    -cf "/out/$tests_tar_out" -C "$src/pspautotests" LICENSE.txt tests

{
    cat "$src/LICENSE.TXT"
    echo ""
    echo "================================================================"
    echo "Vendored FFmpeg (ext/ffmpeg)"
    echo "================================================================"
    cat "$src/ext/ffmpeg/README.md"
    echo ""
    cat "$src/ext/ffmpeg/COPYING.LGPLv2.1"
} > "/out/$copyright_out"
