#!/usr/bin/env python3
"""Verify manifest.py and pack.py Schema 3 runtime .gzl output invariants."""

import hashlib
import json
import tarfile
import tempfile
from pathlib import Path
import subprocess
import sys


def main() -> None:
    repo = Path(__file__).resolve().parent.parent
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        manifest_path = tmp / "manifest.json"
        subprocess.run(
            [
                sys.executable,
                str(repo / "scripts" / "manifest.py"),
                "--toml",
                str(repo / "gizlet.toml"),
                "--target",
                "aarch64-unknown-linux-gnu",
                "--tier",
                "lite",
                "-o",
                str(manifest_path),
            ],
            check=True,
        )
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        assert manifest["schema"] == 3, manifest
        assert manifest["kind"] == "runtime", manifest
        assert manifest["runtime"] == 1, manifest
        assert manifest["id"] == "io.gizlet.runtime-ppsspp", manifest
        assert manifest["version"] == "2.0.0", manifest
        assert manifest["rootfs"] == "runtime.sqfs", manifest
        assert manifest["entry"] == "bin/launch", manifest
        assert manifest["names"]["zh-CN"] == "PPSSPP 运行时", manifest["names"]

        fake_launch = tmp / "launch"
        fake_launch.write_bytes(b"#!/bin/sh\necho ok\n")
        fake_rootfs = tmp / "runtime.sqfs"
        fake_rootfs.write_bytes(b"hsqs" + b"\x00" * 64)
        fake_notice = tmp / "NOTICE.md"
        fake_notice.write_text("# Notice\n", encoding="utf-8")
        gzl_path = tmp / "pkg.gzl"

        subprocess.run(
            [
                sys.executable,
                str(repo / "scripts" / "pack.py"),
                "--manifest",
                str(manifest_path),
                "--launch",
                str(fake_launch),
                "--rootfs",
                str(fake_rootfs),
                "--notice",
                str(fake_notice),
                "-o",
                str(gzl_path),
            ],
            check=True,
        )

        with tarfile.open(gzl_path, "r:gz") as tf:
            members = {m.name: m for m in tf.getmembers()}
            for m in members.values():
                assert not m.issym() and not m.islnk(), f"Symlink disallowed in .gzl: {m.name}"
            for req in ("manifest.json", "bin/launch", "runtime.sqfs", "NOTICE.md", "CHECKSUMS"):
                assert req in members, f"Missing {req} in .gzl"
            assert (members["bin/launch"].mode & 0o111) != 0, "bin/launch must be executable"
            checksums_txt = tf.extractfile(members["CHECKSUMS"]).read().decode("utf-8")
            for line in checksums_txt.strip().splitlines():
                digest, rel = line.split("  ", 1)
                actual = hashlib.sha256(tf.extractfile(members[rel]).read()).hexdigest()
                assert digest == actual, f"Checksum mismatch for {rel}: {digest} != {actual}"

    print("package_test.py: ALL PASSED")


if __name__ == "__main__":
    main()
