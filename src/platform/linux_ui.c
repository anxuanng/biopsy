/* Native Linux X11 UI backend (dlopen libX11.so.6 + libXrandr.so.2, zero -dev headers)
 * plus crisp built-in antialiased bitmap font renderer for BGRA framebuffers. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <math.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "unix_abi.h"

/* Minimal LP64 X11 / XRandR ABI definitions (standard since X11R6). */
typedef void XDisplay;
typedef unsigned long XID;
typedef XID XWindow;
typedef XID XAtom;
typedef XID XColormap;
typedef unsigned long XKeySym;
typedef unsigned int XKeyCode;
typedef void *XGC;
typedef void XVisual;

typedef struct {
    unsigned long background_pixmap;
    unsigned long background_pixel;
    unsigned long border_pixmap;
    unsigned long border_pixel;
    int bit_gravity;
    int win_gravity;
    int backing_store;
    unsigned long backing_planes;
    unsigned long backing_pixel;
    int save_under;
    long event_mask;
    long do_not_propagate_mask;
    int override_redirect;
    XColormap colormap;
    XID cursor;
} XSetWinAttrs;

typedef struct {
    int x, y, width, height, border_width, depth;
    XVisual *visual;
    XWindow root;
    int c_class, bit_gravity, win_gravity, backing_store;
    unsigned long backing_planes, backing_pixel;
    int save_under;
    XColormap colormap;
    int map_installed, map_state;
    long all_event_masks, your_event_mask, do_not_propagate_mask;
    int override_redirect;
    void *screen;
} XWinAttrs;

typedef struct XImg {
    int width, height, xoffset, format;
    char *data;
    int byte_order, bitmap_unit, bitmap_bit_order, bitmap_pad, depth, bytes_per_line, bits_per_pixel;
    unsigned long red_mask, green_mask, blue_mask;
    char *obdata;
    struct {
        struct XImg *(*create_image)(void);
        int (*destroy_image)(struct XImg *);
        unsigned long (*get_pixel)(struct XImg *, int, int);
        int (*put_pixel)(struct XImg *, int, int, unsigned long);
        struct XImg *(*sub_image)(struct XImg *, int, int, unsigned int, unsigned int);
        int (*add_pixel)(struct XImg *, long);
    } f;
} XImg;

typedef union {
    int type;
    struct { int type; unsigned long serial; int send_event; XDisplay *display; XWindow window; XWindow root; XWindow subwindow; unsigned long time; int x, y, x_root, y_root; unsigned int state; unsigned int keycode; int same_screen; } xkey;
    struct { int type; unsigned long serial; int send_event; XDisplay *display; XWindow window; XWindow root; XWindow subwindow; unsigned long time; int x, y, x_root, y_root; unsigned int state; unsigned int button; int same_screen; } xbutton;
    struct { int type; unsigned long serial; int send_event; XDisplay *display; XWindow window; XWindow root; XWindow subwindow; unsigned long time; int x, y, x_root, y_root; unsigned int state; char is_hint; int same_screen; } xmotion;
    struct { int type; unsigned long serial; int send_event; XDisplay *display; XWindow event; XWindow window; int x, y, width, height, border_width; XWindow above; int override_redirect; } xconfigure;
    struct { int type; unsigned long serial; int send_event; XDisplay *display; XWindow window; XAtom message_type; int format; union { char b[20]; short s[10]; long l[5]; } data; } xclient;
    long pad[24];
} XEv;

typedef struct {
    unsigned long timestamp;
    unsigned long configTimestamp;
    int ncrtc;
    XID *crtcs;
    int noutput;
    XID *outputs;
    int nmode;
    void *modes;
} XRRResources;

typedef struct {
    unsigned long timestamp;
    int x, y;
    unsigned int width, height;
    XID mode;
    int noutput;
    XID *outputs;
    unsigned short rotation;
    int npossible;
    XID *possible;
} XRRCrtc;

