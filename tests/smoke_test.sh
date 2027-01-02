#!/usr/bin/env bash
set -euo pipefail

RUNTIME_SQFS=$1
HEADLESS_BIN=$2
ASSETS_TAR=$3
TESTS_TAR=$4
SDL3_TAR=$5
CFG_TEST_BIN=${6:-}

echo "=== [1/4] Inspect runtime.sqfs contents and verify zero duplicate system libs ==="
RT=/tmp/smoke-rt
rm -rf "$RT"
unsquashfs -d "$RT" -no-xattrs -q "$RUNTIME_SQFS"

forbidden=$(find "$RT" \( \
    -name 'libfreetype.so*' -o -name 'libpng16.so*' -o \
    -name 'libc.so*' -o -name 'libc-*.so*' -o -name 'libm.so*' -o -name 'libpthread.so*' -o \
    -name 'libdl.so*' -o -name 'librt.so*' -o -name 'ld-linux-aarch64*' -o \
    -name 'libstdc++*' -o -name 'libgcc_s*' -o \
    -name 'libEGL*.so*' -o -name 'libGLES*.so*' -o -name 'libGL*.so*' -o \
    -name 'libvulkan*.so*' -o \
    -name 'libgbm*.so*' -o -name 'libdrm*.so*' -o -path '*/lib/dri/*' -o -path '*/lib/*/dri/*' -o \
    -name 'libasound*.so*' -o -name 'libSDL2*.so*' -o -name 'libSDL3*.so*' -o -name 'libudev*.so*' -o \
    -name 'libz.so*' -o -name 'libzstd*.so*' \
\))
if [ -n "$forbidden" ]; then
    echo "FAIL: forbidden duplicate Runtime 1 libraries found in runtime.sqfs:" >&2
    echo "$forbidden" >&2
    exit 1
fi

for req in \
    "$RT/bin/launch" \
    "$RT/usr/lib/ppsspp/PPSSPPSDL" \
    "$RT/usr/lib/ppsspp/assets/ppge_atlas.zim" \
    "$RT/usr/lib/ppsspp/assets/flash0/font/ltn0.pgf" \
    "$RT/usr/lib/ppsspp/assets/lang/zh_CN.ini" \
    "$RT/usr/share/gizlet-ppsspp/profiles/default.ini" \
    "$RT/usr/share/gizlet-ppsspp/profiles/allwinner,sun50i-a133.ini" \
    "$RT/usr/share/gizlet-ppsspp/profiles/allwinner,sun50i-h700.ini" \
    "$RT/usr/share/gizlet-ppsspp/profiles/rockchip,rk3326.ini" \
    "$RT/usr/share/gizlet-ppsspp/profiles/rockchip,px30.ini" \
    "$RT/usr/share/gizlet-ppsspp/profiles/rockchip,rk3566.ini" \
    "$RT/usr/share/doc/ppsspp/copyright" \
    "$RT/usr/share/doc/sdl3-ttf/copyright"
do
    [ -e "$req" ] || { echo "FAIL: missing $req in runtime.sqfs" >&2; exit 1; }
done

if readelf -l "$RT/bin/launch" | grep -q INTERP; then
    echo "FAIL: bin/launch is not statically linked" >&2
    readelf -l "$RT/bin/launch" >&2
    exit 1
fi
[ -x "$RT/bin/launch" ] || { echo "FAIL: bin/launch is not executable" >&2; exit 1; }

for bin in "$RT/usr/lib/ppsspp/PPSSPPSDL" "$HEADLESS_BIN"; do
    needed=$(readelf -d "$(readlink -f "$bin")" | grep '(NEEDED)' || true)
    if printf '%s\n' "$needed" | grep -qE 'libX11|libwayland|libpulse|libpipewire|libjack|libvulkan|libcurl|libharfbuzz|libfontconfig|libSDL2'; then
        echo "FAIL: unwanted NEEDED library in $bin:" >&2
        printf '%s\n' "$needed" >&2
        exit 1
    fi
done
echo "PASS: runtime.sqfs layout & zero-duplicate-libs checks"

echo "=== [2/4] Verify dynamic linking strictly against Runtime 1 ==="
MOCK_RT1=/tmp/mock-rt1
MOCK_SDL3_STAGE=/tmp/mock-sdl3-stage
rm -rf "$MOCK_RT1" "$MOCK_SDL3_STAGE"
mkdir -p "$MOCK_RT1/lib" "$MOCK_RT1/share/alsa" "$MOCK_RT1/share/fonts" "$MOCK_RT1/lib/dri" "$MOCK_RT1/lib/gbm" "$MOCK_RT1/share/glvnd/egl_vendor.d" "$MOCK_SDL3_STAGE"
: > "$MOCK_RT1/share/alsa/alsa.conf"

# Populate exact Runtime 1 core libraries (forky sysroot + Runtime 1 libSDL3.so.0).
rt1_libs=(
    ld-linux-aarch64.so.1
    libc.so.6 libm.so.6 libpthread.so.0 libdl.so.2 librt.so.1
    libstdc++.so.6 libgcc_s.so.1
    libfreetype.so.6 libpng16.so.16
    libz.so.1 libzstd.so.1 libbrotlidec.so.1 libbrotlicommon.so.1 libbz2.so.1.0
    libdrm.so.2 libgbm.so.1 libEGL.so.1 libGLESv2.so.2 libGLdispatch.so.0
    libasound.so.2 libudev.so.1 libcap.so.2 libexpat.so.1 libffi.so.8
)
for lib in "${rt1_libs[@]}"; do
    for src_dir in /lib /lib/aarch64-linux-gnu /usr/lib/aarch64-linux-gnu; do
        if [ -e "$src_dir/$lib" ]; then
            cp -L "$src_dir/$lib" "$MOCK_RT1/lib/$lib"
            break
        fi
    done
    [ -e "$MOCK_RT1/lib/$lib" ] || { echo "FAIL: sysroot missing $lib for Runtime 1 mock" >&2; exit 1; }
done
tar -xf "$SDL3_TAR" -C "$MOCK_SDL3_STAGE"
cp -L "$MOCK_SDL3_STAGE/usr/lib/aarch64-linux-gnu/libSDL3.so.0" "$MOCK_RT1/lib/libSDL3.so.0"
rm -rf "$MOCK_SDL3_STAGE"

