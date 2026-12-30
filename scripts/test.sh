#!/usr/bin/env bash
set -euo pipefail

RELEASE=0
if [ "${1:-}" = "--release" ]; then
    RELEASE=1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
TMP_DIR="$REPO_ROOT/.tmp-test"
BIN="$TMP_DIR/biopsy"
PREVIEW_DIR="$TMP_DIR/preview"
DAEMON_PID=""

cleanup() {
    if [ -n "$DAEMON_PID" ] && kill -0 "$DAEMON_PID" 2>/dev/null; then
        "$BIN" quit 2>/dev/null || true
        sleep 0.2
        kill "$DAEMON_PID" 2>/dev/null || true
        wait "$DAEMON_PID" 2>/dev/null || true
    fi
    rm -rf "$TMP_DIR"
}
trap cleanup EXIT

cd "$REPO_ROOT"
rm -rf "$TMP_DIR"
mkdir -p "$TMP_DIR"

MODE_LABEL="dev"
[ "$RELEASE" -eq 1 ] && MODE_LABEL="release"
echo "biopsy unix test suite ($MODE_LABEL, $(uname -s))"

echo "  [run] blood check"
blood check

echo "  [run] blood test --engine native"
blood test --engine native

echo "  [run] blood build biopsy.unix_main.main ($MODE_LABEL)"
if [ "$RELEASE" -eq 1 ]; then
    blood build biopsy.unix_main.main --release --lto full -o "$BIN"
else
    blood build biopsy.unix_main.main -o "$BIN"
fi
test -x "$BIN"

echo "  [run] smoke: version + screens --json"
VER="$("$BIN" --version)"
echo "        $VER"
SCR="$("$BIN" screens --json)"
echo "$SCR" | grep -q '"ok":true'

echo "  [run] smoke: preview renders (overlay, markup, card)"
"$BIN" preview "$PREVIEW_DIR"
for name in overlay.png markup.png card.png; do
    p="$PREVIEW_DIR/$name"
    test -f "$p"
    sz="$(wc -c < "$p" | tr -d ' ')"
    if [ "$sz" -le 1000 ]; then
        echo "error: preview $name too small ($sz B)" >&2
        exit 1
    fi
done

echo "  [run] smoke: bench 3"
"$BIN" bench 3

if [ "$(uname -s)" = "Linux" ] && [ -n "${DISPLAY:-}" ]; then
    echo "  [run] smoke: live X11 capture --rect 0,0,64,64"
    CAP="$("$BIN" capture --rect 0,0,64,64 --no-clipboard --no-save --json)"
    echo "$CAP" | grep -q '"ok":true'
fi

if [ "$(uname -s)" = "Darwin" ]; then
    echo "  [run] smoke: native Apple Vision OCR"
    OCR_OUT="$("$BIN" text "$PREVIEW_DIR/overlay.png")"
    echo "$OCR_OUT" | grep -qi "Region"
elif command -v tesseract >/dev/null 2>&1; then
    echo "  [run] smoke: Linux tesseract OCR"
    "$BIN" text "$PREVIEW_DIR/overlay.png" >/dev/null
fi

echo "  [run] smoke: offscreen daemon + Unix socket IPC"
"$BIN" daemon --no-hooks --offscreen &
DAEMON_PID=$!
sleep 0.35
"$BIN" capture region || true
sleep 0.25
"$BIN" quit
wait "$DAEMON_PID" || true
DAEMON_PID=""

BYTES="$(wc -c < "$BIN" | tr -d ' ')"
echo "passed ($BYTES B binary on $(uname -s))"