typedef struct {
    void *lib_x11;
    void *lib_xr;
    int loaded;
    XDisplay *(*XOpenDisplay)(const char *);
    int (*XCloseDisplay)(XDisplay *);
    int (*XDefaultScreen)(XDisplay *);
    XWindow (*XRootWindow)(XDisplay *, int);
    int (*XDisplayWidth)(XDisplay *, int);
    int (*XDisplayHeight)(XDisplay *, int);
    int (*XDefaultDepth)(XDisplay *, int);
    XVisual *(*XDefaultVisual)(XDisplay *, int);
    XGC (*XDefaultGC)(XDisplay *, int);
    int (*XConnectionNumber)(XDisplay *);
    int (*XFlush)(XDisplay *);
    int (*XSync)(XDisplay *, int);
    int (*XPending)(XDisplay *);
    int (*XNextEvent)(XDisplay *, XEv *);
    XWindow (*XCreateWindow)(XDisplay *, XWindow, int, int, unsigned int, unsigned int, unsigned int, int, unsigned int, XVisual *, unsigned long, XSetWinAttrs *);
    int (*XDestroyWindow)(XDisplay *, XWindow);
    int (*XMapRaised)(XDisplay *, XWindow);
    int (*XMoveResizeWindow)(XDisplay *, XWindow, int, int, unsigned int, unsigned int);
    int (*XStoreName)(XDisplay *, XWindow, const char *);
    XAtom (*XInternAtom)(XDisplay *, const char *, int);
    int (*XSetWMProtocols)(XDisplay *, XWindow, XAtom *, int);
    int (*XChangeProperty)(XDisplay *, XWindow, XAtom, XAtom, int, int, const unsigned char *, int);
    int (*XGetWindowProperty)(XDisplay *, XWindow, XAtom, long, long, int, XAtom, XAtom *, int *, unsigned long *, unsigned long *, unsigned char **);
    int (*XFree)(void *);
    int (*XGetWindowAttributes)(XDisplay *, XWindow, XWinAttrs *);
    int (*XTranslateCoordinates)(XDisplay *, XWindow, XWindow, int, int, int *, int *, XWindow *);
    int (*XQueryPointer)(XDisplay *, XWindow, XWindow *, XWindow *, int *, int *, int *, int *, unsigned int *);
    XImg *(*XGetImage)(XDisplay *, XID, int, int, unsigned int, unsigned int, unsigned long, int);
    XImg *(*XCreateImage)(XDisplay *, XVisual *, unsigned int, int, int, char *, unsigned int, unsigned int, int, int);
    int (*XPutImage)(XDisplay *, XID, XGC, XImg *, int, int, int, int, unsigned int, unsigned int);
    XKeySym (*XLookupKeysym)(void *, int);
    XKeyCode (*XKeysymToKeycode)(XDisplay *, XKeySym);
    int (*XGrabKey)(XDisplay *, int, unsigned int, XWindow, int, int, int);
    int (*XUngrabKey)(XDisplay *, int, unsigned int, XWindow);
    int (*XGrabKeyboard)(XDisplay *, XWindow, int, int, int, unsigned long);
    int (*XUngrabKeyboard)(XDisplay *, unsigned long);
    int (*XSelectInput)(XDisplay *, XWindow, long);
    XRRResources *(*XRRGetScreenResourcesCurrent)(XDisplay *, XWindow);
    void (*XRRFreeScreenResources)(XRRResources *);
    XRRCrtc *(*XRRGetCrtcInfo)(XDisplay *, XRRResources *, XID);
    void (*XRRFreeCrtcInfo)(XRRCrtc *);
    XID (*XRRGetOutputPrimary)(XDisplay *, XWindow);
} X11Api;

static X11Api g_x11;

static int load_x11(void) {
    if (g_x11.loaded) return g_x11.lib_x11 != NULL;
    g_x11.loaded = 1;
    g_x11.lib_x11 = dlopen("libX11.so.6", RTLD_LAZY);
    if (!g_x11.lib_x11) return 0;
#define LOAD_SYM(name) g_x11.name = dlsym(g_x11.lib_x11, #name)
    LOAD_SYM(XOpenDisplay); LOAD_SYM(XCloseDisplay); LOAD_SYM(XDefaultScreen);
    LOAD_SYM(XRootWindow); LOAD_SYM(XDisplayWidth); LOAD_SYM(XDisplayHeight);
    LOAD_SYM(XDefaultDepth); LOAD_SYM(XDefaultVisual); LOAD_SYM(XDefaultGC);
    LOAD_SYM(XConnectionNumber); LOAD_SYM(XFlush); LOAD_SYM(XSync);
    LOAD_SYM(XPending); LOAD_SYM(XNextEvent); LOAD_SYM(XCreateWindow);
    LOAD_SYM(XDestroyWindow); LOAD_SYM(XMapRaised); LOAD_SYM(XMoveResizeWindow);
    LOAD_SYM(XStoreName); LOAD_SYM(XInternAtom); LOAD_SYM(XSetWMProtocols);
    LOAD_SYM(XChangeProperty); LOAD_SYM(XGetWindowProperty); LOAD_SYM(XFree);
    LOAD_SYM(XGetWindowAttributes); LOAD_SYM(XTranslateCoordinates); LOAD_SYM(XQueryPointer);
    LOAD_SYM(XGetImage); LOAD_SYM(XCreateImage); LOAD_SYM(XPutImage);
    LOAD_SYM(XLookupKeysym); LOAD_SYM(XKeysymToKeycode); LOAD_SYM(XGrabKey);
    LOAD_SYM(XUngrabKey); LOAD_SYM(XGrabKeyboard); LOAD_SYM(XUngrabKeyboard);
    LOAD_SYM(XSelectInput);
#undef LOAD_SYM
    if (!g_x11.XOpenDisplay || !g_x11.XGetImage || !g_x11.XCreateWindow) {
        dlclose(g_x11.lib_x11);
        g_x11.lib_x11 = NULL;
        return 0;
    }
    g_x11.lib_xr = dlopen("libXrandr.so.2", RTLD_LAZY);
    if (g_x11.lib_xr) {
        g_x11.XRRGetScreenResourcesCurrent = dlsym(g_x11.lib_xr, "XRRGetScreenResourcesCurrent");
        g_x11.XRRFreeScreenResources = dlsym(g_x11.lib_xr, "XRRFreeScreenResources");
        g_x11.XRRGetCrtcInfo = dlsym(g_x11.lib_xr, "XRRGetCrtcInfo");
        g_x11.XRRFreeCrtcInfo = dlsym(g_x11.lib_xr, "XRRFreeCrtcInfo");
        g_x11.XRRGetOutputPrimary = dlsym(g_x11.lib_xr, "XRRGetOutputPrimary");
    }
    return 1;
}

