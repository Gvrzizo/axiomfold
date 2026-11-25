#!/usr/bin/env python3
"""Bootstrap the pinned Zig 0.14.1 compiler and TG4040 AArch64 link sysroot.

Designed for multi-developer collaboration without checking >300 MB compiler
binaries or proprietary firmware shared libraries into Git:
  1. Reuses a sibling ../TRIMUI/toolchains/zig-0.14.1 installation if present,
     or downloads & SHA-256 verifies official Zig 0.14.1 for the host OS/arch.
  2. Synthesizes symbol-exact ELF link stubs (libSDL2-2.0.so.0, libGLESv2.so.2,
     libEGL.so.1) from tracked ABI tables under toolchains/tg4040-abi/ so any
     teammate can cross-compile and link-check AArch64 builds without needing
     physical SSH access to the TrimUI Brick Pro.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import platform
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
import zipfile
from pathlib import Path


ZIG_RELEASE_INDEX = "https://ziglang.org/download/index.json"


def detect_host_key() -> tuple[str, str]:
    sys_name = platform.system().lower()
    machine = platform.machine().lower()
    os_map = {"linux": "linux", "darwin": "macos", "windows": "windows"}
    arch_map = {
        "x86_64": "x86_64",
        "amd64": "x86_64",
        "aarch64": "aarch64",
        "arm64": "aarch64",
    }
    if sys_name not in os_map or machine not in arch_map:
        raise RuntimeError(f"Unsupported host platform: {sys_name}/{machine}")
    host_os = os_map[sys_name]
    host_arch = arch_map[machine]
    return f"{host_os}-{host_arch}", f"{host_arch}-{host_os}"


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while chunk := f.read(65536):
            h.update(chunk)
    return h.hexdigest()


def ensure_zig(repo_root: Path, manifest: dict, copy_local: bool) -> Path:
    zig_version = manifest["zigVersion"]
    zig_dir = repo_root / "toolchains" / f"zig-{zig_version}"
    exe_name = "zig.exe" if os.name == "nt" else "zig"
    zig_bin = zig_dir / exe_name

    if zig_bin.exists():
        ver = subprocess.check_output([str(zig_bin), "version"], text=True).strip()
        if ver == zig_version:
            print(f"[toolchain] Found local Zig {ver} at {zig_bin}")
            return zig_bin

    # Fast path: reuse sibling ../TRIMUI/toolchains/zig-0.14.1 if available.
    sibling_zig_dir = repo_root.parent / "TRIMUI" / "toolchains" / f"zig-{zig_version}"
    sibling_bin = sibling_zig_dir / exe_name
    if sibling_bin.exists():
        try:
            ver = subprocess.check_output([str(sibling_bin), "version"], text=True).strip()
        except OSError:
            ver = ""
        if ver == zig_version:
            zig_dir.parent.mkdir(parents=True, exist_ok=True)
            if zig_dir.exists() or zig_dir.is_symlink():
                if zig_dir.is_symlink() or zig_dir.is_file():
                    zig_dir.unlink()
                else:
                    shutil.rmtree(zig_dir)
            if copy_local or os.name == "nt":
                print(f"[toolchain] Copying Zig {zig_version} from {sibling_zig_dir} ...")
                shutil.copytree(sibling_zig_dir, zig_dir)
            else:
                print(f"[toolchain] Symlinking Zig {zig_version} -> {sibling_zig_dir}")
                zig_dir.symlink_to(sibling_zig_dir.resolve())
            return zig_bin

    host_key, zig_index_key = detect_host_key()
    archive_info = manifest.get("zigArchives", {}).get(host_key)
    if not archive_info:
        print(f"[toolchain] Querying official Zig index for {zig_index_key} ...")
        with urllib.request.urlopen(ZIG_RELEASE_INDEX, timeout=20) as resp:
            index_data = json.loads(resp.read().decode("utf-8"))
        entry = index_data[zig_version][zig_index_key]
        archive_info = {"url": entry["tarball"], "sha256": entry["shasum"]}

    url = archive_info["url"]
    expected_sha = archive_info["sha256"]
    print(f"[toolchain] Downloading {url} ...")
    zig_dir.parent.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = Path(tmp)
        archive_path = tmp_path / url.rsplit("/", 1)[-1]
        urllib.request.urlretrieve(url, archive_path)
        actual_sha = sha256_file(archive_path)
        if actual_sha != expected_sha:
            raise RuntimeError(
                f"SHA-256 mismatch for {archive_path.name}: expected {expected_sha}, got {actual_sha}"
            )
        extract_root = tmp_path / "extracted"
        extract_root.mkdir()
        if archive_path.name.endswith(".zip"):
            with zipfile.ZipFile(archive_path) as zf:
                zf.extractall(extract_root)
        else:
            with tarfile.open(archive_path, mode="r:*") as tf:
                tf.extractall(extract_root)
        subdirs = [p for p in extract_root.iterdir() if p.is_dir()]
        if len(subdirs) != 1:
            raise RuntimeError(f"Unexpected Zig archive layout in {archive_path.name}")
        if zig_dir.exists() or zig_dir.is_symlink():
            if zig_dir.is_symlink() or zig_dir.is_file():
                zig_dir.unlink()
            else:
                shutil.rmtree(zig_dir)
        shutil.move(str(subdirs[0]), str(zig_dir))

    print(f"[toolchain] Installed Zig {zig_version} at {zig_bin}")
    return zig_bin


def build_sysroot(repo_root: Path, abi_dir: Path, manifest: dict, zig_bin: Path) -> Path:
    sysroot = repo_root / "sysroots" / "tg4040-device"
    usr_inc = sysroot / "usr" / "include"
    usr_lib = sysroot / "usr" / "lib"

    if sysroot.exists():
        shutil.rmtree(sysroot)
    usr_lib.mkdir(parents=True, exist_ok=True)
    usr_inc.parent.mkdir(parents=True, exist_ok=True)

    shutil.copytree(abi_dir / "include", usr_inc)

    triple = manifest["targetTriple"]
    env = os.environ.copy()
    env.setdefault("ZIG_GLOBAL_CACHE_DIR", str(repo_root / ".cache" / "zig-global"))
    env.setdefault("ZIG_LOCAL_CACHE_DIR", str(repo_root / ".cache" / "zig-local"))

    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = Path(tmp)
        for lib in manifest["libraries"]:
            soname = lib["soname"]
            linkname = lib["linkname"]
            sym_spec = json.loads((abi_dir / lib["symbolFile"]).read_text(encoding="utf-8"))

            lines = ["/* Auto-generated TG4040 ABI link stub. Do not edit. */"]
            for fn in sym_spec["functions"]:
                lines.append(f"__attribute__((visibility(\"default\"))) void {fn}(void) {{}}")
            for obj_name, obj_size in sym_spec.get("objects", {}).items():
                lines.append(
                    f"__attribute__((visibility(\"default\"))) char {obj_name}[{int(obj_size)}];"
                )

            c_file = tmp_dir / f"{soname}.c"
            c_file.write_text("\n".join(lines) + "\n", encoding="utf-8")
            out_so = usr_lib / soname

            subprocess.run(
                [
                    str(zig_bin),
                    "cc",
                    "-target",
                    triple,
                    "-shared",
                    "-fPIC",
                    "-fno-builtin",
                    f"-Wl,-soname,{soname}",
                    str(c_file),
                    "-o",
                    str(out_so),
                ],
                env=env,
                check=True,
            )
            link_path = usr_lib / linkname
            if link_path != out_so:
                if os.name == "nt":
                    shutil.copy2(out_so, link_path)
                else:
                    link_path.symlink_to(soname)
            print(
                f"[sysroot] Synthesized {soname} ({len(sym_spec['functions'])} symbols) -> {out_so.relative_to(repo_root)}"
            )

    (sysroot / "manifest.json").write_text(
        json.dumps(manifest, indent=2) + "\n", encoding="utf-8"
    )
    print(f"[sysroot] Ready at {sysroot}")
    return sysroot


def main() -> int:
    parser = argparse.ArgumentParser(description="Bootstrap AXIOMFOLD cross-compilation toolchain")
    parser.add_argument(
        "--copy-zig",
        action="store_true",
        help="Copy local ../TRIMUI Zig installation instead of symlinking",
    )
    args = parser.parse_args()

    repo_root = Path(__file__).resolve().parent.parent
    abi_dir = repo_root / "toolchains" / "tg4040-abi"
    manifest = json.loads((abi_dir / "manifest.json").read_text(encoding="utf-8"))

    zig_bin = ensure_zig(repo_root, manifest, copy_local=args.copy_zig)
    build_sysroot(repo_root, abi_dir, manifest, zig_bin)
    os.chmod(__file__, 0o755)
    print("[done] Run `cmake --preset desktop-debug` or `cmake --preset trimui-release` next.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
