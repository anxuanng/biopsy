#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-release}"
OUT="${2:-biopsy}"

if ! command -v blood >/dev/null 2>&1; then
    echo "error: blood compiler not found on PATH" >&2
    exit 1
fi

if [ "$MODE" = "dev" ]; then
    blood build biopsy.unix_main.main -o "$OUT"
else
    blood build biopsy.unix_main.main --release --lto full -o "$OUT"
fi

echo "built $OUT ($(wc -c < "$OUT" | tr -d ' ') B)"
