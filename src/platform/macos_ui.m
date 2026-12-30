/* Native macOS UI backend: NSApplication, NSWindow (overlay/markup/card/pin),
 * CGImage framebuffer blitting, CoreText BGRA text rendering, NSStatusBar tray, and Carbon hotkeys. */
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <Carbon/Carbon.h>
#include <string.h>
#include "unix_abi.h"

#define EV_QUEUE_CAP 64

typedef struct {
    int32_t data[6];
} BiopsyEv;

@interface BiopsyView : NSView {
    CGImageRef _image;
    BiopsyEv _queue[EV_QUEUE_CAP];
    int _head;
    int _tail;
}
@property (nonatomic, assign) BOOL closed;
- (void)pushEv:(int32_t)t a:(int32_t)a b:(int32_t)b c:(int32_t)c d:(int32_t)d mods:(int32_t)mods;
- (BOOL)popEv:(int32_t *)out6;
- (void)setBGRA:(const uint8_t *)bgra width:(int32_t)w height:(int32_t)h;
@end

static int32_t map_ns_mods(NSEventModifierFlags flags) {
    int32_t m = 0;
    if (flags & NSEventModifierFlagShift) m |= BIOPSY_MOD_SHIFT;
    if (flags & (NSEventModifierFlagCommand | NSEventModifierFlagControl)) m |= BIOPSY_MOD_CTRL;
    if (flags & NSEventModifierFlagOption) m |= BIOPSY_MOD_ALT;
    return m;
}

static int32_t map_mac_key(NSEvent *ev) {
    unsigned short kc = ev.keyCode;
    if (kc == 53) return 27;  /* Esc */
    if (kc == 36 || kc == 76) return 13; /* Enter */
    if (kc == 48) return 9;   /* Tab */
    if (kc == 49) return 32;  /* Space */
    if (kc == 51) return 8;   /* Backspace */
    if (kc == 123) return 37; /* Left */
    if (kc == 126) return 38; /* Up */
    if (kc == 124) return 39; /* Right */
    if (kc == 125) return 40; /* Down */
    NSString *chars = ev.charactersIgnoringModifiers.lowercaseString;
    if (chars.length > 0) {
        unichar ch = [chars characterAtIndex:0];
        if (ch >= 'a' && ch <= 'z') return (int32_t)(ch - 'a' + 'A');
        if (ch >= '0' && ch <= '9') return (int32_t)ch;
    }
    return 0;
}

@implementation BiopsyView

- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }

- (void)dealloc {
    if (_image) CGImageRelease(_image);
}

- (void)pushEv:(int32_t)t a:(int32_t)a b:(int32_t)b c:(int32_t)c d:(int32_t)d mods:(int32_t)mods {
    int next = (_tail + 1) % EV_QUEUE_CAP;
    if (next == _head) _head = (_head + 1) % EV_QUEUE_CAP;
    _queue[_tail].data[0] = t;
    _queue[_tail].data[1] = a;
    _queue[_tail].data[2] = b;
    _queue[_tail].data[3] = c;
    _queue[_tail].data[4] = d;
    _queue[_tail].data[5] = mods;
    _tail = next;
}

- (BOOL)popEv:(int32_t *)out6 {
    if (_head == _tail) return NO;
    memcpy(out6, _queue[_head].data, sizeof(int32_t) * 6);
    _head = (_head + 1) % EV_QUEUE_CAP;
    return YES;
}

- (void)setBGRA:(const uint8_t *)bgra width:(int32_t)w height:(int32_t)h {
    if (!bgra || w <= 0 || h <= 0) return;
    size_t len = (size_t)w * (size_t)h * 4u;
    NSData *copy = [NSData dataWithBytes:bgra length:len];
    CGDataProviderRef prov = CGDataProviderCreateWithCFData((__bridge CFDataRef)copy);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGBitmapInfo info = kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst;
    CGImageRef img = CGImageCreate((size_t)w, (size_t)h, 8, 32, (size_t)w * 4u, cs, info, prov, NULL, false, kCGRenderingIntentDefault);
    CGColorSpaceRelease(cs);
    CGDataProviderRelease(prov);
    if (_image) CGImageRelease(_image);
    _image = img;
    [self setNeedsDisplay:YES];
    [self displayIfNeeded];
}

- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    if (!_image) return;
    CGContextRef ctx = [NSGraphicsContext currentContext].CGContext;
    if (!ctx) return;
    NSRect b = self.bounds;
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, 0, b.size.height);
    CGContextScaleCTM(ctx, 1.0, -1.0);
    CGContextDrawImage(ctx, CGRectMake(0, 0, b.size.width, b.size.height), _image);
    CGContextRestoreGState(ctx);
}

- (void)mouseMoved:(NSEvent *)ev {
    NSPoint p = [self convertPoint:ev.locationInWindow fromView:nil];
    [self pushEv:BIOPSY_EV_MOUSE_MOVE a:(int32_t)llround(p.x) b:(int32_t)llround(p.y) c:0 d:0 mods:map_ns_mods(ev.modifierFlags)];
}

- (void)mouseDragged:(NSEvent *)ev { [self mouseMoved:ev]; }

- (void)mouseDown:(NSEvent *)ev {
    NSPoint p = [self convertPoint:ev.locationInWindow fromView:nil];
    int32_t kind = (ev.clickCount >= 2) ? BIOPSY_EV_DBLCLICK : BIOPSY_EV_MOUSE_DOWN;
    [self pushEv:kind a:(int32_t)llround(p.x) b:(int32_t)llround(p.y) c:1 d:0 mods:map_ns_mods(ev.modifierFlags)];
}

- (void)mouseUp:(NSEvent *)ev {
    NSPoint p = [self convertPoint:ev.locationInWindow fromView:nil];
    [self pushEv:BIOPSY_EV_MOUSE_UP a:(int32_t)llround(p.x) b:(int32_t)llround(p.y) c:1 d:0 mods:map_ns_mods(ev.modifierFlags)];
}

- (void)rightMouseDown:(NSEvent *)ev {
    NSPoint p = [self convertPoint:ev.locationInWindow fromView:nil];
    [self pushEv:BIOPSY_EV_MOUSE_DOWN a:(int32_t)llround(p.x) b:(int32_t)llround(p.y) c:2 d:0 mods:map_ns_mods(ev.modifierFlags)];
}

- (void)scrollWheel:(NSEvent *)ev {
    NSPoint p = [self convertPoint:ev.locationInWindow fromView:nil];
    int32_t dy = (int32_t)llround(ev.scrollingDeltaY * (ev.hasPreciseScrollingDeltas ? 1.0 : 24.0));
    [self pushEv:BIOPSY_EV_WHEEL a:dy b:(int32_t)llround(p.x) c:(int32_t)llround(p.y) d:0 mods:map_ns_mods(ev.modifierFlags)];
}

- (void)keyDown:(NSEvent *)ev {
    int32_t vk = map_mac_key(ev);
    [self pushEv:BIOPSY_EV_KEY_DOWN a:vk b:0 c:0 d:0 mods:map_ns_mods(ev.modifierFlags)];
}

- (void)keyUp:(NSEvent *)ev {
    int32_t vk = map_mac_key(ev);
    [self pushEv:BIOPSY_EV_KEY_UP a:vk b:0 c:0 d:0 mods:map_ns_mods(ev.modifierFlags)];
}

@end

@interface BiopsyWinDelegate : NSObject <NSWindowDelegate>
@property (nonatomic, weak) BiopsyView *view;
@end

@implementation BiopsyWinDelegate
- (void)windowWillClose:(NSNotification *)n {
    (void)n;
    self.view.closed = YES;
    [self.view pushEv:BIOPSY_EV_CLOSE a:0 b:0 c:0 d:0 mods:0];
}
@end

