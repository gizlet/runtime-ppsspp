#!/bin/sh
# Builds slim SDL3 (shared libSDL3.so.0) and SDL3_ttf (static libSDL3_ttf.a)
# inside the pinned Debian forky sysroot.
# Video: KMSDRM + OpenGL/GLES + Vulkan (dlopen) + offscreen/dummy. Audio: ALSA + dummy.
# Input: evdev/udev + HIDAPI joystick (no libusb).
# Disabled: X11, Wayland, PulseAudio, JACK, PipeWire, OSS, Sndio, D-Bus, tests.
set -eu

out_tar=$1
work=/tmp/sdl3-work
stage=/tmp/sdl3-stage
rm -rf "$work" "$stage"
mkdir -p "$work" "$stage"

tar -xzf /in/SDL3.tar.gz -C "$work"
sdl3_src=$(find "$work" -mindepth 1 -maxdepth 1 -type d -name 'SDL3-*' | head -n 1)
[ -n "$sdl3_src" ] || { echo "missing SDL3 source dir" >&2; exit 1; }

patch_names=""
if [ -d /in/patches ]; then
    for p in /in/patches/*.patch; do
        [ -f "$p" ] || continue
        patch --batch --fuzz=0 -d "$sdl3_src" -p1 < "$p"
        patch_names="${patch_names:+$patch_names, }patches/${p##*/[0-9][0-9]_}"
    done
fi

cmake -S "$sdl3_src" -B "$work/sdl3-build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_LIBDIR=lib/aarch64-linux-gnu \
    -DCMAKE_C_FLAGS="-march=armv8-a -O2" \
    -DSDL_SHARED=ON \
    -DSDL_STATIC=OFF \
    -DSDL_TEST_LIBRARY=OFF \
    -DSDL_TESTS=OFF \
    -DSDL_EXAMPLES=OFF \
    -DSDL_DEPS_SHARED=ON \
    -DSDL_KMSDRM=ON \
    -DSDL_KMSDRM_SHARED=ON \
    -DSDL_OPENGL=ON \
    -DSDL_OPENGLES=ON \
    -DSDL_ALSA=ON \
    -DSDL_ALSA_SHARED=ON \
    -DSDL_LIBUDEV=ON \
    -DSDL_HIDAPI=ON \
    -DSDL_HIDAPI_JOYSTICK=ON \
    -DSDL_HIDAPI_LIBUSB=OFF \
    -DSDL_VIRTUAL_JOYSTICK=ON \
    -DSDL_X11=OFF \
    -DSDL_WAYLAND=OFF \
    -DSDL_UNIX_CONSOLE_BUILD=ON \
    -DSDL_VULKAN=ON \
    -DSDL_RENDER_VULKAN=OFF \
    -DSDL_GPU=OFF \
    -DSDL_RENDER_GPU=OFF \
    -DSDL_PULSEAUDIO=OFF \
    -DSDL_PIPEWIRE=OFF \
    -DSDL_JACK=OFF \
    -DSDL_OSS=OFF \
    -DSDL_SNDIO=OFF \
    -DSDL_RPI=OFF \
    -DSDL_ROCKCHIP=OFF \
    -DSDL_DBUS=OFF \
    -DSDL_IBUS=OFF \
    -DSDL_CAMERA=OFF \
    -DSDL_TRAY=OFF \
    -DSDL_DIALOG=OFF \
    -DSDL_LIBURING=OFF \
    -DSDL_OFFSCREEN=ON \
    -DSDL_DUMMYVIDEO=ON \
    -DSDL_DUMMYAUDIO=ON

cmake --build "$work/sdl3-build"
DESTDIR="$stage" cmake --install "$work/sdl3-build"
strip --strip-unneeded "$stage/usr/lib/aarch64-linux-gnu"/libSDL3.so.0*

# Verify unwanted SDL3 subsystems are absent from libSDL3.so.0.
sdl3_so=$(readlink -f "$stage/usr/lib/aarch64-linux-gnu/libSDL3.so.0")
if readelf -d "$sdl3_so" | grep -qE 'libX11|libwayland|libpulse|libpipewire|libjack|libvulkan'; then
    readelf -d "$sdl3_so" >&2
    echo "forbidden dependency found in libSDL3.so.0" >&2
    exit 1
fi

tar -xzf /in/SDL3_ttf.tar.gz -C "$work"
ttf_src=$(find "$work" -mindepth 1 -maxdepth 1 -type d -name 'SDL3_ttf-*' | head -n 1)
[ -n "$ttf_src" ] || { echo "missing SDL3_ttf source dir" >&2; exit 1; }

cmake -S "$ttf_src" -B "$work/ttf-build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_LIBDIR=lib/aarch64-linux-gnu \
    -DCMAKE_PREFIX_PATH="$stage/usr" \
    -DCMAKE_C_FLAGS="-march=armv8-a -O2" \
    -DBUILD_SHARED_LIBS=OFF \
    -DSDLTTF_VENDORED=OFF \
    -DSDLTTF_HARFBUZZ=OFF \
    -DSDLTTF_PLUTOSVG=OFF \
    -DSDLTTF_SAMPLES=OFF \
    -DSDLTTF_STRICT=OFF \
    -DSDLTTF_INSTALL=ON

cmake --build "$work/ttf-build"
DESTDIR="$stage" cmake --install "$work/ttf-build"

# Rewrite absolute staging paths in installed CMake/pkg-config files to /usr so
# CMake finds SDL3 and SDL3_ttf under any staging prefix via CMAKE_PREFIX_PATH.
mkdir -p "$stage/usr/share/doc/sdl3" "$stage/usr/share/doc/sdl3-ttf"
{
    if [ -n "$patch_names" ]; then
        echo "SDL3 (patched by https://github.com/gizlet/runtime-ppsspp with $patch_names):"
        echo
    fi
    cat "$sdl3_src/LICENSE.txt"
} > "$stage/usr/share/doc/sdl3/copyright"
cp "$ttf_src/LICENSE.txt" "$stage/usr/share/doc/sdl3-ttf/copyright"

tar --sort=name --mtime="@${SOURCE_DATE_EPOCH}" --owner=0 --group=0 --numeric-owner \
    -cf "/out/$out_tar" -C "$stage" usr