for bin in "$RT/usr/lib/ppsspp/PPSSPPSDL" "$HEADLESS_BIN"; do
    out=$("$MOCK_RT1/lib/ld-linux-aarch64.so.1" \
        --inhibit-cache \
        --library-path "$MOCK_RT1/lib" \
        --list "$bin")
    if [ "$bin" = "$RT/usr/lib/ppsspp/PPSSPPSDL" ]; then
        for lib in libSDL3.so.0 libfreetype.so.6 libpng16.so.16; do
            grep -Fq "$lib => $MOCK_RT1/lib/$lib " <<< "$out" || {
                echo "FAIL: $bin did not resolve $lib from Runtime 1" >&2
                printf '%s\n' "$out" >&2
                exit 1
            }
        done
    fi
    if printf '%s\n' "$out" | grep -q 'not found'; then
        echo "FAIL: unresolved symbols in $bin against Runtime 1:" >&2
        printf '%s\n' "$out" >&2
        exit 1
    fi
done
echo "PASS: all dynamic dependencies resolve strictly from Runtime 1"

echo "=== [3/4] Run pspautotests (JIT & IR) under QEMU Cortex-A35 ==="
HL_WORK=/tmp/smoke-headless
TESTS_DIR=/tmp/smoke-pspautotests
rm -rf "$HL_WORK" "$TESTS_DIR"
mkdir -p "$HL_WORK" "$TESTS_DIR" /tmp/smoke-home/.config
cp "$HEADLESS_BIN" "$HL_WORK/PPSSPPHeadless"
chmod 755 "$HL_WORK/PPSSPPHeadless"
tar -xf "$ASSETS_TAR" -C "$HL_WORK"
tar -xf "$TESTS_TAR" -C "$TESTS_DIR"

export HOME=/tmp/smoke-home XDG_CONFIG_HOME=/tmp/smoke-home/.config
export LD_LIBRARY_PATH="$MOCK_RT1/lib"
for mode in --cpu=jit --cpu=ir; do
    for t in cpu/cpu_alu/cpu_alu cpu/fpu/fpu cpu/lsu/lsu; do
        qemu-aarch64 -cpu cortex-a35 -E LD_LIBRARY_PATH="$MOCK_RT1/lib" "$HL_WORK/PPSSPPHeadless" \
            "$mode" --root "$TESTS_DIR/" --compare --timeout=120 --graphics=null \
            "$TESTS_DIR/tests/$t.prx" > /tmp/hl.log 2>&1 || {
                cat /tmp/hl.log >&2
                echo "FAIL: pspautotests $t ($mode)" >&2
                exit 1
            }
        grep -q 'passed' /tmp/hl.log || {
            cat /tmp/hl.log >&2
            echo "FAIL: pspautotests $t ($mode) did not print passed" >&2
            exit 1
        }
        echo "  PASS: $t ($mode)"
    done
done

# Verify read-only host0: mounts OverlayFileSystem under <memstick>/PSP/HOST0 without EROFS log spam.
RO_TESTS=/tmp/smoke-pspautotests-ro
RO_MEMSTICK=/tmp/smoke-ro-memstick
rm -rf "$RO_TESTS" "$RO_MEMSTICK"
mkdir -p "$RO_TESTS" "$RO_MEMSTICK"
if mount --bind "$TESTS_DIR" "$RO_TESTS" && mount -o remount,ro,bind "$RO_TESTS"; then
    ro_rc=0
    qemu-aarch64 -cpu cortex-a35 -E LD_LIBRARY_PATH="$MOCK_RT1/lib" "$HL_WORK/PPSSPPHeadless" \
        --cpu=jit --memstick="$RO_MEMSTICK" --root "$RO_TESTS/" --compare --timeout=120 --graphics=null \
        "$RO_TESTS/tests/cpu/cpu_alu/cpu_alu.prx" > /tmp/hl-ro.log 2>&1 || ro_rc=$?
    umount "$RO_TESTS" || true
    if [ "$ro_rc" -ne 0 ]; then
        cat /tmp/hl-ro.log >&2
        echo "FAIL: read-only host0: pspautotests cpu_alu failed (rc=$ro_rc)" >&2
        exit 1
    fi
    grep -q 'passed' /tmp/hl-ro.log || {
        cat /tmp/hl-ro.log >&2
        echo "FAIL: read-only host0: pspautotests cpu_alu did not print passed" >&2
        exit 1
    }
    if grep -qE 'CreateEmptyFile: failed to create|Read-only file system' /tmp/hl-ro.log; then
        cat /tmp/hl-ro.log >&2
        echo "FAIL: read-only host0: emitted EROFS write errors" >&2
        exit 1
    fi
    [ -d "$RO_MEMSTICK/PSP/HOST0" ] || {
        cat /tmp/hl-ro.log >&2
        echo "FAIL: read-only host0: did not create $RO_MEMSTICK/PSP/HOST0 overlay directory" >&2
        exit 1
    }
    echo "  PASS: read-only host0: OverlayFileSystem mount & zero EROFS probe errors"
else
    echo "FAIL: unable to bind-mount read-only host0 test directory" >&2
    exit 1
fi

echo "=== [4/4] Test bin/launch run --dir --entry --save, Memory Stick isolation, input resolve, and signals ==="
if [ -n "$CFG_TEST_BIN" ] && [ -x "$CFG_TEST_BIN" ]; then
    "$CFG_TEST_BIN"
fi

FAKE_BIN=/tmp/fake-bin
FAKE_GAME=/tmp/fake-game
FAKE_SAVE=/tmp/fake-save
rm -rf "$FAKE_BIN" "$FAKE_GAME" "$FAKE_SAVE"
mkdir -p "$FAKE_BIN" "$FAKE_GAME" "$FAKE_SAVE"
: > "$FAKE_GAME/test.iso"

cat <<'EOF' > "$FAKE_BIN/gizlet"
#!/bin/sh
if [ "${1:-}" = "input" ] && [ "${2:-}" = "resolve" ] && [ "${3:-}" = "--sh" ]; then
    cat <<'OUT'
GIZLET_INPUT_VERSION=1
GIZLET_INPUT_FROM_FILE=1
GIZLET_SWAP_AB_RESOLVED=1
GIZLET_GAMEPAD_UP=dpad_up
GIZLET_GAMEPAD_DOWN=dpad_down
GIZLET_GAMEPAD_LEFT=dpad_left
GIZLET_GAMEPAD_RIGHT=dpad_right
GIZLET_GAMEPAD_A=south
GIZLET_GAMEPAD_B=east
GIZLET_GAMEPAD_X=north
GIZLET_GAMEPAD_Y=west
GIZLET_GAMEPAD_L1=left_shoulder
GIZLET_GAMEPAD_R1=right_shoulder
GIZLET_GAMEPAD_L2=left_trigger
GIZLET_GAMEPAD_R2=right_trigger
GIZLET_GAMEPAD_SELECT=back
GIZLET_GAMEPAD_START=start
GIZLET_GAMEPAD_L3=left_stick
GIZLET_GAMEPAD_R3=right_stick
GIZLET_KEYBOARD_A=Space,KeyK
GIZLET_KEYBOARD_B=Backspace,KeyJ
GIZLET_DEADZONE_LEFT=0.33
GIZLET_DEADZONE_RIGHT=0.2
OUT
    exit 0