typedef struct {
    NSWindow *win;
    BiopsyView *view;
    BiopsyWinDelegate *del;
} BiopsyMacWin;

static BOOL g_app_ready = NO;
static void ensure_ns_app(void) {
    if (g_app_ready) return;
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];
    g_app_ready = YES;
}

static CGFloat primary_screen_h(void) {
    CGRect b = CGDisplayBounds(CGMainDisplayID());
    return b.size.height > 0 ? b.size.height : 900.0;
}

uint64_t biopsy_unix_win_open(int32_t kind, int32_t x, int32_t y, int32_t w, int32_t h, int32_t offscreen, const uint8_t *title, int32_t title_len) {
    @autoreleasepool {
        ensure_ns_app();
        CGFloat ph = primary_screen_h();
        CGFloat nx = offscreen ? -32000.0 : (CGFloat)x;
        CGFloat ny = offscreen ? -32000.0 : (ph - (CGFloat)(y + h));
        NSRect rect = NSMakeRect(nx, ny, (CGFloat)w, (CGFloat)h);

        NSWindowStyleMask mask = NSWindowStyleMaskBorderless;
        if (kind == BIOPSY_WIN_MARKUP) {
            mask = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable;
        }
        NSWindow *win = [[NSWindow alloc] initWithContentRect:rect styleMask:mask backing:NSBackingStoreBuffered defer:NO];
        if (!win) return 0;

        NSString *t = (title && title_len > 0)
            ? [[NSString alloc] initWithBytes:title length:(NSUInteger)title_len encoding:NSUTF8StringEncoding]
            : @"biopsy";
        win.title = t ?: @"biopsy";
        win.acceptsMouseMovedEvents = YES;
        win.releasedWhenClosed = NO;

        if (kind == BIOPSY_WIN_OVERLAY) {
            win.level = offscreen ? NSNormalWindowLevel : NSScreenSaverWindowLevel;
            win.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary;
            win.hasShadow = NO;
            win.opaque = YES;
        } else if (kind == BIOPSY_WIN_CARD || kind == BIOPSY_WIN_PIN) {
            win.level = NSFloatingWindowLevel;
            win.hasShadow = YES;
            win.backgroundColor = [NSColor clearColor];
            win.opaque = NO;
        }

        BiopsyView *view = [[BiopsyView alloc] initWithFrame:NSMakeRect(0, 0, (CGFloat)w, (CGFloat)h)];
        BiopsyWinDelegate *del = [[BiopsyWinDelegate alloc] init];
        del.view = view;
        win.delegate = del;
        win.contentView = view;

        if (offscreen) {
            [win orderFront:nil];
        } else if (kind == BIOPSY_WIN_CARD) {
            [win orderFrontRegardless];
        } else {
            [NSApp activateIgnoringOtherApps:YES];
            [win makeKeyAndOrderFront:nil];
            [win makeFirstResponder:view];
        }

        BiopsyMacWin *box = (BiopsyMacWin *)calloc(1, sizeof(BiopsyMacWin));
        box->win = win;
        box->view = view;
        box->del = del;
        return (uint64_t)(uintptr_t)box;
    }
}

int32_t biopsy_unix_win_present(uint64_t handle, const uint8_t *bgra, int32_t w, int32_t h) {
    @autoreleasepool {
        BiopsyMacWin *box = (BiopsyMacWin *)(uintptr_t)handle;
        if (!box || !box->view) return 0;
        [box->view setBGRA:bgra width:w height:h];
        return 1;
    }
}