int32_t biopsy_linux_x11_has_display(void) {
    const char *dp = getenv("DISPLAY");
    return (dp && dp[0] != '\0' && load_x11()) ? 1 : 0;
}

int32_t biopsy_linux_x11_list_monitors(int32_t *out_rects, int32_t max_count) {
    if (!load_x11()) return 0;
    XDisplay *dpy = g_x11.XOpenDisplay(NULL);
    if (!dpy) return 0;
    int scr = g_x11.XDefaultScreen(dpy);
    XWindow root = g_x11.XRootWindow(dpy, scr);
    int32_t written = 0;

    if (g_x11.XRRGetScreenResourcesCurrent && g_x11.XRRGetCrtcInfo) {
        XRRResources *res = g_x11.XRRGetScreenResourcesCurrent(dpy, root);
        XID prim_out = g_x11.XRRGetOutputPrimary ? g_x11.XRRGetOutputPrimary(dpy, root) : 0;
        if (res) {
            for (int i = 0; i < res->ncrtc && written < max_count; ++i) {
                XRRCrtc *c = g_x11.XRRGetCrtcInfo(dpy, res, res->crtcs[i]);
                if (!c) continue;
                if (c->width > 0 && c->height > 0 && c->noutput > 0) {
                    int is_prim = 0;
                    for (int k = 0; k < c->noutput; ++k) {
                        if (c->outputs[k] == prim_out) is_prim = 1;
                    }
                    out_rects[written * 5 + 0] = c->x;
                    out_rects[written * 5 + 1] = c->y;
                    out_rects[written * 5 + 2] = (int32_t)c->width;
                    out_rects[written * 5 + 3] = (int32_t)c->height;
                    out_rects[written * 5 + 4] = is_prim;
                    written++;
                }
                g_x11.XRRFreeCrtcInfo(c);
            }
            g_x11.XRRFreeScreenResources(res);
        }
    }
    if (written == 0 && max_count > 0) {
        out_rects[0] = 0; out_rects[1] = 0;
        out_rects[2] = g_x11.XDisplayWidth(dpy, scr);
        out_rects[3] = g_x11.XDisplayHeight(dpy, scr);
        out_rects[4] = 1;
        written = 1;
    } else if (written > 0) {
        int any_prim = 0;
        for (int32_t i = 0; i < written; ++i) if (out_rects[i * 5 + 4]) any_prim = 1;
        if (!any_prim) out_rects[4] = 1;
    }
    g_x11.XCloseDisplay(dpy);
    return written;
}

int32_t biopsy_linux_x11_list_windows(int32_t *out_rects, int32_t max_count) {
    if (!load_x11()) return 0;
    XDisplay *dpy = g_x11.XOpenDisplay(NULL);
    if (!dpy) return 0;
    int scr = g_x11.XDefaultScreen(dpy);
    XWindow root = g_x11.XRootWindow(dpy, scr);
    XAtom list_atom = g_x11.XInternAtom(dpy, "_NET_CLIENT_LIST_STACKING", 1);
    int32_t written = 0;
    if (list_atom) {
        XAtom actual_type = 0;
        int actual_fmt = 0;
        unsigned long nitems = 0, bytes_after = 0;
        unsigned char *prop = NULL;
        if (g_x11.XGetWindowProperty(dpy, root, list_atom, 0, 256, 0, 33 /* XA_WINDOW */,
                &actual_type, &actual_fmt, &nitems, &bytes_after, &prop) == 0 && prop) {
            XWindow *wins = (XWindow *)prop;
            for (long i = (long)nitems - 1; i >= 0 && written < max_count; --i) {
                XWinAttrs attr;
                if (!g_x11.XGetWindowAttributes(dpy, wins[i], &attr)) continue;
                if (attr.map_state != 2 /* IsViewable */ || attr.width < 24 || attr.height < 24) continue;
                int rx = 0, ry = 0;
                XWindow child = 0;
                g_x11.XTranslateCoordinates(dpy, wins[i], root, 0, 0, &rx, &ry, &child);
                out_rects[written * 4 + 0] = rx;
                out_rects[written * 4 + 1] = ry;
                out_rects[written * 4 + 2] = attr.width;
                out_rects[written * 4 + 3] = attr.height;
                written++;
            }
            g_x11.XFree(prop);
        }
    }
    g_x11.XCloseDisplay(dpy);
    return written;
}