fi
exit 1
EOF
chmod 755 "$FAKE_BIN/gizlet"

# Verify container mounts, Runtime 1 bindings, Memory Stick isolation, staging cleanup, and input config.
STAGE_CHECK=/tmp/stage-check
rm -rf "$STAGE_CHECK"
mkdir -p "$STAGE_CHECK"
dry_out=$(PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$FAKE_SAVE")
echo "  launch dry-run: $dry_out"
printf '%s\n' "$dry_out" | grep -q 'DRY_RUN root=/ save=/save rom=/game/test.iso ld_ok=1 rt1_ok=1 game_ro=1 profile=' || {
    echo "FAIL: unexpected launch dry-run output: $dry_out" >&2
    exit 1
}

# Verify fallback to default.ini on unrecognized compatible strings.
DEF_SAVE=/tmp/fake-save-default
rm -rf "$DEF_SAVE"
mkdir -p "$DEF_SAVE"
def_out=$(PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=en_US \
    GIZLET_PPSSPP_COMPATIBLE="vendor,unknown-soc" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$DEF_SAVE")
echo "  launch default-profile dry-run: $def_out"
printf '%s\n' "$def_out" | grep -q 'DRY_RUN root=/ save=/save rom=/game/test.iso ld_ok=1 rt1_ok=1 game_ro=1 profile=default.ini' || {
    echo "FAIL: unexpected default-profile dry-run output: $def_out" >&2
    exit 1
}
grep -Fxq 'GraphicsBackend = 0 (OPENGL)' "$DEF_SAVE/PSP/SYSTEM/ppsspp.ini" || { echo "FAIL: default.ini missing GraphicsBackend" >&2; exit 1; }
grep -Fxq 'InternalResolution = 1' "$DEF_SAVE/PSP/SYSTEM/ppsspp.ini" || { echo "FAIL: default.ini missing InternalResolution" >&2; exit 1; }
if grep -q '^FrameSkip = ' "$DEF_SAVE/PSP/SYSTEM/ppsspp.ini"; then
    echo "FAIL: default.ini unexpectedly set FrameSkip" >&2
    exit 1
fi

# Verify per-SoC profile selection via GIZLET_PPSSPP_COMPATIBLE (RK3326) & user-edit preservation.
RK_SAVE=/tmp/fake-save-rk3326
rm -rf "$RK_SAVE"
mkdir -p "$RK_SAVE"
rk_out=$(PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_PPSSPP_COMPATIBLE="gameconsole,r36s-v20:gameconsole,eeclone:rockchip,rk3326" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$RK_SAVE")
echo "  launch rk3326 dry-run: $rk_out"
printf '%s\n' "$rk_out" | grep -q 'DRY_RUN root=/ save=/save rom=/game/test.iso ld_ok=1 rt1_ok=1 game_ro=1 profile=rockchip,rk3326.ini' || {
    echo "FAIL: unexpected rk3326 dry-run output: $rk_out" >&2
    exit 1
}
for kv in \
    'GraphicsBackend = 0 (OPENGL)' \
    'InternalResolution = 1' \
    'AnisotropyLevel = 0' \
    'VerticalSync = False' \
    'BloomHack = 2' \
    'DepthRasterMode = 1' \
    'FrameSkip = 1' \
    'AutoFrameSkip = True'
do
    grep -Fxq "$kv" "$RK_SAVE/PSP/SYSTEM/ppsspp.ini" || {
        echo "FAIL: missing RK3326 profile key '$kv' in ppsspp.ini" >&2
        cat "$RK_SAVE/PSP/SYSTEM/ppsspp.ini" >&2
        exit 1
    }
done
if grep -q '\[GizletProfile\]' "$RK_SAVE/PSP/SYSTEM/ppsspp.ini"; then
    echo "FAIL: [GizletProfile] metadata leaked into ppsspp.ini" >&2
    exit 1
fi
[ "$(cat "$RK_SAVE/PSP/SYSTEM/.gizlet-profile")" = "rockchip,rk3326.ini:2" ] || {
    echo "FAIL: unexpected .gizlet-profile stamp: $(cat "$RK_SAVE/PSP/SYSTEM/.gizlet-profile" 2>/dev/null || true)" >&2
    exit 1
}
sed -i -e 's/^FrameSkip = 1$/FrameSkip = 0/' \
       -e 's/^AutoFrameSkip = True$/AutoFrameSkip = False/' \
       -e 's/^VerticalSync = False$/VerticalSync = True/' \
       "$RK_SAVE/PSP/SYSTEM/ppsspp.ini"
PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_PPSSPP_COMPATIBLE="gameconsole,r36s-v20:gameconsole,eeclone:rockchip,rk3326" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$RK_SAVE" >/dev/null
for kv in 'FrameSkip = 0' 'AutoFrameSkip = False' 'VerticalSync = True'; do
    grep -Fxq "$kv" "$RK_SAVE/PSP/SYSTEM/ppsspp.ini" || {
        echo "FAIL: RK3326 profile overwrote user setting '$kv'" >&2
        exit 1
    }
done

# Verify automatic one-time migration of existing v2.0.4-style saves (untouched upstream defaults upgrade, user edits preserved).
MIG_SAVE=/tmp/fake-save-migrate
rm -rf "$MIG_SAVE"
mkdir -p "$MIG_SAVE/PSP/SYSTEM"
cat <<'EOF' > "$MIG_SAVE/PSP/SYSTEM/ppsspp.ini"
[CPU]
CPUSpeed = 222
[Graphics]
GraphicsBackend = 0 (OPENGL)
InternalResolution = 2
AnisotropyLevel = 4
VerticalSync = True
BloomHack = 0
DepthRasterMode = 0
FrameSkip = 0
AutoFrameSkip = False
EOF
PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_PPSSPP_COMPATIBLE="gameconsole,r36s-v20:gameconsole,eeclone:rockchip,rk3326" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$MIG_SAVE" >/dev/null
for kv in \
    'CPUSpeed = 222' \
    'GraphicsBackend = 0 (OPENGL)' \
    'InternalResolution = 2' \
    'AnisotropyLevel = 0' \
    'VerticalSync = False' \
    'BloomHack = 2' \
    'DepthRasterMode = 1' \
    'FrameSkip = 1' \
    'AutoFrameSkip = True'
do
    grep -Fxq "$kv" "$MIG_SAVE/PSP/SYSTEM/ppsspp.ini" || {
        echo "FAIL: migrated ppsspp.ini missing expected '$kv'" >&2
        cat "$MIG_SAVE/PSP/SYSTEM/ppsspp.ini" >&2
        exit 1
    }
done
[ "$(cat "$MIG_SAVE/PSP/SYSTEM/.gizlet-profile")" = "rockchip,rk3326.ini:2" ] || {
    echo "FAIL: migrated save missing expected .gizlet-profile stamp" >&2
    exit 1
}
sed -i 's/^VerticalSync = False$/VerticalSync = True/' "$MIG_SAVE/PSP/SYSTEM/ppsspp.ini"
PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_PPSSPP_COMPATIBLE="gameconsole,r36s-v20:gameconsole,eeclone:rockchip,rk3326" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$MIG_SAVE" >/dev/null
grep -Fxq 'VerticalSync = True' "$MIG_SAVE/PSP/SYSTEM/ppsspp.ini" || {
    echo "FAIL: post-migration user revert of VerticalSync was overwritten" >&2
    exit 1
}

# Verify Revision 1 -> 2 upgrade preserves rev-1 user choices (even when reverted to upstream defaults)
# while migrating only the newly introduced rev-2 DepthRasterMode default.
REV1_SAVE=/tmp/fake-save-rev1-upgrade
rm -rf "$REV1_SAVE"
mkdir -p "$REV1_SAVE/PSP/SYSTEM"
printf 'rockchip,rk3326.ini:1\n' > "$REV1_SAVE/PSP/SYSTEM/.gizlet-profile"
cat <<'EOF' > "$REV1_SAVE/PSP/SYSTEM/ppsspp.ini"
[Graphics]
GraphicsBackend = 0 (OPENGL)
InternalResolution = 1
AnisotropyLevel = 4
VerticalSync = True
BloomHack = 0
DepthRasterMode = 0
FrameSkip = 0
AutoFrameSkip = False
EOF
PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_PPSSPP_COMPATIBLE="gameconsole,r36s-v20:gameconsole,eeclone:rockchip,rk3326" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$REV1_SAVE" >/dev/null
for kv in \
    'AnisotropyLevel = 4' \
    'VerticalSync = True' \
    'BloomHack = 0' \
    'DepthRasterMode = 1' \
    'FrameSkip = 0' \
    'AutoFrameSkip = False'
do
    grep -Fxq "$kv" "$REV1_SAVE/PSP/SYSTEM/ppsspp.ini" || {
        echo "FAIL: rev 1->2 upgrade broke '$kv':" >&2
        cat "$REV1_SAVE/PSP/SYSTEM/ppsspp.ini" >&2
        exit 1
    }
done
[ "$(cat "$REV1_SAVE/PSP/SYSTEM/.gizlet-profile")" = "rockchip,rk3326.ini:2" ] || {
    echo "FAIL: rev 1->2 upgrade did not update .gizlet-profile stamp" >&2
    exit 1
}
if [ -n "$(ls -A "$STAGE_CHECK")" ]; then
    echo "FAIL: leftover staging directory in XDG_RUNTIME_DIR: $(ls -A "$STAGE_CHECK")" >&2
    exit 1
fi

USER_SAVE=/tmp/fake-save-user
SPACE_GAME="/tmp/My PSP Game"
rm -rf "$USER_SAVE" "$SPACE_GAME"
mkdir -p "$USER_SAVE" "$SPACE_GAME"
NOATIME_CLEANUP=0
CREATED_PW_DIR=0
CREATED_GPU_LATCH=0
cleanup_space_mount() {
    if [ "$CREATED_GPU_LATCH" -eq 1 ]; then
        rm -f /run/gizlet/gpu-driver 2>/dev/null || true
        CREATED_GPU_LATCH=0
    fi
    if [ "$CREATED_PW_DIR" -eq 1 ]; then
        rm -rf /run/pipewire 2>/dev/null || true
        CREATED_PW_DIR=0
    fi
    if [ "$NOATIME_CLEANUP" -eq 1 ]; then
        umount "$SPACE_GAME" 2>/dev/null || true
        NOATIME_CLEANUP=0
    fi
}
trap cleanup_space_mount EXIT
if mount -t tmpfs -o mode=0755,noatime,nodiratime tmpfs "$SPACE_GAME" 2>/dev/null; then
    NOATIME_CLEANUP=1
fi
: > "$SPACE_GAME/test.iso"
chmod -R a+rX "$RT" "$MOCK_RT1" "$FAKE_GAME" "$FAKE_BIN" "$SPACE_GAME"
user_out=$(python3 - "$FAKE_BIN:$PATH" "$RT" "$MOCK_RT1" "$SPACE_GAME" "$USER_SAVE" <<'PY'
import ctypes, os, pathlib, subprocess, sys

path_env, rt, rt1, game_dir, save_dir = sys.argv[1:]
uid_map = pathlib.Path("/proc/self/uid_map").read_text(encoding="utf-8").split()
in_initial_userns = (os.geteuid() == 0 and uid_map == ["0", "0", "4294967295"])
drop_uid = 20001 if in_initial_userns else None

if drop_uid is not None:
    os.chown(save_dir, drop_uid, drop_uid)
    os.chmod(save_dir, 0o700)

libc = ctypes.CDLL("libc.so.6", use_errno=True)
PR_SET_NO_NEW_PRIVS = 38

def preexec():
    if drop_uid is not None:
        os.setgid(drop_uid)
        os.setuid(drop_uid)
    os.umask(0o007)
    if libc.prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0:
        err = ctypes.get_errno()
        raise OSError(err, os.strerror(err))

env = {
    "PATH": path_env,
    "HOME": "/nonexistent-host-home",
    "XDG_RUNTIME_DIR": "/nonexistent-xdg-runtime",
    "TMPDIR": "/nonexistent-host-tmpdir",
    "GIZLET_RUNNER_ROOT": rt,
    "GIZLET_RUNTIME_1": rt1,
    "GIZLET_LANG": "en_US",
    "GIZLET_PPSSPP_DRY_RUN": "1",
}
res = subprocess.run(
    [os.path.join(rt, "bin/launch"), "run", f"--dir={game_dir}", "--entry=test.iso", f"--save={save_dir}"],
    env=env,
    preexec_fn=preexec,
    capture_output=True,
    text=True,
)
if res.returncode != 0:
    sys.stderr.write(res.stdout + res.stderr)
    raise SystemExit(f"unprivileged PPSSPP launch failed with {res.returncode}")
ini = pathlib.Path(save_dir) / "PSP" / "SYSTEM" / "ppsspp.ini"
assert ini.is_file(), "missing userns ppsspp.ini"
if drop_uid is not None:
    assert os.stat(ini).st_uid == drop_uid, f"expected uid {drop_uid}, got {os.stat(ini).st_uid}"
print(res.stdout.strip())
PY
)
cleanup_space_mount
echo "  launch unprivileged (UID 20001 / NoNewPrivs=1 / space+noatime) dry-run: $user_out"
printf '%s\n' "$user_out" | grep -q 'DRY_RUN root=/ save=/save rom=/game/test.iso ld_ok=1 rt1_ok=1 game_ro=1' || {
    echo "FAIL: unexpected userns dry-run output: $user_out" >&2
    exit 1
}

[ -d "$FAKE_SAVE/PSP/SAVEDATA" ] || { echo "FAIL: missing PSP/SAVEDATA in --save" >&2; exit 1; }
[ -d "$FAKE_SAVE/PSP/PPSSPP_STATE" ] || { echo "FAIL: missing PSP/PPSSPP_STATE in --save" >&2; exit 1; }
grep -q 'Language = zh_CN' "$FAKE_SAVE/PSP/SYSTEM/ppsspp.ini" || { echo "FAIL: Language mismatch" >&2; exit 1; }
grep -q 'ButtonPreference = 1' "$FAKE_SAVE/PSP/SYSTEM/ppsspp.ini" || { echo "FAIL: ButtonPreference mismatch" >&2; exit 1; }
grep -q 'AnalogDeadzone = 0.33' "$FAKE_SAVE/PSP/SYSTEM/ppsspp.ini" || { echo "FAIL: AnalogDeadzone mismatch" >&2; exit 1; }
grep -q 'Cross = 10-189,1-62,1-39' "$FAKE_SAVE/PSP/SYSTEM/controls.ini" || { echo "FAIL: Cross controls mismatch" >&2; exit 1; }
grep -q 'Circle = 10-190,1-67,1-38' "$FAKE_SAVE/PSP/SYSTEM/controls.ini" || { echo "FAIL: Circle controls mismatch" >&2; exit 1; }
grep -Fxq 'Pause = 10-4034,1-54,1-111' "$FAKE_SAVE/PSP/SYSTEM/controls.ini" || { echo "FAIL: Pause controls mismatch" >&2; exit 1; }
grep -q 'Fast-forward = 10-4036,1-31,1-61' "$FAKE_SAVE/PSP/SYSTEM/controls.ini" || { echo "FAIL: Fast-forward controls mismatch" >&2; exit 1; }

# Verify symlink safety inside --save against crafted ppsspp.ini.new, ppsspp.ini, and PSP/SYSTEM symlinks.
HOST_VICTIM=/tmp/host-victim-file
HOST_VICTIM_DIR=/tmp/host-victim-dir
SYM_SAVE=/tmp/fake-save-sym
rm -rf "$HOST_VICTIM" "$HOST_VICTIM_DIR" "$SYM_SAVE"
printf 'UNCHANGED_HOST_FILE' > "$HOST_VICTIM"
mkdir -p "$HOST_VICTIM_DIR" "$SYM_SAVE/PSP/SYSTEM"
ln -s "$HOST_VICTIM" "$SYM_SAVE/PSP/SYSTEM/ppsspp.ini.new"
PATH="$FAKE_BIN:$PATH" \
GIZLET_RUNNER_ROOT="$RT" \
GIZLET_RUNTIME_1="$MOCK_RT1" \
GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$SYM_SAVE" >/dev/null
[ "$(cat "$HOST_VICTIM")" = "UNCHANGED_HOST_FILE" ] || {
    echo "FAIL: ppsspp.ini.new symlink overwrote host victim file!" >&2
    exit 1
}

rm -f "$SYM_SAVE/PSP/SYSTEM/ppsspp.ini"
ln -s "$HOST_VICTIM" "$SYM_SAVE/PSP/SYSTEM/ppsspp.ini"
if PATH="$FAKE_BIN:$PATH" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$SYM_SAVE" 2>/dev/null; then
    echo "FAIL: launch accepted symlinked ppsspp.ini" >&2
    exit 1
fi
[ "$(cat "$HOST_VICTIM")" = "UNCHANGED_HOST_FILE" ] || {
    echo "FAIL: symlinked ppsspp.ini modified host victim file!" >&2
    exit 1
}

rm -f "$SYM_SAVE/PSP/SYSTEM/ppsspp.ini" "$SYM_SAVE/PSP/SYSTEM/.gizlet-profile"
ln -s "$HOST_VICTIM" "$SYM_SAVE/PSP/SYSTEM/.gizlet-profile"
if PATH="$FAKE_BIN:$PATH" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$SYM_SAVE" 2>/dev/null; then
    echo "FAIL: launch accepted symlinked .gizlet-profile" >&2
    exit 1
fi
[ "$(cat "$HOST_VICTIM")" = "UNCHANGED_HOST_FILE" ] || {
    echo "FAIL: symlinked .gizlet-profile modified host victim file!" >&2
    exit 1
}

rm -rf "$SYM_SAVE/PSP/SYSTEM"
ln -s "$HOST_VICTIM_DIR" "$SYM_SAVE/PSP/SYSTEM"
if PATH="$FAKE_BIN:$PATH" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$SYM_SAVE" 2>/dev/null; then
    echo "FAIL: launch accepted symlinked PSP/SYSTEM" >&2
    exit 1
fi
[ ! -e "$HOST_VICTIM_DIR/ppsspp.ini" ] || {
    echo "FAIL: symlinked PSP/SYSTEM wrote inside host victim dir!" >&2
    exit 1
}
echo "PASS: crafted --save symlink defense (ppsspp.ini.new, ppsspp.ini, .gizlet-profile, PSP/SYSTEM)"

# Verify SIGTERM forwarding & clean exit.
PATH="$FAKE_BIN:$PATH" \
GIZLET_RUNNER_ROOT="$RT" \
GIZLET_RUNTIME_1="$MOCK_RT1" \
GIZLET_PPSSPP_DRY_RUN=sleep \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$FAKE_SAVE" > /tmp/sig.log 2>&1 &
sig_pid=$!
for _ in $(seq 1 50); do
    if grep -q 'SLEEPING pid=' /tmp/sig.log 2>/dev/null; then
        break
    fi
    sleep 0.1
done
grep -q 'SLEEPING pid=' /tmp/sig.log || { cat /tmp/sig.log >&2; echo "FAIL: sleep child never started" >&2; exit 1; }
kill -TERM "$sig_pid"
set +e
wait "$sig_pid"
sig_rc=$?
set -e
if [ "$sig_rc" -eq 0 ]; then
    echo "FAIL: expected non-zero exit status after SIGTERM, got 0" >&2
    exit 1
fi

# Verify SIGKILL on outer launcher still terminates namespace init & app child cleanly.
KILL_SAVE=/tmp/fake-save-kill
rm -rf "$KILL_SAVE"
mkdir -p "$KILL_SAVE"
PATH="$FAKE_BIN:$PATH" \
GIZLET_RUNNER_ROOT="$RT" \
GIZLET_RUNTIME_1="$MOCK_RT1" \
GIZLET_PPSSPP_DRY_RUN=sleep \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$KILL_SAVE" > /tmp/kill.log 2>&1 &
kill_pid=$!
for _ in $(seq 1 50); do
    if grep -q 'SLEEPING pid=' /tmp/kill.log 2>/dev/null; then
        break
    fi
    sleep 0.1
done
grep -q 'SLEEPING pid=' /tmp/kill.log || { cat /tmp/kill.log >&2; echo "FAIL: kill-test child never started" >&2; exit 1; }
kill -KILL "$kill_pid"
set +e
wait "$kill_pid"
set -e
lock_released=0
for _ in $(seq 1 40); do
    if python3 - "$KILL_SAVE/.sleep.lock" <<'PY'
import fcntl, os, sys
fd = os.open(sys.argv[1], os.O_RDONLY)
try:
    fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
    sys.exit(0)
except BlockingIOError:
    sys.exit(1)
finally:
    os.close(fd)
PY
    then
        lock_released=1
        break
    fi
    sleep 0.1
done
if [ "$lock_released" -ne 1 ]; then
    echo "FAIL: namespace init / app child survived outer SIGKILL" >&2
    exit 1
fi
echo "PASS: bin/launch container, Memory Stick isolation, gizlet input resolve, SIGTERM cleanup (rc=$sig_rc), and SIGKILL child cleanup"

# Verify PipeWire environment variables, optional /run/pipewire ro bind mount, and socket group forwarding.
PW_ENV_SAVE=/tmp/fake-save-pw-env
rm -rf "$PW_ENV_SAVE"
mkdir -p "$PW_ENV_SAVE"
pw_env_out=$(PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_PPSSPP_DRY_RUN=env \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$PW_ENV_SAVE")
for expected_env in \
    'ENV PIPEWIRE_RUNTIME_DIR=/run/pipewire' \
    'ENV PIPEWIRE_CONFIG_DIR=/data/device/runtime/1/share/pipewire' \
    'ENV PIPEWIRE_MODULE_DIR=/data/device/runtime/1/lib/pipewire-0.3' \
    'ENV SPA_PLUGIN_DIR=/data/device/runtime/1/lib/spa-0.2' \
    'ENV VK_DRIVER_FILES=/data/device/runtime/1/share/vulkan/icd.d/panfrost_icd.json:/data/device/runtime/1/share/vulkan/icd.d/powervr_mesa_icd.json:/data/device/runtime/1/share/vulkan/icd.d/lvp_icd.json'
do
    printf '%s\n' "$pw_env_out" | grep -Fxq "$expected_env" || {
        echo "FAIL: missing '$expected_env' in child_env:" >&2
        printf '%s\n' "$pw_env_out" >&2
        exit 1
    }
done
if [ ! -e /run/pipewire ]; then
    printf '%s\n' "$pw_env_out" | grep -Fxq 'PW_DIR=0' || {
        echo "FAIL: expected PW_DIR=0 when host lacks /run/pipewire" >&2
        exit 1
    }
    if mkdir -p /run/pipewire 2>/dev/null; then
        CREATED_PW_DIR=1
        python3 - <<'PY'
import os, pathlib, socket
os.chmod("/run/pipewire", 0o755)
sock_path = "/run/pipewire/pipewire-0"
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
s.bind(sock_path)
s.close()
os.chmod(sock_path, 0o660)
uid_map = pathlib.Path("/proc/self/uid_map").read_text(encoding="utf-8").split()
if os.geteuid() == 0 and uid_map == ["0", "0", "4294967295"]:
    os.chown(sock_path, 0, 29)
PY
        pw_present_out=$(PATH="$FAKE_BIN:$PATH" \
            XDG_RUNTIME_DIR="$STAGE_CHECK" \
            GIZLET_RUNNER_ROOT="$RT" \
            GIZLET_RUNTIME_1="$MOCK_RT1" \
            GIZLET_PPSSPP_DRY_RUN=env \
            "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$PW_ENV_SAVE")
        printf '%s\n' "$pw_present_out" | grep -Fxq 'PW_DIR=1' || { echo "FAIL: expected PW_DIR=1" >&2; exit 1; }
        printf '%s\n' "$pw_present_out" | grep -Fxq 'PW_SOCK=1' || { echo "FAIL: expected PW_SOCK=1" >&2; exit 1; }
        printf '%s\n' "$pw_present_out" | grep -Fxq 'PW_RO_FLAGS=1' || {
            echo "FAIL: expected PW_RO_FLAGS=1 (ro,nosuid,nodev,noexec):" >&2
            printf '%s\n' "$pw_present_out" >&2
            exit 1
        }
        if python3 -c 'import os, pathlib, sys; sys.exit(0 if (os.geteuid() == 0 and pathlib.Path("/proc/self/uid_map").read_text().split() == ["0", "0", "4294967295"]) else 1)'; then
            pw_groups=$(printf '%s\n' "$pw_present_out" | awk -F= '$1 == "GROUPS" { print $2 }')
            case ",$pw_groups," in
                *,29,*) ;;
                *) echo "FAIL: drop_nobody groups missing pipewire socket gid 29 (got: $pw_groups)" >&2; exit 1 ;;
            esac
        fi
        rm -rf /run/pipewire
        CREATED_PW_DIR=0
    fi
fi
echo "PASS: PipeWire env vars, optional /run/pipewire ro bind mount, and socket group forwarding"

vk_override_out=$(PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    VK_DRIVER_FILES=/custom/icd.json \
    GIZLET_PPSSPP_DRY_RUN=env \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$PW_ENV_SAVE")
printf '%s\n' "$vk_override_out" | grep -Fxq 'ENV VK_DRIVER_FILES=/custom/icd.json' || {
    echo "FAIL: VK_DRIVER_FILES override not preserved in child_env:" >&2
    printf '%s\n' "$vk_override_out" >&2
    exit 1
}
echo "PASS: VK_DRIVER_FILES default and caller override"

# Verify H700 profile selection (allwinner,sun50i-h700.ini).
H700_SAVE=/tmp/fake-save-h700
rm -rf "$H700_SAVE"
mkdir -p "$H700_SAVE"
h700_out=$(PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_PPSSPP_COMPATIBLE="anbernic,rg35xx-pro:allwinner,sun50i-h700" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$H700_SAVE")
printf '%s\n' "$h700_out" | grep -q 'DRY_RUN root=/ save=/save rom=/game/test.iso ld_ok=1 rt1_ok=1 game_ro=1 profile=allwinner,sun50i-h700.ini' || {
    echo "FAIL: unexpected H700 dry-run output: $h700_out" >&2
    exit 1
}
[ "$(cat "$H700_SAVE/PSP/SYSTEM/.gizlet-profile")" = "allwinner,sun50i-h700.ini:2" ] || {
    echo "FAIL: unexpected H700 .gizlet-profile stamp" >&2
    exit 1
}
echo "PASS: H700 profile selection (allwinner,sun50i-h700.ini:2)"

# Verify RK3566 profile selection (rockchip,rk3566.ini) and default.ini:1 -> rockchip,rk3566.ini:2 upgrade.
RK3566_SAVE=/tmp/fake-save-rk3566
rm -rf "$RK3566_SAVE"
mkdir -p "$RK3566_SAVE"
rk3566_out=$(PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_PPSSPP_COMPATIBLE="anbernic,rg353v:rockchip,rk3566" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$RK3566_SAVE")
printf '%s\n' "$rk3566_out" | grep -q 'DRY_RUN root=/ save=/save rom=/game/test.iso ld_ok=1 rt1_ok=1 game_ro=1 profile=rockchip,rk3566.ini' || {
    echo "FAIL: unexpected RK3566 dry-run output: $rk3566_out" >&2
    exit 1
}
for kv in \
    'GraphicsBackend = 0 (OPENGL)' \
    'InternalResolution = 1' \
    'AnisotropyLevel = 0' \
    'VerticalSync = False' \
    'BloomHack = 2' \
    'DepthRasterMode = 1' \
    'FrameSkip = 1' \
    'AutoFrameSkip = True'
do
    grep -Fxq "$kv" "$RK3566_SAVE/PSP/SYSTEM/ppsspp.ini" || {
        echo "FAIL: missing RK3566 profile key '$kv' in ppsspp.ini" >&2
        cat "$RK3566_SAVE/PSP/SYSTEM/ppsspp.ini" >&2
        exit 1
    }
done
[ "$(cat "$RK3566_SAVE/PSP/SYSTEM/.gizlet-profile")" = "rockchip,rk3566.ini:2" ] || {
    echo "FAIL: unexpected RK3566 .gizlet-profile stamp" >&2
    exit 1
}

RK3566_MIG_SAVE=/tmp/fake-save-rk3566-migrate
rm -rf "$RK3566_MIG_SAVE"
mkdir -p "$RK3566_MIG_SAVE/PSP/SYSTEM"
printf 'default.ini:1\n' > "$RK3566_MIG_SAVE/PSP/SYSTEM/.gizlet-profile"
cat <<'EOF' > "$RK3566_MIG_SAVE/PSP/SYSTEM/ppsspp.ini"
[Graphics]
GraphicsBackend = 0 (OPENGL)
InternalResolution = 2
AnisotropyLevel = 4
VerticalSync = True
BloomHack = 0
DepthRasterMode = 0
FrameSkip = 0
AutoFrameSkip = False
EOF
PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_PPSSPP_COMPATIBLE="anbernic,rg353v:rockchip,rk3566" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$RK3566_MIG_SAVE" >/dev/null
for kv in \
    'GraphicsBackend = 0 (OPENGL)' \
    'InternalResolution = 2' \
    'AnisotropyLevel = 0' \
    'VerticalSync = False' \
    'BloomHack = 2' \
    'DepthRasterMode = 1' \
    'FrameSkip = 1' \
    'AutoFrameSkip = True'
do
    grep -Fxq "$kv" "$RK3566_MIG_SAVE/PSP/SYSTEM/ppsspp.ini" || {
        echo "FAIL: RK3566 default.ini:1 migration missing '$kv'" >&2
        cat "$RK3566_MIG_SAVE/PSP/SYSTEM/ppsspp.ini" >&2
        exit 1
    }
done
[ "$(cat "$RK3566_MIG_SAVE/PSP/SYSTEM/.gizlet-profile")" = "rockchip,rk3566.ini:2" ] || {
    echo "FAIL: RK3566 migration did not update .gizlet-profile stamp" >&2
    exit 1
}
sed -i 's/^VerticalSync = False$/VerticalSync = True/' "$RK3566_MIG_SAVE/PSP/SYSTEM/ppsspp.ini"
PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_PPSSPP_COMPATIBLE="anbernic,rg353v:rockchip,rk3566" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$RK3566_MIG_SAVE" >/dev/null
grep -Fxq 'VerticalSync = True' "$RK3566_MIG_SAVE/PSP/SYSTEM/ppsspp.ini" || {
    echo "FAIL: post-migration RK3566 user revert of VerticalSync was overwritten" >&2
    exit 1
}
echo "PASS: RK3566 profile selection & default.ini:1 migration (rockchip,rk3566.ini:2)"

# Verify Allwinner A133 profile selection (allwinner,sun50i-a133.ini) and default.ini:1 migration.
A133_SAVE=/tmp/fake-save-a133
rm -rf "$A133_SAVE"
mkdir -p "$A133_SAVE/PSP/SYSTEM"
printf 'default.ini:1\n' > "$A133_SAVE/PSP/SYSTEM/.gizlet-profile"
cat <<'EOF' > "$A133_SAVE/PSP/SYSTEM/ppsspp.ini"
[Graphics]
GraphicsBackend = 0 (OPENGL)
InternalResolution = 1
AnisotropyLevel = 4
VerticalSync = True
BloomHack = 0
DepthRasterMode = 0
FrameSkip = 0
AutoFrameSkip = False
EOF
a133_out=$(PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_PPSSPP_COMPATIBLE="trimui,brick-pro:allwinner,sun50i-a133:allwinner,sun50i-a100" \
    GIZLET_PPSSPP_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$A133_SAVE")
printf '%s\n' "$a133_out" | grep -q 'DRY_RUN root=/ save=/save rom=/game/test.iso ld_ok=1 rt1_ok=1 game_ro=1 profile=allwinner,sun50i-a133.ini' || {
    echo "FAIL: unexpected A133 dry-run output: $a133_out" >&2
    exit 1
}
for kv in \
    'GraphicsBackend = 0 (OPENGL)' \
    'InternalResolution = 1' \
    'AnisotropyLevel = 0' \
    'VerticalSync = False' \
    'BloomHack = 2' \
    'DepthRasterMode = 1' \
    'FrameSkip = 1' \
    'AutoFrameSkip = True'
do
    grep -Fxq "$kv" "$A133_SAVE/PSP/SYSTEM/ppsspp.ini" || {
        echo "FAIL: A133 migration missing '$kv'" >&2
        cat "$A133_SAVE/PSP/SYSTEM/ppsspp.ini" >&2
        exit 1
    }
done
[ "$(cat "$A133_SAVE/PSP/SYSTEM/.gizlet-profile")" = "allwinner,sun50i-a133.ini:2" ] || {
    echo "FAIL: unexpected A133 .gizlet-profile stamp" >&2
    exit 1
}
echo "PASS: A133 profile selection & default.ini:1 migration (allwinner,sun50i-a133.ini:2)"

# Verify Runtime 1 gizlet-run handoff (single source of truth for GPU/EGL/Vulkan/audio)
# using a dynamically-linked probe binary installed at MOCK_RT1/bin/gizlet-run.
MOCK_RT1_RUN=/tmp/mock-rt1-gizlet-run
rm -rf "$MOCK_RT1_RUN"
cp -a "$MOCK_RT1" "$MOCK_RT1_RUN"
mkdir -p "$MOCK_RT1_RUN/bin"
cat <<'EOF' > /tmp/mock_gizlet_run.c
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
extern char **environ;
int main(int argc, char **argv) {
    char cwd[512] = "";
    if (!getcwd(cwd, sizeof(cwd))) cwd[0] = '\0';
    printf("GIZLET_RUN_CWD=%s\n", cwd);
    printf("GIZLET_RUN_ARGC=%d\n", argc);
    for (int i = 0; i < argc; i++) {
        printf("ARGV[%d]=%s\n", i, argv[i]);
    }
    FILE *f = fopen("/run/gizlet/gpu-driver", "r");
    if (f) {
        char buf[64] = "";
        if (fgets(buf, sizeof(buf), f)) {
            printf("LATCH=%s", buf);
        }
        fclose(f);
    } else {
        printf("LATCH=none\n");
    }
    for (char **e = environ; *e; e++) {
        printf("ENV %s\n", *e);
    }
    return 0;
}
EOF
gcc -O2 -Wall -Wextra -Werror /tmp/mock_gizlet_run.c -o "$MOCK_RT1_RUN/bin/gizlet-run"
chmod 0755 "$MOCK_RT1_RUN/bin/gizlet-run"

if [ ! -e /run/gizlet/gpu-driver ] && mkdir -p /run/gizlet 2>/dev/null; then
    printf 'g31\n' > /run/gizlet/gpu-driver
    chmod 0644 /run/gizlet/gpu-driver
    CREATED_GPU_LATCH=1
fi
gr_save=/tmp/fake-save-gizlet-run
rm -rf "$gr_save"
mkdir -p "$gr_save"
gr_out=$(PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1_RUN" \
    GIZLET_GPU_DRIVER=g31 \
    PAN_I_WANT_A_BROKEN_VULKAN_DRIVER=1 \
    PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 \
    G31_RENDER_NODE=/dev/dri/renderD129 \
    G31_DIAGNOSTIC=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.iso --save="$gr_save")
expect_gpu_latch=0
if [ "$CREATED_GPU_LATCH" -eq 1 ]; then
    expect_gpu_latch=1
    rm -f /run/gizlet/gpu-driver
    CREATED_GPU_LATCH=0
fi
for expected_line in \
    'GIZLET_RUN_CWD=/usr/lib/ppsspp' \
    'ARGV[0]=/data/device/runtime/1/bin/gizlet-run' \
    'ARGV[1]=/usr/lib/ppsspp/PPSSPPSDL' \
    'ARGV[2]=--fullscreen' \
    'ARGV[3]=--pause-menu-exit' \
    'ARGV[4]=--memstick=/save' \
    'ARGV[5]=/game/test.iso' \
    'ENV XDG_CACHE_HOME=/save/cache' \
    'ENV GIZLET_GPU_DRIVER=g31' \
    'ENV PAN_I_WANT_A_BROKEN_VULKAN_DRIVER=1' \
    'ENV PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1' \
    'ENV G31_RENDER_NODE=/dev/dri/renderD129' \
    'ENV G31_DIAGNOSTIC=1'
do
    printf '%s\n' "$gr_out" | grep -Fxq "$expected_line" || {
        echo "FAIL: gizlet-run handoff missing '$expected_line':" >&2
        printf '%s\n' "$gr_out" >&2
        exit 1
    }
done
if [ "$expect_gpu_latch" -eq 1 ]; then
    printf '%s\n' "$gr_out" | grep -Fxq 'LATCH=g31' || {
        echo "FAIL: /run/gizlet/gpu-driver latch not propagated to gizlet-run:" >&2
        printf '%s\n' "$gr_out" >&2
        exit 1
    }
fi
# Ensure launch.c does NOT hardcode Mesa-only overrides that break g31 or gizlet-run.
for forbidden_env in \
    'ENV LD_LIBRARY_PATH=' \
    'ENV __EGL_VENDOR_LIBRARY_DIRS=' \
    'ENV GBM_BACKENDS_PATH=' \
    'ENV LIBGL_DRIVERS_PATH=' \
    'ENV VK_DRIVER_FILES='
do
    if printf '%s\n' "$gr_out" | grep -q "^${forbidden_env}"; then
        echo "FAIL: launch.c unexpectedly hardcoded '${forbidden_env}' when delegating to gizlet-run:" >&2
        printf '%s\n' "$gr_out" >&2
        exit 1
    fi
done
echo "PASS: Runtime 1 bin/gizlet-run handoff, GPU latch propagation, and env forwarding"

# Also verify path-traversal rejection and missing arg errors.
if "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=../etc/passwd --save="$FAKE_SAVE" 2>/dev/null; then
    echo "FAIL: accepted .. path traversal" >&2
    exit 1
fi

echo "ALL SMOKE TESTS PASSED"
