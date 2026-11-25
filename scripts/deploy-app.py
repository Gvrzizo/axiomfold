#!/usr/bin/env python3
"""Atomic stage-verify-publish deployer for AXIOM // FOLD on TrimUI Brick Pro.

Stages incoming bundles into a hidden dot-directory under /mnt/SDCARD/Apps or
/mnt/UDISK/Apps, verifies every file's SHA-256 on-device via BusyBox sha256sum,
retains any previous version as a hidden backup, and writes local receipts to
.cache/deploy-logs/.
"""

from __future__ import annotations

import argparse
import hashlib
import io
import json
import re
import shlex
import subprocess
import sys
import tarfile
import tempfile
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path, PurePosixPath
from uuid import uuid4


TARGET_ROOTS = ("/mnt/SDCARD/Apps", "/mnt/UDISK/Apps")
MANIFEST_NAME = "build-manifest.json"

PROBE_FUNCTIONS = r"""
fail() { printf '%s\n' "$*" >&2; exit 1; }
exists() { [ -e "$1" ] || [ -L "$1" ]; }

mount_identity() {
    device=$(awk -v point="$mountpoint" '
        $2 == point { count++; if ($4 ~ /(^|,)rw(,|$)/) device = $1 }
        END { if (count != 1 || !device) exit 1; print device }
    ' /proc/mounts) || return 1
    mount_id=$(awk -v point="$mountpoint" '
        $5 == point { count++; id = $1 }
        END { if (count != 1) exit 1; print id }
    ' /proc/self/mountinfo) || return 1
    printf '%s %s\n' "$device" "$mount_id"
}

check_layout() {
    [ "$(readlink -f "$mountpoint")" = "$mountpoint" ] ||
        fail "Mount path resolves elsewhere: $mountpoint"
    if exists "$root"; then
        [ -d "$root" ] && [ ! -L "$root" ] || fail "Apps path is not a plain directory: $root"
    fi
    if exists "$destination"; then
        [ -d "$destination" ] && [ ! -L "$destination" ] ||
            fail "Target App is not a plain directory: $destination"
    fi
    awk -v root="$root" -v app="$destination" '
        $5 == root || $5 == app || index($5, app "/") == 1 { occupied = 1 }
        END { exit occupied }
    ' /proc/self/mountinfo || fail "Nested mount at the Apps root or inside the target App"
}

available_kib() {
    df -kP "$mountpoint" | awk -v point="$mountpoint" '
        $6 == point && $4 ~ /^[0-9]+$/ { print $4; found = 1 }
        END { if (!found) exit 1 }
    '
}
"""


@dataclass(frozen=True)
class FileEntry:
    path: str
    size: int
    mode: int
    sha256: str


def relative_name(value: str) -> str:
    if (
        not isinstance(value, str)
        or not value.isprintable()
        or "\\" in value
        or any(part in ("", ".", "..") for part in value.split("/"))
    ):
        raise ValueError(f"Invalid bundle path: {value!r}")
    return value


def load_bundle(package: Path) -> tuple[dict, list[FileEntry], list[str], bytes]:
    manifest_path = package / MANIFEST_NAME
    if manifest_path.is_symlink() or not manifest_path.is_file():
        raise ValueError(f"Missing regular {MANIFEST_NAME} in {package}")
    raw_manifest = manifest_path.read_bytes()
    manifest = json.loads(raw_manifest)
    if manifest["schemaVersion"] != 1 or not manifest["files"]:
        raise ValueError("Expected a nonempty schemaVersion 1 bundle")
    for key in ("project", "version"):
        if not isinstance(manifest[key], str) or not manifest[key].isprintable():
            raise ValueError(f"Invalid manifest {key}")

    files = []
    seen = {MANIFEST_NAME.casefold()}
    for item in manifest["files"]:
        path = relative_name(item["path"])
        if path.casefold() in seen:
            raise ValueError(f"Duplicate bundle path: {path}")
        seen.add(path.casefold())
        size, digest = item["size"], item["sha256"]
        mode = int(item["mode"], 8)
        if (
            type(size) is not int
            or size < 0
            or not 0 <= mode <= 0o777
            or not re.fullmatch(r"[0-9a-f]{64}", digest)
        ):
            raise ValueError(f"Invalid manifest entry for {path}")
        source = package / path
        if source.resolve() != source or not source.is_file() or source.stat().st_size != size:
            raise ValueError(f"Expected regular bundle file of {size} bytes: {path}")
        h = hashlib.sha256()
        with source.open("rb") as stream:
            while chunk := stream.read(65536):
                h.update(chunk)
        actual = h.hexdigest()
        if actual != digest:
            raise ValueError(f"Local SHA-256 mismatch for {path}")
        files.append(FileEntry(path, size, mode, digest))

    relative_dirs = {relative_name(entry) for entry in manifest.get("emptyDirs", [])}
    relative_dirs.update(
        str(parent)
        for item in files
        for parent in PurePosixPath(item.path).parents
        if parent != PurePosixPath(".")
    )
    relative_dirs.update(
        str(parent)
        for entry in tuple(relative_dirs)
        for parent in PurePosixPath(entry).parents
        if parent != PurePosixPath(".")
    )
    for directory in sorted(relative_dirs):
        if directory.casefold() in seen:
            raise ValueError(f"Conflicting bundle path: {directory}")
        seen.add(directory.casefold())
    if not {"config.json", "launch.sh"} <= {item.path for item in files}:
        raise ValueError("A TRIMUI App bundle requires config.json and launch.sh")
    return manifest, files, sorted(relative_dirs), raw_manifest


