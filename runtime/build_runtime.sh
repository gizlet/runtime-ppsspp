#!/bin/sh
# Assembles runtime.sqfs containing:
#   bin/launch
#   usr/lib/ppsspp/PPSSPPSDL
#   usr/lib/ppsspp/assets/...
#   usr/lib/ppsspp/lib/{libSDL3.so.0*, libfreetype.so.6*, libpng16.so.16*}
#   usr/share/doc/*/copyright
#   empty mountpoints and /etc placeholders for private namespace runtime
# STRICTLY EXCLUDES libc6, Mesa, ALSA, libSDL2*, libstdc++6, libgcc-s1, zlib1g, libzstd1, libudev1.
set -eu

out_sqfs=$1
root=/tmp/rt-root
sdl_stage=/tmp/rt-sdl
deb_stage=/tmp/rt-debs
rm -rf "$root" "$sdl_stage" "$deb_stage"
mkdir -p "$root/bin" \
    "$root/usr/lib/ppsspp/lib" \
    "$root/usr/share/doc/ppsspp" \
    "$root/usr/share/doc/sdl3" \
    "$root/usr/share/doc/sdl3-ttf" \
    "$root/usr/share/doc/libfreetype6" \
    "$root/usr/share/doc/libpng16-16t64" \
    "$root/dev" "$root/proc" "$root/sys" "$root/run" "$root/save" "$root/game" \
    "$root/home" "$root/media" "$root/mnt" "$root/lib" "$root/etc/ssl/certs" \
    "$root/data/device/runtime/1" \
    "$sdl_stage" "$deb_stage"
chmod 1777 "$root/tmp" 2>/dev/null || { mkdir -m 1777 "$root/tmp"; }

install -m 0755 /in/launch "$root/bin/launch"
install -m 0755 /in/PPSSPPSDL "$root/usr/lib/ppsspp/PPSSPPSDL"
tar -xf /in/ppsspp-assets.tar -C "$root/usr/lib/ppsspp"

tar -xf /in/sdl3-install.tar -C "$sdl_stage"
cp -a "$sdl_stage/usr/lib/aarch64-linux-gnu"/libSDL3.so.0* "$root/usr/lib/ppsspp/lib/"
cp "$sdl_stage/usr/share/doc/sdl3/copyright" "$root/usr/share/doc/sdl3/copyright"
cp "$sdl_stage/usr/share/doc/sdl3-ttf/copyright" "$root/usr/share/doc/sdl3-ttf/copyright"
cp /in/ppsspp.copyright "$root/usr/share/doc/ppsspp/copyright"

for deb in /in/debs/*.deb; do
    [ -f "$deb" ] || continue
    dpkg-deb -x "$deb" "$deb_stage"
done
cp -a "$deb_stage/usr/lib/aarch64-linux-gnu"/libfreetype.so.6* "$root/usr/lib/ppsspp/lib/"
cp -a "$deb_stage/usr/lib/aarch64-linux-gnu"/libpng16.so.16* "$root/usr/lib/ppsspp/lib/"
cp "$deb_stage/usr/share/doc/libfreetype6/copyright" "$root/usr/share/doc/libfreetype6/copyright"
cp "$deb_stage/usr/share/doc/libpng16-16t64/copyright" "$root/usr/share/doc/libpng16-16t64/copyright"

# Configuration stubs for Runtime 1 & bind mounts inside the namespace.
cat <<'EOF' > "$root/etc/ld.so.conf"
/usr/lib/ppsspp/lib
/data/device/runtime/1/lib
EOF
: > "$root/etc/asound.conf"
: > "$root/etc/resolv.conf"
: > "$root/etc/ssl/certs/ca-certificates.crt"

# Hard guard: zero duplicate Runtime 1 system libraries inside runtime.sqfs.
forbidden=$(find "$root" \( \
    -name 'libc.so*' -o -name 'libc-*.so*' -o -name 'libm.so*' -o -name 'libpthread.so*' -o \
    -name 'libdl.so*' -o -name 'librt.so*' -o -name 'ld-linux-aarch64*' -o \
    -name 'libstdc++*' -o -name 'libgcc_s*' -o \
    -name 'libEGL*.so*' -o -name 'libGLES*.so*' -o -name 'libGL*.so*' -o \
    -name 'libgbm*.so*' -o -name 'libdrm*.so*' -o -path '*/lib/dri/*' -o -path '*/lib/*/dri/*' -o \
    -name 'libasound*.so*' -o -name 'libSDL2*.so*' -o -name 'libudev*.so*' -o \
    -name 'libz.so*' -o -name 'libzstd*.so*' \
\))
if [ -n "$forbidden" ]; then
    echo "Forbidden duplicate system libraries in runtime.sqfs:" >&2
    echo "$forbidden" >&2
    exit 1
fi

epoch=$SOURCE_DATE_EPOCH
unset SOURCE_DATE_EPOCH
mksquashfs "$root" "/out/$out_sqfs" -comp zstd -noappend -no-xattrs -all-root \
    -all-time "$epoch" -mkfs-time "$epoch" -no-progress -quiet
