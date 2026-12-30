#!/usr/bin/env bash
set -euo pipefail

# Build and install biopsy from source on macOS or Linux into ~/.local/bin/biopsy
if ! command -v blood >/dev/null 2>&1; then
    echo "error: blood compiler (0.0.28+) is required on PATH" >&2
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
TMP_BIN="$(mktemp -t biopsy-build.XXXXXX)"
trap 'rm -f "$TMP_BIN"' EXIT

cd "$REPO_ROOT"
blood build biopsy.unix_main.main --release --lto full -o "$TMP_BIN"
chmod 755 "$TMP_BIN"
"$TMP_BIN" install
