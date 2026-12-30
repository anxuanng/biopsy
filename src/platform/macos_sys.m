/* Native macOS system backend: monitors, ScreenCaptureKit/CG capture, windows,
 * NSPasteboard clipboard, Apple Vision OCR, WAV audio, Unix IPC socket, and LaunchAgent. */
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <Vision/Vision.h>
#import <ImageIO/ImageIO.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <AudioToolbox/AudioToolbox.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
#include "unix_abi.h"

static NSString *str_from_slice(const uint8_t *ptr, int32_t len) {
    if (!ptr || len <= 0) return @"";
    return [[NSString alloc] initWithBytes:ptr length:(NSUInteger)len encoding:NSUTF8StringEncoding] ?: @"";
}

static int32_t copy_cstr(const char *src, uint8_t *dst, int32_t cap) {
    if (!src || !dst || cap <= 0) return 0;
    size_t n = strlen(src);
    if ((int32_t)n > cap) n = (size_t)cap;
    memcpy(dst, src, n);
    return (int32_t)n;
}

static void ensure_parent_dir(const char *path) {
    char buf[1024];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(buf)) return;
    memcpy(buf, path, len + 1);
    for (size_t i = 1; i < len; ++i) {
        if (buf[i] == '/') {
            buf[i] = '\0';
            mkdir(buf, 0755);
            buf[i] = '/';
        }
    }
}

int32_t biopsy_unix_os_kind(void) { return BIOPSY_OS_MACOS; }

int32_t biopsy_unix_is_dark_mode(void) {
    @autoreleasepool {
        NSString *style = [[NSUserDefaults standardUserDefaults] stringForKey:@"AppleInterfaceStyle"];
        return (style && [style caseInsensitiveCompare:@"Dark"] == NSOrderedSame) ? 1 : 0;
    }
}

int32_t biopsy_unix_home_dir(uint8_t *out_buf, int32_t out_cap) {
    const char *home = getenv("HOME");
    return copy_cstr(home ? home : "", out_buf, out_cap);
}

int32_t biopsy_unix_exe_path(uint8_t *out_buf, int32_t out_cap) {
    char buf[2048];
    uint32_t sz = (uint32_t)sizeof(buf);
    if (_NSGetExecutablePath(buf, &sz) != 0) return 0;
    char resolved[2048];
    if (realpath(buf, resolved)) return copy_cstr(resolved, out_buf, out_cap);
    return copy_cstr(buf, out_buf, out_cap);
}

int32_t biopsy_unix_timestamp(uint8_t *out_buf, int32_t out_cap) {
    time_t now = time(NULL);
    struct tm tm_buf;
    localtime_r(&now, &tm_buf);
    char buf[64];
    int n = snprintf(buf, sizeof(buf), "biopsy-%04d%02d%02d-%02d%02d%02d",
        tm_buf.tm_year + 1900, tm_buf.tm_mon + 1, tm_buf.tm_mday,
        tm_buf.tm_hour, tm_buf.tm_min, tm_buf.tm_sec);
    if (n <= 0) return 0;
    return copy_cstr(buf, out_buf, out_cap);
}

void biopsy_unix_sleep_ms(uint32_t ms) {
    if (ms == 0) return;
    struct timespec ts;
    ts.tv_sec = (time_t)(ms / 1000u);
    ts.tv_nsec = (long)((ms % 1000u) * 1000000u);
    nanosleep(&ts, NULL);
}

int32_t biopsy_unix_open_path(const uint8_t *path, int32_t path_len, int32_t reveal_in_dir) {
    @autoreleasepool {
        NSString *p = str_from_slice(path, path_len);
        if (p.length == 0) return 0;
        NSURL *url = [NSURL fileURLWithPath:p];
        if (reveal_in_dir) {
            [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[url]];
            return 1;
        }
        return [[NSWorkspace sharedWorkspace] openURL:url] ? 1 : 0;
    }
}

int32_t biopsy_unix_play_wav(const uint8_t *wav_ptr, int32_t wav_len) {
    @autoreleasepool {
        if (!wav_ptr || wav_len <= 44) return 0;
        NSData *data = [NSData dataWithBytes:wav_ptr length:(NSUInteger)wav_len];
        NSSound *snd = [[NSSound alloc] initWithData:data];
        if (!snd) return 0;
        return [snd play] ? 1 : 0;
    }
}