static int mask_shift(unsigned long m) {
    int s = 0;
    if (!m) return 0;
    while ((m & 1ul) == 0) { m >>= 1; s++; }
    return s;
}

int32_t biopsy_linux_x11_capture_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t *out_bgra, int32_t out_cap) {
    if (!load_x11() || w <= 0 || h <= 0) return 0;
    size_t need = (size_t)w * (size_t)h * 4u;
    if ((size_t)out_cap < need) return 0;
    XDisplay *dpy = g_x11.XOpenDisplay(NULL);
    if (!dpy) return 0;
    int scr = g_x11.XDefaultScreen(dpy);
    XWindow root = g_x11.XRootWindow(dpy, scr);
    int dw = g_x11.XDisplayWidth(dpy, scr);
    int dh = g_x11.XDisplayHeight(dpy, scr);
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    int cw = (x + w > dw) ? (dw - x) : w;
    int ch = (y + h > dh) ? (dh - y) : h;
    if (cw <= 0 || ch <= 0) { g_x11.XCloseDisplay(dpy); return 0; }

    XImg *img = g_x11.XGetImage(dpy, root, x, y, (unsigned int)cw, (unsigned int)ch, ~0ul, 2 /* ZPixmap */);
    if (!img) { g_x11.XCloseDisplay(dpy); return 0; }

    memset(out_bgra, 0, need);
    int rs = mask_shift(img->red_mask);
    int gs = mask_shift(img->green_mask);
    int bs = mask_shift(img->blue_mask);
    int fast_bgra = (img->bits_per_pixel == 32 && img->red_mask == 0xFF0000ul && img->green_mask == 0xFF00ul && img->blue_mask == 0xFFul);

    for (int row = 0; row < ch; ++row) {
        uint8_t *dst = out_bgra + (size_t)row * (size_t)w * 4u;
        if (fast_bgra) {
            const uint8_t *src = (const uint8_t *)img->data + (size_t)row * (size_t)img->bytes_per_line;
            memcpy(dst, src, (size_t)cw * 4u);
            for (int col = 0; col < cw; ++col) dst[col * 4 + 3] = 255;
        } else {
            for (int col = 0; col < cw; ++col) {
                unsigned long px = img->f.get_pixel(img, col, row);
                dst[col * 4 + 0] = (uint8_t)((px & img->blue_mask) >> bs);
                dst[col * 4 + 1] = (uint8_t)((px & img->green_mask) >> gs);
                dst[col * 4 + 2] = (uint8_t)((px & img->red_mask) >> rs);
                dst[col * 4 + 3] = 255;
            }
        }
    }
    img->f.destroy_image(img);
    g_x11.XCloseDisplay(dpy);
    return 1;
}

int32_t biopsy_linux_x11_cursor_pos(int32_t *out_xy) {
    if (!load_x11()) return 0;
    XDisplay *dpy = g_x11.XOpenDisplay(NULL);
    if (!dpy) return 0;
    XWindow root = g_x11.XRootWindow(dpy, g_x11.XDefaultScreen(dpy));
    XWindow r = 0, c = 0;
    int rx = 0, ry = 0, wx = 0, wy = 0;
    unsigned int mask = 0;
    int ok = g_x11.XQueryPointer(dpy, root, &r, &c, &rx, &ry, &wx, &wy, &mask);
    g_x11.XCloseDisplay(dpy);
    if (!ok) return 0;
    out_xy[0] = rx;
    out_xy[1] = ry;
    return 1;
}

/* Native X11 interactive window */
typedef struct {
    XDisplay *dpy;
    int scr;
    XWindow win;
    XAtom wm_delete;
    int w, h;
    int grabbed;
    uint64_t last_click_ms;
    int last_click_x, last_click_y;
} LinuxWin;

static uint64_t mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000l);
}

static int32_t map_x_mods(unsigned int st) {
    int32_t m = 0;
    if (st & 1u) m |= BIOPSY_MOD_SHIFT;
    if (st & 4u) m |= BIOPSY_MOD_CTRL;
    if (st & 8u) m |= BIOPSY_MOD_ALT;
    return m;
}