def run_ssh(host: str, script: str, archive=None) -> str:
    return subprocess.run(
        ["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=8", "--", host, script],
        stdin=archive if archive is not None else subprocess.DEVNULL,
        capture_output=True,
        text=True,
        check=True,
    ).stdout


def script_header(root: str, app: str) -> str:
    return (
        "set -eu\numask 022\n"
        f"root={shlex.quote(root)}\n"
        f"name={shlex.quote(app)}\n"
        'mountpoint=${root%/Apps}\n'
        'destination="$root/$name"\n'
        + PROBE_FUNCTIONS
    )


def inspect_target(host: str, root: str, app: str) -> tuple[str, int, bool, str]:
    result = run_ssh(
        host,
        script_header(root, app)
        + r"""
identity=$(mount_identity) || fail "No writable mount at $mountpoint"
check_layout
space=$(available_kib) || fail "Cannot verify available space on $mountpoint"
printf '%s\n%s\n' "$identity" "$space"
if exists "$destination"; then printf 'present\n'; else printf 'absent\n'; fi
sha256sum /usr/trimui/bin/MainUI /usr/trimui/bin/runtrimui.sh
printf 'MainUI PID(s): '
pidof MainUI || true
""",
    )
    identity, space, state, baseline = result.split("\n", 3)
    if state not in ("absent", "present"):
        raise ValueError(f"Unexpected target probe response: {state!r}")
    return identity, int(space), state == "present", baseline.strip()


def deploy_script(
    root: str,
    app: str,
    identity: str,
    min_kib: int,
    stamp: str,
    was_present: bool,
    checksums: list[FileEntry],
) -> str:
    check_rows = "\n".join(f"{entry.sha256}  ./{entry.path}" for entry in checksums)
    return (
        script_header(root, app)
        + (
            f"expected_mount={shlex.quote(identity)}\n"
            f"required_space={min_kib}\n"
            f"expected_existing={int(was_present)}\n"
            f"stage='./.{app}.incoming.{stamp}'\n"
            f"backup='./.{app}.prev.{stamp}'\n"
        )
        + r"""
target="./$name"
lock="./.$name.deploy.lock"

check_mount() {
    [ "$(mount_identity)" = "$expected_mount" ] || fail "Mount changed: $mountpoint"
}
check_app_idle() {
    for process in /proc/[0-9]*; do
        for link in exe cwd; do
            case $(readlink "$process/$link" 2>/dev/null || true) in
                "$destination"|"$destination"/*) fail "Exit the target App before deploying" ;;
            esac
        done
    done
}
check_app_state() {
    [ "$(pwd -P)" = "$root" ] || fail "Apps directory moved during deployment"
    check_layout
    if exists "$target"; then actual_existing=1; else actual_existing=0; fi
    [ "$actual_existing" = "$expected_existing" ] || fail "Target changed after the probe"
}

check_mount
check_layout
cd -P "$mountpoint"
[ "$(pwd -P)" = "$mountpoint" ] || fail "Could not pin the expected mount"
check_mount
if ! exists Apps; then mkdir Apps || exists Apps || fail "Cannot create $root"; fi
check_layout
cd -P Apps
[ "$(pwd -P)" = "$root" ] || fail "Unexpected Apps directory"

locked=0
staged=0
cleanup() {
    rc=$?
    trap - EXIT
    trap '' HUP INT TERM
    if [ "$staged" -eq 1 ] && [ -d "$stage" ] && [ ! -L "$stage" ]; then
        if [ -d "$backup" ] && ! exists "$target"; then
            mv "$backup" "$target" || printf 'Restore previous App from %s/%s\n' "$root" "$backup" >&2
        fi
        rm -rf "$stage" || printf 'Staging directory remains at %s/%s\n' "$root" "$stage" >&2
    fi
    if [ "$locked" -eq 1 ]; then rmdir "$lock" || true; fi
    exit "$rc"
}
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

mkdir "$lock" || fail "Another deployment holds $root/$lock"
locked=1
check_mount
check_app_state
check_app_idle
[ "$(available_kib)" -ge "$required_space" ] || fail "Free space changed on $mountpoint"
! exists "$backup" || fail "Backup destination already exists: $backup"
mkdir -m 755 "$stage"
staged=1
tar -xf - -C "$stage"
(
    cd "$stage"
    if ! sha256sum -c - <<'TRIMUI_CHECKSUMS'
"""
        + check_rows
        + r"""
TRIMUI_CHECKSUMS
    then fail "Staged bundle failed checksum verification"; fi
    [ -x launch.sh ] || fail "Staged launch.sh is not executable"
)
check_mount
check_app_state
check_app_idle
if [ "$expected_existing" -eq 1 ]; then mv "$target" "$backup"; fi
mv "$stage" "$target"
printf 'Published %s\n' "$destination"
"""
    )