int32_t biopsy_unix_list_monitors(int32_t *out_rects, int32_t max_count) {
    if (!out_rects || max_count <= 0) return 0;
    CGDirectDisplayID ids[16];
    uint32_t count = 0;
    if (CGGetActiveDisplayList(16, ids, &count) != kCGErrorSuccess || count == 0) {
        return 0;
    }
    CGDirectDisplayID main_id = CGMainDisplayID();
    int32_t written = 0;
    for (uint32_t i = 0; i < count && written < max_count; ++i) {
        CGRect b = CGDisplayBounds(ids[i]);
        out_rects[written * 5 + 0] = (int32_t)llround(b.origin.x);
        out_rects[written * 5 + 1] = (int32_t)llround(b.origin.y);
        out_rects[written * 5 + 2] = (int32_t)llround(b.size.width);
        out_rects[written * 5 + 3] = (int32_t)llround(b.size.height);
        out_rects[written * 5 + 4] = (ids[i] == main_id) ? 1 : 0;
        written++;
    }
    return written;
}

int32_t biopsy_unix_list_windows(int32_t *out_rects, int32_t max_count) {
    @autoreleasepool {
        if (!out_rects || max_count <= 0) return 0;
        CFArrayRef list = CGWindowListCopyWindowInfo(
            kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements,
            kCGNullWindowID
        );
        if (!list) return 0;
        NSArray *arr = (__bridge_transfer NSArray *)list;
        pid_t self_pid = getpid();
        int32_t written = 0;
        for (NSDictionary *info in arr) {
            if (written >= max_count) break;
            NSNumber *pid = info[(id)kCGWindowOwnerPID];
            if (pid && pid.intValue == self_pid) continue;
            NSNumber *layer = info[(id)kCGWindowLayer];
            if (layer && layer.intValue != 0) continue;
            NSDictionary *bdict = info[(id)kCGWindowBounds];
            CGRect r = CGRectZero;
            if (!bdict || !CGRectMakeWithDictionaryRepresentation((__bridge CFDictionaryRef)bdict, &r)) continue;
            if (r.size.width < 24 || r.size.height < 24) continue;
            out_rects[written * 4 + 0] = (int32_t)llround(r.origin.x);
            out_rects[written * 4 + 1] = (int32_t)llround(r.origin.y);
            out_rects[written * 4 + 2] = (int32_t)llround(r.size.width);
            out_rects[written * 4 + 3] = (int32_t)llround(r.size.height);
            written++;
        }
        return written;
    }
}

static int32_t blit_cgimage_to_bgra(CGImageRef img, int32_t w, int32_t h, uint8_t *out_bgra, int32_t out_cap) {
    if (!img || w <= 0 || h <= 0) return 0;
    size_t need = (size_t)w * (size_t)h * 4u;
    if ((size_t)out_cap < need) return 0;
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGBitmapInfo info = kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst;
    CGContextRef ctx = CGBitmapContextCreate(out_bgra, (size_t)w, (size_t)h, 8, (size_t)w * 4u, cs, info);
    CGColorSpaceRelease(cs);
    if (!ctx) return 0;
    CGContextSetInterpolationQuality(ctx, kCGInterpolationHigh);
    CGContextDrawImage(ctx, CGRectMake(0, 0, (CGFloat)w, (CGFloat)h), img);
    CGContextRelease(ctx);
    for (size_t i = 3; i < need; i += 4) out_bgra[i] = 255;
    return 1;
}

static CGImageRef capture_via_sck(int32_t x, int32_t y, int32_t w, int32_t h) {
    if (@available(macOS 14.0, *)) {
        __block SCShareableContent *content = nil;
        dispatch_semaphore_t sem = dispatch_semaphore_create(0);
        [SCShareableContent getShareableContentExcludingDesktopWindows:NO
                                                   onScreenWindowsOnly:YES
                                                     completionHandler:^(SCShareableContent *sc, NSError *err) {
            (void)err;
            content = sc;
            dispatch_semaphore_signal(sem);
        }];
        if (dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2 * NSEC_PER_SEC))) != 0 || !content) {
            return NULL;
        }
        SCDisplay *target = nil;
        CGRect req = CGRectMake((CGFloat)x, (CGFloat)y, (CGFloat)w, (CGFloat)h);
        for (SCDisplay *d in content.displays) {
            if (CGRectIntersectsRect(d.frame, req)) {
                target = d;
                break;
            }
        }
        if (!target && content.displays.count > 0) target = content.displays[0];
        if (!target) return NULL;

        SCContentFilter *filter = [[SCContentFilter alloc] initWithDisplay:target excludingWindows:@[]];
        SCStreamConfiguration *cfg = [[SCStreamConfiguration alloc] init];
        cfg.width = (size_t)w;
        cfg.height = (size_t)h;
        cfg.showsCursor = NO;
        cfg.sourceRect = CGRectMake((CGFloat)x - target.frame.origin.x, (CGFloat)y - target.frame.origin.y, (CGFloat)w, (CGFloat)h);

        __block CGImageRef captured = NULL;
        dispatch_semaphore_t sem2 = dispatch_semaphore_create(0);
        [SCScreenshotManager captureImageWithFilter:filter
                                      configuration:cfg
                                  completionHandler:^(CGImageRef img, NSError *err) {
            (void)err;
            if (img) captured = CGImageRetain(img);
            dispatch_semaphore_signal(sem2);
        }];
        dispatch_semaphore_wait(sem2, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2 * NSEC_PER_SEC)));
        return captured;
    }
    return NULL;
}