static int32_t map_x_keysym(XKeySym ks) {
    if (ks == 0xFF1B) return 27; /* Esc */
    if (ks == 0xFF0D || ks == 0xFF8D) return 13; /* Enter */
    if (ks == 0xFF09) return 9;  /* Tab */
    if (ks == 0x0020) return 32; /* Space */
    if (ks == 0xFF08) return 8;  /* Backspace */
    if (ks == 0xFF51) return 37; /* Left */
    if (ks == 0xFF52) return 38; /* Up */
    if (ks == 0xFF53) return 39; /* Right */
    if (ks == 0xFF54) return 40; /* Down */
    if (ks >= 'a' && ks <= 'z') return (int32_t)(ks - 'a' + 'A');
    if (ks >= 'A' && ks <= 'Z') return (int32_t)ks;
    if (ks >= '0' && ks <= '9') return (int32_t)ks;
    return 0;
}

uint64_t biopsy_unix_win_open(int32_t kind, int32_t x, int32_t y, int32_t w, int32_t h, int32_t offscreen, const uint8_t *title, int32_t title_len) {
    if (!biopsy_linux_x11_has_display() || w <= 0 || h <= 0) return 0;
    XDisplay *dpy = g_x11.XOpenDisplay(NULL);
    if (!dpy) return 0;
    int scr = g_x11.XDefaultScreen(dpy);
    XWindow root = g_x11.XRootWindow(dpy, scr);

    XSetWinAttrs attrs;
    memset(&attrs, 0, sizeof(attrs));
    attrs.override_redirect = (kind != BIOPSY_WIN_MARKUP || offscreen) ? 1 : 0;
    /* KeyPress|KeyRelease|ButtonPress|ButtonRelease|PointerMotion|StructureNotify */
    attrs.event_mask = (1l << 0) | (1l << 1) | (1l << 2) | (1l << 3) | (1l << 6) | (1l << 17);
    unsigned long vmask = (1ul << 9) | (1ul << 11); /* CWOverrideRedirect | CWEventMask */
    int wx = offscreen ? -32000 : x;
    int wy = offscreen ? -32000 : y;

    XWindow win = g_x11.XCreateWindow(
        dpy, root, wx, wy, (unsigned int)w, (unsigned int)h, 0,
        g_x11.XDefaultDepth(dpy, scr), 1 /* InputOutput */,
        g_x11.XDefaultVisual(dpy, scr), vmask, &attrs
    );
    if (!win) { g_x11.XCloseDisplay(dpy); return 0; }

    char tbuf[128] = "biopsy";
    if (title && title_len > 0) {
        int n = title_len < 127 ? title_len : 127;
        memcpy(tbuf, title, (size_t)n);
        tbuf[n] = '\0';
    }
    g_x11.XStoreName(dpy, win, tbuf);
    XAtom wm_del = g_x11.XInternAtom(dpy, "WM_DELETE_WINDOW", 0);
    g_x11.XSetWMProtocols(dpy, win, &wm_del, 1);

    g_x11.XMapRaised(dpy, win);
    int grabbed = 0;
    if (kind == BIOPSY_WIN_OVERLAY && !offscreen) {
        g_x11.XSync(dpy, 0);
        if (g_x11.XGrabKeyboard(dpy, win, 1, 1 /* GrabModeAsync */, 1, 0 /* CurrentTime */) == 0) {
            grabbed = 1;
        }
    }
    g_x11.XFlush(dpy);

    LinuxWin *lw = (LinuxWin *)calloc(1, sizeof(LinuxWin));
    lw->dpy = dpy; lw->scr = scr; lw->win = win; lw->wm_delete = wm_del;
    lw->w = w; lw->h = h; lw->grabbed = grabbed;
    return (uint64_t)(uintptr_t)lw;
}

int32_t biopsy_unix_win_present(uint64_t handle, const uint8_t *bgra, int32_t w, int32_t h) {
    LinuxWin *lw = (LinuxWin *)(uintptr_t)handle;
    if (!lw || !lw->dpy || !bgra || w <= 0 || h <= 0) return 0;
    size_t len = (size_t)w * (size_t)h * 4u;
    char *copy = (char *)malloc(len);
    if (!copy) return 0;
    memcpy(copy, bgra, len);
    XImg *img = g_x11.XCreateImage(
        lw->dpy, g_x11.XDefaultVisual(lw->dpy, lw->scr),
        (unsigned int)g_x11.XDefaultDepth(lw->dpy, lw->scr),
        2 /* ZPixmap */, 0, copy, (unsigned int)w, (unsigned int)h, 32, w * 4
    );
    if (!img) { free(copy); return 0; }
    g_x11.XPutImage(lw->dpy, lw->win, g_x11.XDefaultGC(lw->dpy, lw->scr), img, 0, 0, 0, 0, (unsigned int)w, (unsigned int)h);
    g_x11.XFlush(lw->dpy);
    img->f.destroy_image(img);
    return 1;
}

