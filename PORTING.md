# Porting status (`oh-snap` Rust -> `biopsy` Blood)

Module parity between `oh-snap` (Rust) and `biopsy` (Blood v0.2.0 on Windows).

## Completed on Windows (v0.2.0)

| Subsystem | `biopsy` modules | Status |
| --- | --- | --- |
| Geometry, modes, palette, toolbar math, settings | `src/core/{geometry,mode,palette,toolbar,settings}.blood` | Done |
| Image ops, sound, particles, annotations | `src/core/{image_ops,sound,particles,annotate}.blood` | Done |
| Unit tests (13 pure Blood tests) | `src/core/core_tests.blood` | Done |
| Win32 core, DPI, clipboard, DWM corners/transitions | `src/platform/win32.blood` | Done |
| Win32 windows, IPC, tray, hooks, shell launch | `src/platform/win32_ui.blood`, `src/platform/cb_addrs.c` | Done |
| Pure-Blood COM `@indirect` + DXGI Desktop Duplication | `src/platform/{com,dxgi}.blood` | Done |
| AA canvas, icons, bundled-font DIB surface | `src/ui/{canvas,dib_surface}.blood` | Done |
| Interactive overlay + offscreen test mode | `src/ui/overlay.blood` | Done |
| Markup annotation editor | `src/ui/markup.blood` | Done |
| Redesigned post-capture preview card + hover pause | `src/ui/card.blood` | Done |
| Always-on-top pin window | `src/ui/pin.blood` | Done |
| Tray daemon, hotkeys, install/uninstall | `src/app/{daemon,install}.blood` | Done |
| Windows OCR (`text`) | `src/app/ocr.blood` | Done |
| Recording and GIF export (`record`, `gif`) | `src/app/recorder.blood` | Done |
| Preview renderer and compare benchmark | `src/app/{preview,compare}.blood` | Done |
| Fast offscreen test script | `scripts/test.ps1` | Done |

Notes:

- `src/platform/cb_addrs.c` is the sole C file (~12 lines, symbol-address getters only, zero logic) because Blood `0.0.25` cannot coerce `@c_fn` directly to `u64`.
- `blood test --engine native` cuts test runtime roughly in half compared to the default VM lane.

## Remaining optional work

- macOS and Linux backends and desktop UI.
- Native WASAPI loopback and microphone audio mixing during screen recording.
- Interactive settings window, update checker, and video trim UI.
- Built-in QR decoding.