static int32_t capture_via_cli(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t *out_bgra, int32_t out_cap) {
    char tmp_path[256];
    snprintf(tmp_path, sizeof(tmp_path), "/tmp/biopsy-cap-%d-%ld.png", (int)getpid(), (long)clock());
    NSTask *task = [[NSTask alloc] init];
    task.executableURL = [NSURL fileURLWithPath:@"/usr/sbin/screencapture"];
    task.arguments = @[@"-x", @"-R", [NSString stringWithFormat:@"%d,%d,%d,%d", x, y, w, h], @"-t", @"png", [NSString stringWithUTF8String:tmp_path]];
    NSError *err = nil;
    if (![task launchAndReturnError:&err]) return 0;
    [task waitUntilExit];
    if (task.terminationStatus != 0) {
        unlink(tmp_path);
        return 0;
    }
    NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:tmp_path]];
    CGImageSourceRef src = CGImageSourceCreateWithURL((__bridge CFURLRef)url, NULL);
    int32_t ok = 0;
    if (src) {
        CGImageRef img = CGImageSourceCreateImageAtIndex(src, 0, NULL);
        if (img) {
            ok = blit_cgimage_to_bgra(img, w, h, out_bgra, out_cap);
            CGImageRelease(img);
        }
        CFRelease(src);
    }
    unlink(tmp_path);
    return ok;
}

int32_t biopsy_unix_capture_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t *out_bgra, int32_t out_cap) {
    @autoreleasepool {
        if (w <= 0 || h <= 0 || !out_bgra) return 0;
        CGImageRef img = capture_via_sck(x, y, w, h);
        if (img) {
            int32_t ok = blit_cgimage_to_bgra(img, w, h, out_bgra, out_cap);
            CGImageRelease(img);
            if (ok) return 1;
        }
        return capture_via_cli(x, y, w, h, out_bgra, out_cap);
    }
}

int32_t biopsy_unix_cursor_pos(int32_t *out_xy) {
    if (!out_xy) return 0;
    CGEventRef ev = CGEventCreate(NULL);
    if (!ev) return 0;
    CGPoint pt = CGEventGetLocation(ev);
    CFRelease(ev);
    out_xy[0] = (int32_t)llround(pt.x);
    out_xy[1] = (int32_t)llround(pt.y);
    return 1;
}

int32_t biopsy_unix_clipboard_set_png(const uint8_t *png_ptr, int32_t png_len) {
    @autoreleasepool {
        if (!png_ptr || png_len <= 0) return 0;
        NSData *png = [NSData dataWithBytes:png_ptr length:(NSUInteger)png_len];
        NSPasteboard *pb = [NSPasteboard generalPasteboard];
        [pb clearContents];
        BOOL ok = [pb setData:png forType:NSPasteboardTypePNG];
        NSImage *img = [[NSImage alloc] initWithData:png];
        if (img) {
            NSData *tiff = [img TIFFRepresentation];
            if (tiff) [pb setData:tiff forType:NSPasteboardTypeTIFF];
        }
        return ok ? 1 : 0;
    }
}

int32_t biopsy_unix_clipboard_set_text(const uint8_t *txt_ptr, int32_t txt_len) {
    @autoreleasepool {
        NSString *s = str_from_slice(txt_ptr, txt_len);
        NSPasteboard *pb = [NSPasteboard generalPasteboard];
        [pb clearContents];
        return [pb setString:s forType:NSPasteboardTypeString] ? 1 : 0;
    }
}