int32_t biopsy_unix_win_poll_event(uint64_t handle, int32_t *out_ev6, int32_t wait_ms) {
    @autoreleasepool {
        BiopsyMacWin *box = (BiopsyMacWin *)(uintptr_t)handle;
        if (!box || !box->view || !out_ev6) return 0;
        if ([box->view popEv:out_ev6]) return 1;

        NSDate *until = (wait_ms > 0)
            ? [NSDate dateWithTimeIntervalSinceNow:(double)wait_ms / 1000.0]
            : [NSDate distantPast];
        NSEvent *ev = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:until inMode:NSDefaultRunLoopMode dequeue:YES];
        if (ev) {
            [NSApp sendEvent:ev];
            [NSApp updateWindows];
        }
        return [box->view popEv:out_ev6] ? 1 : 0;
    }
}

int32_t biopsy_unix_win_move(uint64_t handle, int32_t x, int32_t y, int32_t w, int32_t h) {
    @autoreleasepool {
        BiopsyMacWin *box = (BiopsyMacWin *)(uintptr_t)handle;
        if (!box || !box->win) return 0;
        CGFloat ph = primary_screen_h();
        NSRect f = NSMakeRect((CGFloat)x, ph - (CGFloat)(y + h), (CGFloat)w, (CGFloat)h);
        [box->win setFrame:f display:YES];
        return 1;
    }
}

int32_t biopsy_unix_win_set_opacity(uint64_t handle, int32_t alpha_0_255) {
    @autoreleasepool {
        BiopsyMacWin *box = (BiopsyMacWin *)(uintptr_t)handle;
        if (!box || !box->win) return 0;
        double a = (double)alpha_0_255 / 255.0;
        if (a < 0.15) a = 0.15;
        if (a > 1.0) a = 1.0;
        box->win.alphaValue = a;
        return 1;
    }
}

void biopsy_unix_win_close(uint64_t handle) {
    @autoreleasepool {
        BiopsyMacWin *box = (BiopsyMacWin *)(uintptr_t)handle;
        if (!box) return;
        [box->win orderOut:nil];
        [box->win close];
        box->win = nil;
        box->view = nil;
        box->del = nil;
        free(box);
    }
}

static CTFontRef make_ct_font(int32_t size_px, int32_t bold, int32_t mono) {
    CGFloat sz = (CGFloat)(size_px > 6 ? size_px : 12);
    NSFont *nf = mono
        ? [NSFont monospacedSystemFontOfSize:sz weight:(bold ? NSFontWeightSemibold : NSFontWeightRegular)]
        : [NSFont systemFontOfSize:sz weight:(bold ? NSFontWeightSemibold : NSFontWeightRegular)];
    return (__bridge_retained CTFontRef)nf;
}

int32_t biopsy_unix_measure_text(const uint8_t *text, int32_t text_len, int32_t size_px, int32_t bold, int32_t mono, int32_t *out_wh2) {
    @autoreleasepool {
        if (!out_wh2) return 0;
        if (!text || text_len <= 0) { out_wh2[0] = 0; out_wh2[1] = size_px; return 1; }
        NSString *s = [[NSString alloc] initWithBytes:text length:(NSUInteger)text_len encoding:NSUTF8StringEncoding] ?: @"";
        CTFontRef font = make_ct_font(size_px, bold, mono);
        NSDictionary *attrs = @{ (id)kCTFontAttributeName: (__bridge id)font };
        NSAttributedString *as = [[NSAttributedString alloc] initWithString:s attributes:attrs];
        CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)as);
        CGFloat asc = 0, desc = 0, lead = 0;
        double w = CTLineGetTypographicBounds(line, &asc, &desc, &lead);
        CFRelease(line);
        CFRelease(font);
        out_wh2[0] = (int32_t)ceil(w);
        out_wh2[1] = (int32_t)ceil(asc + desc);
        return 1;
    }
}