int32_t biopsy_unix_win_poll_event(uint64_t handle, int32_t *out_ev6, int32_t wait_ms) {
    LinuxWin *lw = (LinuxWin *)(uintptr_t)handle;
    if (!lw || !lw->dpy || !out_ev6) return 0;
    memset(out_ev6, 0, sizeof(int32_t) * 6);
    if (g_x11.XPending(lw->dpy) == 0 && wait_ms > 0) {
        struct pollfd pfd;
        pfd.fd = g_x11.XConnectionNumber(lw->dpy);
        pfd.events = POLLIN;
        pfd.revents = 0;
        if (poll(&pfd, 1, wait_ms) <= 0) return 0;
    }
    while (g_x11.XPending(lw->dpy) > 0) {
        XEv ev;
        g_x11.XNextEvent(lw->dpy, &ev);
        if (ev.type == 6 /* MotionNotify */) {
            out_ev6[0] = BIOPSY_EV_MOUSE_MOVE;
            out_ev6[1] = ev.xmotion.x; out_ev6[2] = ev.xmotion.y;
            out_ev6[5] = map_x_mods(ev.xmotion.state);
            return 1;
        } else if (ev.type == 4 /* ButtonPress */) {
            int btn = (int)ev.xbutton.button;
            if (btn == 4 || btn == 5) {
                out_ev6[0] = BIOPSY_EV_WHEEL;
                out_ev6[1] = (btn == 4) ? 120 : -120;
                out_ev6[2] = ev.xbutton.x; out_ev6[3] = ev.xbutton.y;
                out_ev6[5] = map_x_mods(ev.xbutton.state);
                return 1;
            }
            uint64_t now = mono_ms();
            int dbl = (btn == 1 && now - lw->last_click_ms < 350 &&
                abs(ev.xbutton.x - lw->last_click_x) < 6 && abs(ev.xbutton.y - lw->last_click_y) < 6);
            if (btn == 1) { lw->last_click_ms = now; lw->last_click_x = ev.xbutton.x; lw->last_click_y = ev.xbutton.y; }
            out_ev6[0] = dbl ? BIOPSY_EV_DBLCLICK : BIOPSY_EV_MOUSE_DOWN;
            out_ev6[1] = ev.xbutton.x; out_ev6[2] = ev.xbutton.y;
            out_ev6[3] = (btn == 3) ? 2 : 1;
            out_ev6[5] = map_x_mods(ev.xbutton.state);
            return 1;
        } else if (ev.type == 5 /* ButtonRelease */) {
            int btn = (int)ev.xbutton.button;
            if (btn == 4 || btn == 5) continue;
            out_ev6[0] = BIOPSY_EV_MOUSE_UP;
            out_ev6[1] = ev.xbutton.x; out_ev6[2] = ev.xbutton.y;
            out_ev6[3] = (btn == 3) ? 2 : 1;
            out_ev6[5] = map_x_mods(ev.xbutton.state);
            return 1;
        } else if (ev.type == 2 || ev.type == 3 /* KeyPress / KeyRelease */) {
            XKeySym ks = g_x11.XLookupKeysym(&ev.xkey, 0);
            out_ev6[0] = (ev.type == 2) ? BIOPSY_EV_KEY_DOWN : BIOPSY_EV_KEY_UP;
            out_ev6[1] = map_x_keysym(ks);
            out_ev6[5] = map_x_mods(ev.xkey.state);
            return 1;
        } else if (ev.type == 33 /* ClientMessage */ && (XAtom)ev.xclient.data.l[0] == lw->wm_delete) {
            out_ev6[0] = BIOPSY_EV_CLOSE;
            return 1;
        } else if (ev.type == 22 /* ConfigureNotify */) {
            if (ev.xconfigure.width != lw->w || ev.xconfigure.height != lw->h) {
                lw->w = ev.xconfigure.width; lw->h = ev.xconfigure.height;
                out_ev6[0] = BIOPSY_EV_RESIZE;
                out_ev6[1] = lw->w; out_ev6[2] = lw->h;
                return 1;
            }
        }
    }
    return 0;
}

int32_t biopsy_unix_win_move(uint64_t handle, int32_t x, int32_t y, int32_t w, int32_t h) {
    LinuxWin *lw = (LinuxWin *)(uintptr_t)handle;
    if (!lw || !lw->dpy) return 0;
    lw->w = w; lw->h = h;
    g_x11.XMoveResizeWindow(lw->dpy, lw->win, x, y, (unsigned int)w, (unsigned int)h);
    g_x11.XFlush(lw->dpy);
    return 1;
}

