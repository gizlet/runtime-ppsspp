#!/usr/bin/env bash
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

BAZEL=${BAZEL:-bazel}
if ! command -v "$BAZEL" >/dev/null 2>&1 && [ -x /opt/homebrew/bin/bazel ]; then
    BAZEL=/opt/homebrew/bin/bazel
fi

cmd=${1:-all}
target=aarch64-unknown-linux-gnu
tier=lite

build_bazel() {
    "$BAZEL" build //app:launch //runtime:runtime //runtime:ppsspp //runtime:sdl3 \
        @ppsspp_src//file @sdl3_src//file @sdl3_ttf_src//file
}

test_bazel() {
    "$BAZEL" test --test_output=errors //...
    python3 tests/package_test.py
}

package_dist() {
    local meta version pkg_id out_dir bin_root launch_bin rootfs_sqfs sdl3_tar ppsspp_cr
    meta=$(python3 - <<'PY'
import json
from pathlib import Path
import sys
sys.path.insert(0, "scripts")
from manifest import load_toml
d = load_toml(Path("gizlet.toml"))
print(d["id"])
print(d["version"])
PY
)
    pkg_id=$(printf '%s\n' "$meta" | sed -n '1p')
    version=$(printf '%s\n' "$meta" | sed -n '2p')

    out_dir="$ROOT/dist"
    mkdir -p "$out_dir/sources"

    local execroot
    execroot=$("$BAZEL" info execution_root)

    launch_bin=$("$BAZEL" cquery --output=files //app:launch | head -n 1)
    rootfs_sqfs=$("$BAZEL" cquery --output=files //runtime:runtime | head -n 1)
    sdl3_tar=$("$BAZEL" cquery --output=files //runtime:sdl3 | head -n 1)
    ppsspp_cr=$("$BAZEL" cquery --output=files //runtime:ppsspp | grep 'ppsspp\.copyright$' | head -n 1)
    ppsspp_arc="$execroot/$("$BAZEL" cquery --output=files @ppsspp_src//file | head -n 1)"
    sdl3_arc="$execroot/$("$BAZEL" cquery --output=files @sdl3_src//file | head -n 1)"
    sdl3_ttf_arc="$execroot/$("$BAZEL" cquery --output=files @sdl3_ttf_src//file | head -n 1)"

    local manifest_tmp="$out_dir/manifest.json"
    local notice_path="$out_dir/sources/${pkg_id}-${version}-NOTICE.md"
    local gzl_path="$out_dir/${pkg_id}-${version}-${target}-${tier}.gzl"
    local source_tar="$out_dir/sources/${pkg_id}-${version}-source.tar"

    python3 scripts/manifest.py --toml gizlet.toml --target "$target" --tier "$tier" -o "$manifest_tmp"
    python3 scripts/notice.py \
        --base-notice NOTICE.md \
        --ppsspp-copyright "$ppsspp_cr" \
        --sdl3-tar "$sdl3_tar" \
        --debian-lock third_party/debian/packages.lock.json \
        -o "$notice_path"
    python3 scripts/pack.py \
        --manifest "$manifest_tmp" \
        --launch "$launch_bin" \
        --rootfs "$rootfs_sqfs" \
        --notice "$notice_path" \
        -o "$gzl_path"
    rm -f "$manifest_tmp"

    python3 scripts/sources.py \
        --repo-root "$ROOT" \
        --prefix "${pkg_id}-${version}" \
        --notice "$notice_path" \
        --upstream "$ppsspp_arc" \
        --upstream "$sdl3_arc" \
        --upstream "$sdl3_ttf_arc" \
        -o "$source_tar"
}

case "$cmd" in
    build)
        build_bazel
        ;;
    test)
        test_bazel
        ;;
    package)
        build_bazel
        package_dist
        ;;
    all)
        test_bazel
        build_bazel
        package_dist
        ;;
    *)
        echo "Usage: $0 [build|test|package|all]" >&2
        exit 2
        ;;
esac