int32_t biopsy_unix_ocr(const uint8_t *img_path, int32_t path_len, uint8_t *out_buf, int32_t out_cap) {
    @autoreleasepool {
        NSString *p = str_from_slice(img_path, path_len);
        NSURL *url = [NSURL fileURLWithPath:p];
        CGImageSourceRef src = CGImageSourceCreateWithURL((__bridge CFURLRef)url, NULL);
        if (!src) return -1;
        CGImageRef img = CGImageSourceCreateImageAtIndex(src, 0, NULL);
        CFRelease(src);
        if (!img) return -1;

        NSMutableArray<NSString *> *lines = [NSMutableArray array];
        VNRecognizeTextRequest *req = [[VNRecognizeTextRequest alloc] initWithCompletionHandler:^(VNRequest *r, NSError *err) {
            if (err) return;
            for (VNRecognizedTextObservation *obs in r.results) {
                VNRecognizedText *top = [obs topCandidates:1].firstObject;
                if (top.string.length > 0) [lines addObject:top.string];
            }
        }];
        req.recognitionLevel = VNRequestTextRecognitionLevelAccurate;
        req.usesLanguageCorrection = YES;

        VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithCGImage:img options:@{}];
        NSError *err = nil;
        BOOL ok = [handler performRequests:@[req] error:&err];
        CGImageRelease(img);
        if (!ok || err) return -1;
        NSString *joined = [lines componentsJoinedByString:@"\n"];
        return copy_cstr(joined.UTF8String, out_buf, out_cap);
    }
}

int32_t biopsy_unix_ipc_listen(const uint8_t *sock_path, int32_t path_len) {
    char p[512];
    if (!sock_path || path_len <= 0 || path_len >= (int32_t)sizeof(p)) return -1;
    memcpy(p, sock_path, (size_t)path_len);
    p[path_len] = '\0';
    ensure_parent_dir(p);
    unlink(p);

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    if (strlen(p) >= sizeof(addr.sun_path)) { close(fd); return -1; }
    strncpy(addr.sun_path, p, sizeof(addr.sun_path) - 1);
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(fd, 8) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

int32_t biopsy_unix_ipc_poll(int32_t listen_fd, uint8_t *out_buf, int32_t out_cap, int32_t wait_ms) {
    if (listen_fd < 0 || !out_buf || out_cap <= 0) return 0;
    struct pollfd pfd;
    pfd.fd = listen_fd;
    pfd.events = POLLIN;
    pfd.revents = 0;
    int rc = poll(&pfd, 1, wait_ms);
    if (rc <= 0 || !(pfd.revents & POLLIN)) return 0;
    int cfd = accept(listen_fd, NULL, NULL);
    if (cfd < 0) return 0;
    ssize_t n = read(cfd, out_buf, (size_t)out_cap);
    close(cfd);
    return (n > 0) ? (int32_t)n : 0;
}

int32_t biopsy_unix_ipc_send(const uint8_t *sock_path, int32_t path_len, const uint8_t *msg, int32_t msg_len) {
    char p[512];
    if (!sock_path || path_len <= 0 || path_len >= (int32_t)sizeof(p)) return 0;
    memcpy(p, sock_path, (size_t)path_len);
    p[path_len] = '\0';
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return 0;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    if (strlen(p) >= sizeof(addr.sun_path)) { close(fd); return 0; }
    strncpy(addr.sun_path, p, sizeof(addr.sun_path) - 1);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        close(fd);
        return 0;
    }
    ssize_t n = (msg && msg_len > 0) ? write(fd, msg, (size_t)msg_len) : 0;
    close(fd);
    return (n == msg_len) ? 1 : 0;
}

void biopsy_unix_ipc_close(int32_t listen_fd, const uint8_t *sock_path, int32_t path_len) {
    if (listen_fd >= 0) close(listen_fd);
    if (sock_path && path_len > 0 && path_len < 512) {
        char p[512];
        memcpy(p, sock_path, (size_t)path_len);
        p[path_len] = '\0';
        unlink(p);
    }
}

int32_t biopsy_unix_install_autostart(const uint8_t *exe_path, int32_t exe_len, int32_t uninstall) {
    @autoreleasepool {
        const char *home = getenv("HOME");
        if (!home) return 0;
        NSString *dir = [NSString stringWithFormat:@"%s/Library/LaunchAgents", home];
        NSString *plist = [dir stringByAppendingPathComponent:@"com.anxuanng.biopsy.plist"];
        NSFileManager *fm = [NSFileManager defaultManager];
        if (uninstall) {
            [fm removeItemAtPath:plist error:nil];
            return 1;
        }
        [fm createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
        NSString *exe = str_from_slice(exe_path, exe_len);
        NSDictionary *dict = @{
            @"Label": @"com.anxuanng.biopsy",
            @"ProgramArguments": @[exe, @"daemon"],
            @"RunAtLoad": @YES,
            @"KeepAlive": @NO,
        };
        return [dict writeToFile:plist atomically:YES] ? 1 : 0;
    }
}