int32_t biopsy_unix_draw_text(
    uint8_t *bgra, int32_t buf_w, int32_t buf_h,
    int32_t x, int32_t y, int32_t w, int32_t h,
    const uint8_t *text, int32_t text_len,
    int32_t size_px, int32_t bold, int32_t mono,
    int32_t r, int32_t g, int32_t b, int32_t a, int32_t align
) {
    @autoreleasepool {
        if (!bgra || buf_w <= 0 || buf_h <= 0 || !text || text_len <= 0) return 0;
        NSString *s = [[NSString alloc] initWithBytes:text length:(NSUInteger)text_len encoding:NSUTF8StringEncoding];
        if (!s || s.length == 0) return 0;

        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGBitmapInfo info = kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst;
        CGContextRef ctx = CGBitmapContextCreate(bgra, (size_t)buf_w, (size_t)buf_h, 8, (size_t)buf_w * 4u, cs, info);
        if (!ctx) { CGColorSpaceRelease(cs); return 0; }

        CGFloat comps[4] = { (CGFloat)r / 255.0, (CGFloat)g / 255.0, (CGFloat)b / 255.0, (CGFloat)a / 255.0 };
        CGColorRef col = CGColorCreate(cs, comps);
        CTFontRef font = make_ct_font(size_px, bold, mono);
        NSDictionary *attrs = @{
            (id)kCTFontAttributeName: (__bridge id)font,
            (id)kCTForegroundColorAttributeName: (__bridge id)col,
        };
        NSAttributedString *as = [[NSAttributedString alloc] initWithString:s attributes:attrs];
        CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)as);
        CGFloat asc = 0, desc = 0, lead = 0;
        double tw = CTLineGetTypographicBounds(line, &asc, &desc, &lead);

        CGFloat draw_x = (CGFloat)x;
        if (align == BIOPSY_ALIGN_CENTER) draw_x = (CGFloat)x + ((CGFloat)w - (CGFloat)tw) * 0.5;
        else if (align == BIOPSY_ALIGN_RIGHT) draw_x = (CGFloat)(x + w) - (CGFloat)tw;

        /* CoreGraphics bitmap origin is bottom-left; convert top-left rect (y, h). */
        CGFloat box_bottom = (CGFloat)buf_h - (CGFloat)(y + h);
        CGFloat baseline_y = box_bottom + ((CGFloat)h - (asc + desc)) * 0.5 + desc;

        CGContextSaveGState(ctx);
        CGContextClipToRect(ctx, CGRectMake((CGFloat)x - 2.0, box_bottom - 2.0, (CGFloat)w + 4.0, (CGFloat)h + 4.0));
        CGContextSetTextMatrix(ctx, CGAffineTransformIdentity);
        CGContextSetTextPosition(ctx, draw_x, baseline_y);
        CTLineDraw(line, ctx);
        CGContextRestoreGState(ctx);

        CFRelease(line);
        CFRelease(font);
        CGColorRelease(col);
        CGContextRelease(ctx);
        CGColorSpaceRelease(cs);
        return 1;
    }
}

/* Menu bar tray + Carbon global hotkeys */
static char g_pending_verb[128] = {0};
static NSStatusItem *g_status_item = nil;
static EventHotKeyRef g_hk_region = NULL;
static EventHotKeyRef g_hk_screen = NULL;
static EventHandlerRef g_hk_handler = NULL;

@interface BiopsyTrayTarget : NSObject
- (void)onCaptureRegion:(id)sender;
- (void)onCaptureScreen:(id)sender;
- (void)onQuit:(id)sender;
@end

@implementation BiopsyTrayTarget
- (void)onCaptureRegion:(id)sender { (void)sender; strncpy(g_pending_verb, "capture region", sizeof(g_pending_verb) - 1); }
- (void)onCaptureScreen:(id)sender { (void)sender; strncpy(g_pending_verb, "capture screen", sizeof(g_pending_verb) - 1); }
- (void)onQuit:(id)sender { (void)sender; strncpy(g_pending_verb, "quit", sizeof(g_pending_verb) - 1); }
@end

static BiopsyTrayTarget *g_tray_target = nil;

