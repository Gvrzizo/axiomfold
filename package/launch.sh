#!/bin/sh
set -u

progdir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$progdir" || exit 1

mkdir -p "$progdir/logs" "$progdir/saves" "$progdir/exports" "$progdir/screenshots"
log_file="$progdir/logs/axiomfold.log"

if [ -f "$log_file" ] && [ "$(wc -c < "$log_file" 2>/dev/null || echo 0)" -ge 262144 ]; then
    mv -f "$log_file" "$log_file.1" 2>/dev/null || true
fi

export LD_LIBRARY_PATH="/usr/trimui/lib:${progdir}/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

if awk '$2 == "/mnt/SDCARD" { ok=1 } END { exit !ok }' /proc/mounts 2>/dev/null; then
    export AXIOM_SCREENSHOT_DIR="/mnt/SDCARD/Pictures"
else
    export AXIOM_SCREENSHOT_DIR="$progdir/screenshots"
fi

echo "[axiomfold] start $(date '+%Y-%m-%d %H:%M:%S' 2>/dev/null || echo unknown) dir=$progdir" >> "$log_file"
exec "$progdir/axiomfold" "$@" >> "$log_file" 2>&1
