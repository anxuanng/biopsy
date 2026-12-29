# Porting roadmap (`oh-snap` Rust -> `biopsy` Blood)

Module-by-module parity plan mapping the 88 source files of `oh-snap` into 5 ordered phases.

## Phase 1: Pure core + Win32 live capture CLI (DONE - v0.1.0)

| `oh-snap` modules | `biopsy` module | Status |
|---|---|---|
| `capture.rs` (`PixelRect`), `overlay.rs` (`constrained_drag_rect`, `bounds_of`) | `src/core/geometry.blood` | Done |
| `mode.rs` | `src/core/mode.blood` | Done |
| `palette.rs`, `style.rs` (tokens) | `src/core/palette.blood` | Done |
| `overlay.rs` (`toolbar_dock_for`, `near_bar`, keycap width) | `src/core/toolbar.blood` | Done |
| `settings.rs` | `src/core/settings.blood` | Done |
| `output.rs`, `annotate.rs` (`pixelate`), `gif_export.rs` (alpha/swap helpers) | `src/core/image_ops.blood` | Done |
| `clipboard.rs` (`CF_DIB`), `capture.rs` (GDI fallback + monitor enum) | `src/platform/win32.blood` | Done |
| `windows_main.rs` (`screens`, `capture`, `bench`, `--version`, `--help`) | `src/main.blood` | Done |

## Phase 2: Interactive overlay + GPU capture

- DXGI Desktop Duplication (`IDXGIFactory1`, `ID3D11Device`, `IDXGIOutputDuplication`) with frame drain and staged readback.
- Direct2D + DirectWrite overlay window (`oh-snap.overlay` equivalent): frozen desktop backdrop, cool charcoal shade, selection frame + corner brackets, live size chip, loupe magnifier, crosshair, Space pan, Shift 1:1 square lock.
- Bundled `Inter` and `JetBrains Mono` loaded via `IDWriteFactory5` in-memory font loader.
- Floating pill toolbar with hairline logo divider, `[icon] label [KEY]` keycap chips, opposite-half docking, `Tab` flip, and 48 px proximity ghost peek.
- Window picking (`EnumWindows` + `DWMWA_EXTENDED_FRAME_BOUNDS` + `DWMWA_CLOAKED`) and freeform lasso outline.
- Particle feedback (`particles.rs`).

## Phase 3: Tray daemon, global hotkeys, result card & pin

- Single-instance tray daemon (`daemon.rs`, `Shell_NotifyIconW`, taskbar light/dark refresh on `WM_SETTINGCHANGE`).
- Print Screen / `Win+Shift+S` / `ms-screenclip:` installer (`install.rs`) with process exit wait and retry on file-in-use overwrite.
- IPC messaging (`WM_COPYDATA`) for instant warm captures and `close-card`.
- Result card (`card.rs`) with smart hover ignore, 1-click Pin (`pin.rs`), and instant hide on repeat capture (`DWMWA_TRANSITIONS_FORCEDISABLED`).
- Confirmation dialog (`confirm.rs`), sound feedback (`sound.rs`), history (`history.rs`), folders (`folders.rs`), logging (`log.rs`), crash handler (`crash.rs`).

## Phase 4: Markup editor, settings window & trim UI

- Full annotation editor (`markup.rs`, `editor.rs`, `annotate.rs`): pen, arrow, line, rect, blur/pixelate, text, undo/redo, color swatches.
- Settings UI (`settings_window.rs`, `addons.rs`, `updater.rs`, `report.rs`).
- Recording bar (`recording_bar.rs`) and video trim window (`trim.rs`, `trim_window.rs`).
- Preview sheet generator (`preview.rs`), icon/logo export (`icons.rs`, `logo.rs`), comparison benchmark (`compare.rs`).

## Phase 5: Video recording, GIF, OCR/QR & macOS/Linux backends

- Screen recording (`recorder.rs`, `record_meta.rs`) via Media Foundation / WASAPI loopback + microphone mixing.
- GIF export (`gif_export.rs`).
- OCR (`ocr.rs`) and QR decode (`qr.rs`).
- Cross-platform desktop UI (`desktop/ui/*`) and macOS/Linux platform backends (`desktop/macos/*`, `desktop/linux/*`) using Blood's `pkg/ui` or native bindings.
