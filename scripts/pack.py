#!/usr/bin/env python3
"""Pack manifest.json, bin/launch, runtime.sqfs, NOTICE.md, and CHECKSUMS into a deterministic .gzl."""

import argparse
import gzip
import hashlib
import io
import json
import os
import tarfile
from pathlib import Path

SOURCE_DATE_EPOCH = int(os.environ.get("SOURCE_DATE_EPOCH", "1704067200"))


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def add_bytes(tf: tarfile.TarFile, arcname: str, data: bytes, mode: int) -> None:
    info = tarfile.TarInfo(name=arcname)
    info.size = len(data)
    info.mode = mode
    info.uid = 0
    info.gid = 0
    info.uname = "root"
    info.gname = "root"
    info.mtime = SOURCE_DATE_EPOCH
    tf.addfile(info, io.BytesIO(data))


def add_dir(tf: tarfile.TarFile, arcname: str) -> None:
    info = tarfile.TarInfo(name=arcname)
    info.type = tarfile.DIRTYPE
    info.mode = 0o755
    info.uid = 0
    info.gid = 0
    info.uname = "root"
    info.gname = "root"
    info.mtime = SOURCE_DATE_EPOCH
    tf.addfile(info)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--manifest", required=True, type=Path)
    ap.add_argument("--launch", required=True, type=Path)
    ap.add_argument("--rootfs", required=True, type=Path)
    ap.add_argument("--notice", required=True, type=Path)
    ap.add_argument("-o", "--output", required=True, type=Path)
    args = ap.parse_args()

    manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
    entry_path = manifest["entry"].lstrip("/")
    rootfs_path = manifest["rootfs"].lstrip("/")

    files = [
        ("NOTICE.md", args.notice.read_bytes(), 0o644),
        (entry_path, args.launch.read_bytes(), 0o755),
        ("manifest.json", args.manifest.read_bytes(), 0o644),
        (rootfs_path, args.rootfs.read_bytes(), 0o644),
    ]
    files.sort(key=lambda item: item[0])

    checksum_lines = [
        f"{hashlib.sha256(content).hexdigest()}  {rel}"
        for rel, content, _ in files
    ]
    checksums_bytes = ("\n".join(checksum_lines) + "\n").encode("utf-8")

    args.output.parent.mkdir(parents=True, exist_ok=True)
    tmp_out = args.output.with_suffix(args.output.suffix + ".tmp")

    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w", format=tarfile.USTAR_FORMAT) as tf:
        dirs_seen = set()
        all_entries = sorted(files + [("CHECKSUMS", checksums_bytes, 0o644)], key=lambda x: x[0])
        for rel, _, _ in all_entries:
            parent = Path(rel).parent
            while parent != Path("."):
                d = parent.as_posix()
                if d not in dirs_seen:
                    dirs_seen.add(d)
                parent = parent.parent
        for d in sorted(dirs_seen):
            add_dir(tf, d)
        for rel, content, mode in all_entries:
            add_bytes(tf, rel, content, mode)

    with tmp_out.open("wb") as raw_f:
        with gzip.GzipFile(filename="", mode="wb", fileobj=raw_f, mtime=SOURCE_DATE_EPOCH) as gz:
            gz.write(buf.getvalue())
    tmp_out.replace(args.output)
    print(f"Packed {args.output} ({args.output.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
