#!/usr/bin/env python3
"""Host-side versioned App bundler for AXIOM // FOLD on TrimUI Brick Pro (TG4040).

Reads built AArch64 binaries and assets, producing a verified bundle under
dist/axiomfold/<version>/ with a SHA-256 build-manifest.json ready for deploy-app.py.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while chunk := f.read(65536):
            h.update(chunk)
    return h.hexdigest()


def run_readelf_summary(binary: Path) -> str:
    try:
        return subprocess.check_output(
            ["readelf", "-h", "-d", "--version-info", str(binary)],
            stderr=subprocess.STDOUT,
            text=True,
        )
    except Exception as exc:
        return f"readelf unavailable: {exc}"


def collect_bundle_plan(repo_root: Path, preset: str) -> dict:
    binary = repo_root / "build" / preset / "axiomfold"
    files: list[tuple[Path, str, int]] = [
        (repo_root / "package" / "config.json", "config.json", 0o644),
        (repo_root / "package" / "launch.sh", "launch.sh", 0o755),
        (repo_root / "assets" / "icon.png", "icon.png", 0o644),
        (binary, "axiomfold", 0o755),
    ]

    assets_root = repo_root / "assets"
    if assets_root.is_dir():
        for p in sorted(assets_root.rglob("*")):
            if p.is_file() and p.name != "icon.png" and not p.name.startswith("."):
                rel = p.relative_to(repo_root).as_posix()
                files.append((p, rel, 0o644))

    return {
        "binary": binary,
        "files": files,
        "dirs": ["logs", "saves", "exports", "screenshots", "lib"],
    }


def main() -> int:
    parser = argparse.ArgumentParser(description="Bundle AXIOM // FOLD with SHA-256 manifest")
    parser.add_argument("--version", default="0.1.0")
    parser.add_argument("--preset", default="trimui-release")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._+-]*", args.version):
        parser.error("--version must begin with an alphanumeric character")

    repo_root = Path(__file__).resolve().parent.parent
    plan = collect_bundle_plan(repo_root, args.preset)
    dist_dir = repo_root / "dist" / "axiomfold" / args.version

    missing = [str(src) for src, _, _ in plan["files"] if not src.exists()]
    if missing:
        print("Missing build/package inputs:", file=sys.stderr)
        for m in missing:
            print(f"  - {m}", file=sys.stderr)
        return 1

    if args.dry_run:
        print(f"[dry-run] Target bundle dir: {dist_dir}")
        for src, rel, mode in plan["files"]:
            print(f"  {oct(mode)} {rel} <- {src} (sha256={sha256_file(src)})")
        for d in plan["dirs"]:
            print(f"  mkdir {d}/")
        return 0

    if dist_dir.exists():
        shutil.rmtree(dist_dir)
    dist_dir.mkdir(parents=True, exist_ok=True)
    for d in plan["dirs"]:
        (dist_dir / d).mkdir(parents=True, exist_ok=True)

    manifest_files = []
    for src, rel, mode in plan["files"]:
        dst = dist_dir / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
        os.chmod(dst, mode)
        manifest_files.append(
            {
                "path": rel,
                "mode": oct(mode),
                "size": dst.stat().st_size,
                "sha256": sha256_file(dst),
            }
        )

    manifest = {
        "schemaVersion": 1,
        "project": "axiomfold",
        "version": args.version,
        "createdAtUtc": datetime.now(timezone.utc).isoformat(),
        "files": manifest_files,
        "emptyDirs": plan["dirs"],
        "elfAudit": run_readelf_summary(plan["binary"]),
    }
    manifest_path = dist_dir / "build-manifest.json"
    manifest_path.write_text(
        json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
    )
    print(f"Packaged bundle at: {dist_dir}")
    print(f"Manifest: {manifest_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