int32_t biopsy_unix_win_set_opacity(uint64_t handle, int32_t alpha_0_255) {
    LinuxWin *lw = (LinuxWin *)(uintptr_t)handle;
    if (!lw || !lw->dpy) return 0;
    XAtom op = g_x11.XInternAtom(lw->dpy, "_NET_WM_WINDOW_OPACITY", 0);
    if (!op) return 0;
    uint32_t val = (uint32_t)((double)(alpha_0_255 < 38 ? 38 : (alpha_0_255 > 255 ? 255 : alpha_0_255)) / 255.0 * 4294967295.0);
    g_x11.XChangeProperty(lw->dpy, lw->win, op, 6 /* XA_CARDINAL */, 32, 0, (const unsigned char *)&val, 1);
    g_x11.XFlush(lw->dpy);
    return 1;
}

void biopsy_unix_win_close(uint64_t handle) {
    LinuxWin *lw = (LinuxWin *)(uintptr_t)handle;
    if (!lw) return;
    if (lw->dpy) {
        if (lw->grabbed) g_x11.XUngrabKeyboard(lw->dpy, 0);
        g_x11.XDestroyWindow(lw->dpy, lw->win);
        g_x11.XFlush(lw->dpy);
        g_x11.XCloseDisplay(lw->dpy);
    }
    free(lw);
}

/* Global X11 Print hotkey listener for daemon mode */
static XDisplay *g_hk_dpy = NULL;
static XWindow g_hk_root = 0;
static XKeyCode g_kc_print = 0;

int32_t biopsy_unix_daemon_setup(int32_t enable_hooks, int32_t offscreen) {
    if (!enable_hooks || offscreen || !biopsy_linux_x11_has_display()) return 1;
    g_hk_dpy = g_x11.XOpenDisplay(NULL);
    if (!g_hk_dpy) return 1;
    g_hk_root = g_x11.XRootWindow(g_hk_dpy, g_x11.XDefaultScreen(g_hk_dpy));
    g_kc_print = g_x11.XKeysymToKeycode(g_hk_dpy, 0xFF61 /* XK_Print */);
    if (g_kc_print) {
        unsigned int mods[4] = {0, 1u /* Shift */, 4u /* Ctrl */, 16u /* NumLock */};
        for (int i = 0; i < 4; ++i) {
            g_x11.XGrabKey(g_hk_dpy, (int)g_kc_print, mods[i], g_hk_root, 0, 1, 1);
        }
        g_x11.XSelectInput(g_hk_dpy, g_hk_root, 1l << 0 /* KeyPressMask */);
        g_x11.XFlush(g_hk_dpy);
    }
    return 1;
}

int32_t biopsy_unix_daemon_poll_hotkey(uint8_t *out_buf, int32_t out_cap) {
    if (!g_hk_dpy || !out_buf || out_cap <= 0) return 0;
    while (g_x11.XPending(g_hk_dpy) > 0) {
        XEv ev;
        g_x11.XNextEvent(g_hk_dpy, &ev);
        if (ev.type == 2 && ev.xkey.keycode == g_kc_print) {
            const char *verb = (ev.xkey.state & 1u) ? "capture last"
                             : (ev.xkey.state & 4u) ? "capture screen"
                             : "capture region";
            size_t n = strlen(verb);
            if ((int32_t)n > out_cap) n = (size_t)out_cap;
            memcpy(out_buf, verb, n);
            return (int32_t)n;
        }
    }
    return 0;
}

void biopsy_unix_daemon_teardown(void) {
    if (g_hk_dpy) {
        if (g_kc_print) g_x11.XUngrabKey(g_hk_dpy, (int)g_kc_print, (1u << 15) /* AnyModifier */, g_hk_root);
        g_x11.XCloseDisplay(g_hk_dpy);
        g_hk_dpy = NULL;
    }
}

