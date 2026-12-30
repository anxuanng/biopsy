/* Unreachable Win32 symbol stubs for macOS/Linux linking of Windows-only @c_fn callbacks
 * (`biopsy_wndproc` and `biopsy_keyhook` in win32_ui.blood are never called on Unix). */
#include <stdint.h>

uint64_t BeginPaint(uint64_t h, void *ps) { (void)h; (void)ps; return 0; }
int32_t  BitBlt(uint64_t d, int32_t x, int32_t y, int32_t w, int32_t h, uint64_t s, int32_t sx, int32_t sy, uint32_t r) { (void)d; (void)x; (void)y; (void)w; (void)h; (void)s; (void)sx; (void)sy; (void)r; return 0; }
int64_t  CallNextHookEx(uint64_t hh, int32_t c, uint64_t w, int64_t l) { (void)hh; (void)c; (void)w; (void)l; return 0; }
int64_t  DefWindowProcW(uint64_t h, uint32_t m, uint64_t w, int64_t l) { (void)h; (void)m; (void)w; (void)l; return 0; }
int32_t  EndPaint(uint64_t h, const void *ps) { (void)h; (void)ps; return 0; }
uint64_t FindWindowW(const uint16_t *c, uint64_t w) { (void)c; (void)w; return 0; }
int16_t  GetKeyState(int32_t vk) { (void)vk; return 0; }
int64_t  GetWindowLongPtrW(uint64_t h, int32_t idx) { (void)h; (void)idx; return 0; }
uint64_t LoadCursorW(uint64_t inst, uint64_t name) { (void)inst; (void)name; return 0; }
int32_t  PostMessageW(uint64_t h, uint32_t m, uint64_t w, int64_t l) { (void)h; (void)m; (void)w; (void)l; return 0; }
uint64_t SetCursor(uint64_t cur) { (void)cur; return 0; }
