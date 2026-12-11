#!/usr/bin/env python3
"""Generate combined compliance NOTICE.md for dist/sources/."""

import argparse
import json
import tarfile
from pathlib import Path


def _read_tar_member(tar_path: Path, suffix: str) -> str:
    with tarfile.open(tar_path, "r") as tf:
        for member in tf.getmembers():
            if member.isfile() and member.name.endswith(suffix):
                f = tf.extractfile(member)
                if f is not None:
                    return f.read().decode("utf-8", errors="replace").strip()
    raise FileNotFoundError(f"{suffix} not found in {tar_path}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--base-notice", default="NOTICE.md", type=Path)
    ap.add_argument("--ppsspp-copyright", required=True, type=Path)
    ap.add_argument("--sdl3-tar", required=True, type=Path)
    ap.add_argument("--debian-lock", default="third_party/debian/packages.lock.json", type=Path)
    ap.add_argument("-o", "--output", required=True, type=Path)
    args = ap.parse_args()

    sections = [args.base_notice.read_text(encoding="utf-8").strip()]

    lock = json.loads(args.debian_lock.read_text(encoding="utf-8"))
    deb_versions = {p["name"]: p["version"] for p in lock.get("packages", [])}
    sections.append(
        "## Bundled Debian `forky` Libraries (`" + lock.get("snapshot", "") + "`)\n\n"
        + "\n".join(
            f"- `{name}` (`{deb_versions.get(name, 'unknown')}`)"
            for name in ("libfreetype6", "libpng16-16t64")
        )
    )

    sections.append(
        "## SDL3 3.4.22 License\n\n```text\n"
        + _read_tar_member(args.sdl3_tar, "usr/share/doc/sdl3/copyright")
        + "\n```"
    )
    sections.append(
        "## SDL3_ttf 3.2.2 License\n\n```text\n"
        + _read_tar_member(args.sdl3_tar, "usr/share/doc/sdl3-ttf/copyright")
        + "\n```"
    )
    sections.append(
        "## PPSSPP 2.0 & Vendored FFmpeg Notices\n\n```text\n"
        + args.ppsspp_copyright.read_text(encoding="utf-8", errors="replace").strip()
        + "\n```"
    )

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text("\n\n---\n\n".join(sections) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