/* Crisp built-in 5x7 ASCII font (32..126) with smooth supersampled scaling into BGRA. */
static const uint8_t FONT5X7[95][7] = {
    {0,0,0,0,0,0,0},{4,4,4,4,4,0,4},{10,10,0,0,0,0,0},{10,31,10,10,31,10,0},
    {4,15,20,14,5,30,4},{24,25,2,4,8,19,3},{8,20,20,8,21,18,13},{4,4,0,0,0,0,0},
    {2,4,8,8,8,4,2},{8,4,2,2,2,4,8},{0,4,21,14,21,4,0},{0,4,4,31,4,4,0},
    {0,0,0,0,4,4,8},{0,0,0,31,0,0,0},{0,0,0,0,0,4,0},{0,1,2,4,8,16,0},
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,6,8,16,31},{14,17,1,6,1,17,14},
    {2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14},{14,17,17,15,1,2,12},{0,4,0,0,0,4,0},{0,4,0,0,4,4,8},
    {2,4,8,16,8,4,2},{0,0,31,0,31,0,0},{8,4,2,1,2,4,8},{14,17,1,6,4,0,4},
    {14,17,23,21,23,16,14},{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
    {28,18,17,17,17,18,28},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,19,17,17,15},
    {17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{1,1,1,1,17,17,14},{17,18,20,24,20,18,17},
    {16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{14,17,16,14,1,17,14},
    {31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,27,17},
    {17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},{14,8,8,8,8,8,14},
    {0,16,8,4,2,1,0},{14,2,2,2,2,2,14},{4,10,17,0,0,0,0},{0,0,0,0,0,0,31},
    {8,4,0,0,0,0,0},{0,0,14,1,15,17,15},{16,16,30,17,17,17,30},{0,0,14,17,16,17,14},
    {1,1,15,17,17,17,15},{0,0,14,17,31,16,14},{6,8,30,8,8,8,8},{0,0,15,17,15,1,14},
    {16,16,30,17,17,17,17},{4,0,12,4,4,4,14},{2,0,6,2,2,18,12},{16,16,18,20,24,20,18},
    {12,4,4,4,4,4,14},{0,0,26,21,21,17,17},{0,0,30,17,17,17,17},{0,0,14,17,17,17,14},
    {0,0,30,17,30,16,16},{0,0,15,17,15,1,1},{0,0,22,25,16,16,16},{0,0,15,16,14,1,30},
    {8,8,30,8,8,9,6},{0,0,17,17,17,17,15},{0,0,17,17,17,10,4},{0,0,17,17,21,21,10},
    {0,0,17,10,4,10,17},{0,0,17,17,15,1,14},{0,0,31,2,4,8,31},{6,8,8,16,8,8,6},
    {4,4,4,4,4,4,4},{12,2,2,1,2,2,12},{0,0,10,21,0,0,0}
};

static int glyph_adv(int32_t size_px) {
    int cell = (size_px * 6 + 4) / 9;
    return cell < 6 ? 6 : cell;
}

int32_t biopsy_unix_measure_text(const uint8_t *text, int32_t text_len, int32_t size_px, int32_t bold, int32_t mono, int32_t *out_wh2) {
    (void)bold; (void)mono;
    if (!out_wh2) return 0;
    int32_t len = (text && text_len > 0) ? text_len : 0;
    out_wh2[0] = len * glyph_adv(size_px);
    out_wh2[1] = size_px > 6 ? size_px : 10;
    return 1;
}

static void blend_px(uint8_t *bgra, int32_t bw, int32_t bh, int32_t x, int32_t y, int32_t r, int32_t g, int32_t b, float a) {
    if (x < 0 || y < 0 || x >= bw || y >= bh || a <= 0.01f) return;
    if (a > 1.0f) a = 1.0f;
    size_t off = ((size_t)y * (size_t)bw + (size_t)x) * 4u;
    float inv = 1.0f - a;
    bgra[off + 0] = (uint8_t)(b * a + bgra[off + 0] * inv);
    bgra[off + 1] = (uint8_t)(g * a + bgra[off + 1] * inv);
    bgra[off + 2] = (uint8_t)(r * a + bgra[off + 2] * inv);
    bgra[off + 3] = 255;
}

int32_t biopsy_unix_draw_text(
    uint8_t *bgra, int32_t buf_w, int32_t buf_h,
    int32_t x, int32_t y, int32_t w, int32_t h,
    const uint8_t *text, int32_t text_len,
    int32_t size_px, int32_t bold, int32_t mono,
    int32_t r, int32_t g, int32_t b, int32_t a, int32_t align
) {
    (void)mono;
    if (!bgra || buf_w <= 0 || buf_h <= 0 || !text || text_len <= 0) return 0;
    int adv = glyph_adv(size_px);
    int gh = (size_px * 7) / 9;
    if (gh < 7) gh = 7;
    int gw = (adv * 5) / 6;
    if (gw < 5) gw = 5;
    int tw = text_len * adv;
    int ox = x;
    if (align == BIOPSY_ALIGN_CENTER) ox = x + (w - tw) / 2;
    else if (align == BIOPSY_ALIGN_RIGHT) ox = x + w - tw;
    int oy = y + (h - gh) / 2;
    float base_a = (float)a / 255.0f;

    for (int32_t ci = 0; ci < text_len; ++ci) {
        uint8_t ch = text[ci];
        if (ch < 32 || ch > 126) ch = '?';
        const uint8_t *rows = FONT5X7[ch - 32];
        int gx0 = ox + ci * adv;
        for (int py = 0; py < gh; ++py) {
            int sy = (py * 7) / gh;
            for (int px = 0; px < gw; ++px) {
                int sx = (px * 5) / gw;
                int bit = (rows[sy] >> (4 - sx)) & 1;
                if (bit) {
                    int tx = gx0 + px;
                    int ty = oy + py;
                    if (tx >= x && tx < x + w && ty >= y && ty < y + h) {
                        blend_px(bgra, buf_w, buf_h, tx, ty, r, g, b, base_a);
                        if (bold && tx + 1 < x + w) {
                            blend_px(bgra, buf_w, buf_h, tx + 1, ty, r, g, b, base_a * 0.7f);
                        }
                    }
                }
            }
        }
    }
    return 1;
}
