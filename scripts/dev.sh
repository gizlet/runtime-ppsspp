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
    "$BAZEL" build //app:launch //app:launch_relink //runtime:runtime //runtime:ppsspp //runtime:sdl3 \
        @ppsspp_src//file @sdl3_src//file @sdl3_ttf_src//file \
        @debian_forky_sources//:sources @debian_forky_ppsspp//:debs
}

test_bazel() {
    "$BAZEL" test --test_output=errors //...
    python3 tests/package_test.py
}

package_dist() {
    local meta version pkg_id out_dir launch_bin relink_tar rootfs_sqfs sdl3_tar ppsspp_cr
    local ppsspp_arc sdl3_arc sdl3_ttf_arc libc6_deb
    meta=$(python3 - <<'PY'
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
    relink_tar=$("$BAZEL" cquery --output=files //app:launch_relink | head -n 1)
    rootfs_sqfs=$("$BAZEL" cquery --output=files //runtime:runtime | head -n 1)
    sdl3_tar=$("$BAZEL" cquery --output=files //runtime:sdl3 | head -n 1)
    ppsspp_cr=$("$BAZEL" cquery --output=files //runtime:ppsspp | grep 'ppsspp\.copyright$' | head -n 1)
    ppsspp_arc="$execroot/$("$BAZEL" cquery --output=files @ppsspp_src//file | head -n 1)"
    sdl3_arc="$execroot/$("$BAZEL" cquery --output=files @sdl3_src//file | head -n 1)"
    sdl3_ttf_arc="$execroot/$("$BAZEL" cquery --output=files @sdl3_ttf_src//file | head -n 1)"
    libc6_deb="$execroot/$("$BAZEL" cquery --output=files @debian_forky_ppsspp//:debs | grep '/libc6\.deb$' | head -n 1)"

    local -a deb_src_args=()
    while IFS= read -r rel; do
        [ -n "$rel" ] || continue
        deb_src_args+=(--debian-source "$execroot/$rel")
    done < <("$BAZEL" cquery --output=files @debian_forky_sources//:sources)
    if [ "${#deb_src_args[@]}" -eq 0 ]; then
        echo "Error: @debian_forky_sources//:sources produced no Debian source files" >&2
        exit 1
    fi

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
        --libc6-deb "$libc6_deb" \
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
        --relink "$relink_tar" \
        "${deb_src_args[@]}" \
        -o "$source_tar"

    python3 - "$source_tar" "${pkg_id}-${version}" <<'PY'
import sys, tarfile
tar_path, prefix = sys.argv[1], sys.argv[2]
with tarfile.open(tar_path, "r") as tf:
    names = {m.name for m in tf.getmembers()}
for req_prefix in (
    f"{prefix}/upstream/ppsspp-2.0.tar.xz",
    f"{prefix}/upstream/SDL3-3.4.22.tar.gz",
    f"{prefix}/upstream/SDL3_ttf-3.2.2.tar.gz",
    f"{prefix}/debian-source/freetype_",
    f"{prefix}/debian-source/libpng1.6_",
    f"{prefix}/debian-source/glibc_",
    f"{prefix}/relink/launch-relink.tar",
):
    assert any(n.startswith(req_prefix) for n in names), f"Missing {req_prefix} in {tar_path}"
print(f"Verified corresponding source bundle contents in {tar_path}")
PY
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