def archive_bundle(
    archive, package: Path, files: list[FileEntry], directories: list[str], raw_manifest: bytes
) -> None:
    with tarfile.open(fileobj=archive, mode="w", format=tarfile.GNU_FORMAT) as tar:
        for directory in directories:
            member = tarfile.TarInfo(directory)
            member.type = tarfile.DIRTYPE
            member.mode = 0o755
            tar.addfile(member)
        for entry in files:
            member = tarfile.TarInfo(entry.path)
            member.mode = entry.mode
            member.size = entry.size
            with (package / entry.path).open("rb") as stream:
                tar.addfile(member, stream)
        manifest = tarfile.TarInfo(MANIFEST_NAME)
        manifest.size = len(raw_manifest)
        manifest.mode = 0o644
        tar.addfile(manifest, io.BytesIO(raw_manifest))
    archive.seek(0)


def main() -> int:
    parser = argparse.ArgumentParser(description="Stage, verify and publish AXIOM // FOLD to TrimUI")
    parser.add_argument("--host", default="trimui")
    parser.add_argument("--package", required=True, type=Path, help="Path to dist/axiomfold/<version>")
    parser.add_argument(
        "--target-root",
        default="/mnt/SDCARD/Apps",
        type=lambda p: p.rstrip("/"),
        choices=TARGET_ROOTS,
    )
    parser.add_argument("--app-name", default="AxiomFold")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]*", args.app_name):
        parser.error("--app-name must be alphanumeric with optional . _ -")

    package = args.package.resolve()
    root, app = args.target_root, args.app_name
    target = f"{root}/{app}"
    try:
        manifest, files, directories, raw_manifest = load_bundle(package)
        bundle_manifest = FileEntry(
            MANIFEST_NAME, len(raw_manifest), 0o644, hashlib.sha256(raw_manifest).hexdigest()
        )
        checksums = [*files, bundle_manifest]
        total_bytes = sum(entry.size for entry in checksums)
        required_kib = max(1024, (total_bytes + 1023) // 1024 + 512)
        identity, available_kib, was_present, baseline = inspect_target(args.host, root, app)
        if available_kib < required_kib:
            raise ValueError(
                f"Insufficient space: {available_kib} KiB available, {required_kib} KiB required"
            )

        now = datetime.now(timezone.utc)
        stamp = now.strftime("%Y%m%d-%H%M%S") + "-" + uuid4().hex[:8]
        backup = f"{root}/.{app}.prev.{stamp}" if was_present else None
        device, mount_id = identity.split()
        print(f"Mount check OK: {target} on {device}, {available_kib} KiB available")
        print(
            f"Bundle: {manifest['project']} v{manifest['version']} ({len(checksums)} files, {total_bytes} bytes)"
        )
        if args.dry_run:
            print("[dry-run] Stage and verify before publishing:")
            for item in checksums:
                print(f"  - {item.path} ({item.size} B, sha256={item.sha256})")
            if backup:
                print(f"[dry-run] Prior App and its data would be retained at {backup}")
            return 0

        script = deploy_script(root, app, identity, required_kib, stamp, was_present, checksums)
        with tempfile.TemporaryFile() as archive:
            archive_bundle(archive, package, files, directories, raw_manifest)
            run_ssh(args.host, script, archive)

        log_dir = Path(__file__).resolve().parent.parent / ".cache" / "deploy-logs"
        log_dir.mkdir(parents=True, exist_ok=True)
        receipt = {
            "timestampUtc": now.isoformat(),
            "host": args.host,
            "targetDir": target,
            "mountpoint": root.removesuffix("/Apps"),
            "mountId": mount_id,
            "device": device,
            "previousBackupDir": backup,
            "package": str(package),
            "manifest": manifest,
            "deviceBaselineRaw": baseline,
            "remoteSha256Verified": [
                f"{entry.sha256}  {target}/{entry.path}" for entry in checksums
            ],
        }
        receipt_path = log_dir / f"{app}-{stamp}.json"
        receipt_path.write_text(
            json.dumps(receipt, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
        )
        print(f"Published verified App: {target}")
        if backup:
            print(f"Previous version: {backup}")
        print(f"Receipt: {receipt_path}")
        return 0
    except subprocess.CalledProcessError as exc:
        print((exc.stderr or "SSH command failed").strip(), file=sys.stderr)
    except (ValueError, KeyError, TypeError, OSError) as exc:
        print(f"Deploy failed: {exc}", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
