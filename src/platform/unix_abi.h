#ifndef BIOPSY_UNIX_ABI_H
#define BIOPSY_UNIX_ABI_H

#include <stdint.h>

/* OS / session kinds returned by biopsy_unix_os_kind(). */
#define BIOPSY_OS_MACOS          1
#define BIOPSY_OS_LINUX_X11      2
#define BIOPSY_OS_LINUX_WAYLAND  3
#define BIOPSY_OS_LINUX_HEADLESS 4

/* Window kinds passed to biopsy_unix_win_open(). */
#define BIOPSY_WIN_OVERLAY 0
#define BIOPSY_WIN_MARKUP  1
#define BIOPSY_WIN_CARD    2
#define BIOPSY_WIN_PIN     3

/* Normalized event types written to out_ev[0]. */
#define BIOPSY_EV_NONE       0
#define BIOPSY_EV_MOUSE_MOVE 1
#define BIOPSY_EV_MOUSE_DOWN 2
#define BIOPSY_EV_MOUSE_UP   3
#define BIOPSY_EV_KEY_DOWN   4
#define BIOPSY_EV_KEY_UP     5
#define BIOPSY_EV_WHEEL      6
#define BIOPSY_EV_CLOSE      7
#define BIOPSY_EV_DBLCLICK   8
#define BIOPSY_EV_RESIZE     9

/* Normalized modifier bitmask in out_ev[5]. */
#define BIOPSY_MOD_SHIFT 1
#define BIOPSY_MOD_CTRL  2
#define BIOPSY_MOD_ALT   4

/* Text alignment passed to biopsy_unix_draw_text(). */
#define BIOPSY_ALIGN_LEFT   0
#define BIOPSY_ALIGN_CENTER 1
#define BIOPSY_ALIGN_RIGHT  2

int32_t biopsy_unix_os_kind(void);
int32_t biopsy_unix_is_dark_mode(void);
int32_t biopsy_unix_home_dir(uint8_t *out_buf, int32_t out_cap);
int32_t biopsy_unix_exe_path(uint8_t *out_buf, int32_t out_cap);
int32_t biopsy_unix_timestamp(uint8_t *out_buf, int32_t out_cap);
void    biopsy_unix_sleep_ms(uint32_t ms);
int32_t biopsy_unix_open_path(const uint8_t *path, int32_t path_len, int32_t reveal_in_dir);
int32_t biopsy_unix_play_wav(const uint8_t *wav_ptr, int32_t wav_len);

/* Monitors: out_rects holds 5 x i32 per monitor (left, top, width, height, primary). */
int32_t biopsy_unix_list_monitors(int32_t *out_rects, int32_t max_count);
/* Visible windows: out_rects holds 4 x i32 per window (left, top, width, height). */
int32_t biopsy_unix_list_windows(int32_t *out_rects, int32_t max_count);
/* Captures rect (x, y, w, h) as tightly packed BGRA into out_bgra. Returns 1 on success, 0 on error. */
int32_t biopsy_unix_capture_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t *out_bgra, int32_t out_cap);
int32_t biopsy_unix_cursor_pos(int32_t *out_xy);

int32_t biopsy_unix_clipboard_set_png(const uint8_t *png_ptr, int32_t png_len);
int32_t biopsy_unix_clipboard_set_text(const uint8_t *txt_ptr, int32_t txt_len);
int32_t biopsy_unix_ocr(const uint8_t *img_path, int32_t path_len, uint8_t *out_buf, int32_t out_cap);

uint64_t biopsy_unix_win_open(int32_t kind, int32_t x, int32_t y, int32_t w, int32_t h, int32_t offscreen, const uint8_t *title, int32_t title_len);
int32_t  biopsy_unix_win_present(uint64_t handle, const uint8_t *bgra, int32_t w, int32_t h);
int32_t  biopsy_unix_win_poll_event(uint64_t handle, int32_t *out_ev6, int32_t wait_ms);
int32_t  biopsy_unix_win_move(uint64_t handle, int32_t x, int32_t y, int32_t w, int32_t h);
int32_t  biopsy_unix_win_set_opacity(uint64_t handle, int32_t alpha_0_255);
void     biopsy_unix_win_close(uint64_t handle);

int32_t biopsy_unix_measure_text(const uint8_t *text, int32_t text_len, int32_t size_px, int32_t bold, int32_t mono, int32_t *out_wh2);
int32_t biopsy_unix_draw_text(uint8_t *bgra, int32_t buf_w, int32_t buf_h, int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t *text, int32_t text_len, int32_t size_px, int32_t bold, int32_t mono, int32_t r, int32_t g, int32_t b, int32_t a, int32_t align);

int32_t biopsy_unix_ipc_listen(const uint8_t *sock_path, int32_t path_len);
int32_t biopsy_unix_ipc_poll(int32_t listen_fd, uint8_t *out_buf, int32_t out_cap, int32_t wait_ms);
int32_t biopsy_unix_ipc_send(const uint8_t *sock_path, int32_t path_len, const uint8_t *msg, int32_t msg_len);
void    biopsy_unix_ipc_close(int32_t listen_fd, const uint8_t *sock_path, int32_t path_len);

int32_t biopsy_unix_daemon_setup(int32_t enable_hooks, int32_t offscreen);
int32_t biopsy_unix_daemon_poll_hotkey(uint8_t *out_buf, int32_t out_cap);
void    biopsy_unix_daemon_teardown(void);
int32_t biopsy_unix_install_autostart(const uint8_t *exe_path, int32_t exe_len, int32_t uninstall);

#endif