static OSStatus on_carbon_hotkey(EventHandlerCallRef next, EventRef ev, void *ud) {
    (void)next; (void)ud;
    EventHotKeyID hkid;
    if (GetEventParameter(ev, kEventParamDirectObject, typeEventHotKeyID, NULL, sizeof(hkid), NULL, &hkid) == noErr) {
        if (hkid.id == 1) strncpy(g_pending_verb, "capture region", sizeof(g_pending_verb) - 1);
        else if (hkid.id == 2) strncpy(g_pending_verb, "capture screen", sizeof(g_pending_verb) - 1);
    }
    return noErr;
}

int32_t biopsy_unix_daemon_setup(int32_t enable_hooks, int32_t offscreen) {
    @autoreleasepool {
        ensure_ns_app();
        if (!offscreen && !g_status_item) {
            g_tray_target = [[BiopsyTrayTarget alloc] init];
            g_status_item = [[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength];
            g_status_item.button.title = @"biopsy";
            NSMenu *menu = [[NSMenu alloc] init];
            NSMenuItem *m1 = [[NSMenuItem alloc] initWithTitle:@"Snip Region" action:@selector(onCaptureRegion:) keyEquivalent:@""];
            m1.target = g_tray_target;
            NSMenuItem *m2 = [[NSMenuItem alloc] initWithTitle:@"Snip Screen" action:@selector(onCaptureScreen:) keyEquivalent:@""];
            m2.target = g_tray_target;
            NSMenuItem *m3 = [[NSMenuItem alloc] initWithTitle:@"Quit biopsy" action:@selector(onQuit:) keyEquivalent:@""];
            m3.target = g_tray_target;
            [menu addItem:m1];
            [menu addItem:m2];
            [menu addItem:[NSMenuItem separatorItem]];
            [menu addItem:m3];
            g_status_item.menu = menu;
        }
        if (enable_hooks && !offscreen && !g_hk_handler) {
            EventTypeSpec spec = { kEventClassKeyboard, kEventHotKeyPressed };
            InstallApplicationEventHandler(&on_carbon_hotkey, 1, &spec, NULL, &g_hk_handler);
            EventHotKeyID id1 = { 'BIOP', 1 };
            EventHotKeyID id2 = { 'BIOP', 2 };
            /* Cmd+Shift+4 (keycode 21) and Cmd+Shift+3 (keycode 20) */
            RegisterEventHotKey(21, cmdKey | shiftKey, id1, GetApplicationEventTarget(), 0, &g_hk_region);
            RegisterEventHotKey(20, cmdKey | shiftKey, id2, GetApplicationEventTarget(), 0, &g_hk_screen);
        }
        return 1;
    }
}

int32_t biopsy_unix_daemon_poll_hotkey(uint8_t *out_buf, int32_t out_cap) {
    @autoreleasepool {
        if (!g_app_ready) return 0;
        NSEvent *ev = nil;
        while ((ev = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate distantPast] inMode:NSDefaultRunLoopMode dequeue:YES]) != nil) {
            [NSApp sendEvent:ev];
        }
        if (g_pending_verb[0] == '\0' || !out_buf || out_cap <= 0) return 0;
        size_t n = strlen(g_pending_verb);
        if ((int32_t)n > out_cap) n = (size_t)out_cap;
        memcpy(out_buf, g_pending_verb, n);
        g_pending_verb[0] = '\0';
        return (int32_t)n;
    }
}

void biopsy_unix_daemon_teardown(void) {
    @autoreleasepool {
        if (g_hk_region) { UnregisterEventHotKey(g_hk_region); g_hk_region = NULL; }
        if (g_hk_screen) { UnregisterEventHotKey(g_hk_screen); g_hk_screen = NULL; }
        if (g_hk_handler) { RemoveEventHandler(g_hk_handler); g_hk_handler = NULL; }
        if (g_status_item) {
            [[NSStatusBar systemStatusBar] removeStatusItem:g_status_item];
            g_status_item = nil;
        }
        g_tray_target = nil;
    }
}
