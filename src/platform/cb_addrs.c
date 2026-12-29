#include <stdint.h>
#include <windows.h>

extern LRESULT biopsy_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
extern LRESULT biopsy_keyhook(int code, WPARAM wp, LPARAM lp);

uint64_t biopsy_wndproc_addr(void) {
    return (uint64_t)(uintptr_t)&biopsy_wndproc;
}

uint64_t biopsy_keyhook_addr(void) {
    return (uint64_t)(uintptr_t)&biopsy_keyhook;
}
