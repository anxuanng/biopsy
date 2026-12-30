/* Native Linux system backend: X11/Wayland detection, monitors, capture (X11 + grim),
 * clipboard (wl-copy / xclip / xsel), tesseract OCR, WAV audio, Unix socket IPC, and XDG autostart. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "unix_abi.h"

/* Provided by linux_ui.c (dynamic X11 / XRandR loader). */
extern int32_t biopsy_linux_x11_has_display(void);
extern int32_t biopsy_linux_x11_list_monitors(int32_t *out_rects, int32_t max_count);
extern int32_t biopsy_linux_x11_list_windows(int32_t *out_rects, int32_t max_count);
extern int32_t biopsy_linux_x11_capture_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t *out_bgra, int32_t out_cap);
extern int32_t biopsy_linux_x11_cursor_pos(int32_t *out_xy);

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

static int run_pipe_stdin(char *const argv[], const uint8_t *data, int32_t len) {
    int pfd[2];
    if (pipe(pfd) != 0) return 0;
    pid_t pid = fork();
    if (pid < 0) { close(pfd[0]); close(pfd[1]); return 0; }
    if (pid == 0) {
        dup2(pfd[0], STDIN_FILENO);
        close(pfd[0]);
        close(pfd[1]);
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) {
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            close(devnull);
        }
        execvp(argv[0], argv);
        _exit(127);
    }
    close(pfd[0]);
    int32_t off = 0;
    while (off < len) {
        ssize_t w = write(pfd[1], data + off, (size_t)(len - off));
        if (w <= 0) break;
        off += (int32_t)w;
    }
    close(pfd[1]);
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) return 0;
    return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 1 : 0;
}

static int32_t run_capture_stdout(char *const argv[], uint8_t *out_buf, int32_t out_cap) {
    int pfd[2];
    if (pipe(pfd) != 0) return -1;
    pid_t pid = fork();
    if (pid < 0) { close(pfd[0]); close(pfd[1]); return -1; }
    if (pid == 0) {
        dup2(pfd[1], STDOUT_FILENO);
        close(pfd[0]);
        close(pfd[1]);
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) { dup2(devnull, STDERR_FILENO); close(devnull); }
        execvp(argv[0], argv);
        _exit(127);
    }
    close(pfd[1]);
    int32_t total = 0;
    while (total < out_cap) {
        ssize_t r = read(pfd[0], out_buf + total, (size_t)(out_cap - total));
        if (r <= 0) break;
        total += (int32_t)r;
    }
    close(pfd[0]);
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) return -1;
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) return -1;
    return total;
}

int32_t biopsy_unix_os_kind(void) {
    const char *wl = getenv("WAYLAND_DISPLAY");
    if (wl && wl[0] != '\0') return BIOPSY_OS_LINUX_WAYLAND;
    const char *dp = getenv("DISPLAY");
    if (dp && dp[0] != '\0') return BIOPSY_OS_LINUX_X11;
    return BIOPSY_OS_LINUX_HEADLESS;
}

int32_t biopsy_unix_is_dark_mode(void) {
    const char *theme = getenv("GTK_THEME");
    if (theme && (strstr(theme, "dark") || strstr(theme, "Dark"))) return 1;
    uint8_t buf[128];
    char *argv[] = {"gsettings", "get", "org.gnome.desktop.interface", "color-scheme", NULL};
    int32_t n = run_capture_stdout(argv, buf, (int32_t)sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        if (strstr((char *)buf, "prefer-dark")) return 1;
    }
    return 0;
}

int32_t biopsy_unix_home_dir(uint8_t *out_buf, int32_t out_cap) {
    const char *home = getenv("HOME");
    return copy_cstr(home ? home : "", out_buf, out_cap);
}

int32_t biopsy_unix_exe_path(uint8_t *out_buf, int32_t out_cap) {
    char buf[2048];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) return 0;
    buf[n] = '\0';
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
    char buf[1024];
    if (!path || path_len <= 0 || path_len >= (int32_t)sizeof(buf)) return 0;
    memcpy(buf, path, (size_t)path_len);
    buf[path_len] = '\0';
    if (reveal_in_dir) {
        char *slash = strrchr(buf, '/');
        if (slash && slash != buf) *slash = '\0';
    }
    pid_t pid = fork();
    if (pid == 0) {
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            close(devnull);
        }
        execlp("xdg-open", "xdg-open", buf, (char *)NULL);
        _exit(127);
    }
    return (pid > 0) ? 1 : 0;
}

int32_t biopsy_unix_play_wav(const uint8_t *wav_ptr, int32_t wav_len) {
    if (!wav_ptr || wav_len <= 44) return 0;
    char *paplay[] = {"paplay", "-", NULL};
    if (run_pipe_stdin(paplay, wav_ptr, wav_len)) return 1;
    char *aplay[] = {"aplay", "-q", "-", NULL};
    return run_pipe_stdin(aplay, wav_ptr, wav_len);
}

int32_t biopsy_unix_list_monitors(int32_t *out_rects, int32_t max_count) {
    if (!out_rects || max_count <= 0) return 0;
    if (biopsy_linux_x11_has_display()) {
        int32_t n = biopsy_linux_x11_list_monitors(out_rects, max_count);
        if (n > 0) return n;
    }
    /* Headless or pure Wayland fallback */
    out_rects[0] = 0; out_rects[1] = 0; out_rects[2] = 1920; out_rects[3] = 1080; out_rects[4] = 1;
    return 1;
}

int32_t biopsy_unix_list_windows(int32_t *out_rects, int32_t max_count) {
    if (!out_rects || max_count <= 0) return 0;
    if (biopsy_linux_x11_has_display()) {
        return biopsy_linux_x11_list_windows(out_rects, max_count);
    }
    return 0;
}

/* Parses binary P6 PPM (produced by `grim -t ppm -`) directly into BGRA. */
static int32_t capture_via_grim(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t *out_bgra, int32_t out_cap) {
    char geom[96];
    snprintf(geom, sizeof(geom), "%d,%d %dx%d", x, y, w, h);
    size_t rgb_need = (size_t)w * (size_t)h * 3u;
    size_t cap = rgb_need + 256u;
    uint8_t *ppm = (uint8_t *)malloc(cap);
    if (!ppm) return 0;
    char *argv[] = {"grim", "-g", geom, "-t", "ppm", "-", NULL};
    int32_t n = run_capture_stdout(argv, ppm, (int32_t)cap);
    if (n < 12 || ppm[0] != 'P' || ppm[1] != '6') {
        free(ppm);
        return 0;
    }
    /* Skip 3 header tokens (width, height, maxval) after "P6". */
    int32_t idx = 2;
    int tokens = 0;
    while (idx < n && tokens < 3) {
        while (idx < n && (ppm[idx] == ' ' || ppm[idx] == '\n' || ppm[idx] == '\r' || ppm[idx] == '\t')) idx++;
        if (idx < n && ppm[idx] == '#') {
            while (idx < n && ppm[idx] != '\n') idx++;
            continue;
        }
        while (idx < n && ppm[idx] > ' ') idx++;
        tokens++;
    }
    if (idx < n && (ppm[idx] == '\n' || ppm[idx] == ' ' || ppm[idx] == '\r')) idx++;
    size_t avail = (size_t)(n - idx);
    size_t need_bgra = (size_t)w * (size_t)h * 4u;
    if (avail < rgb_need || (size_t)out_cap < need_bgra) {
        free(ppm);
        return 0;
    }
    const uint8_t *src = ppm + idx;
    size_t pixels = (size_t)w * (size_t)h;
    for (size_t i = 0; i < pixels; ++i) {
        out_bgra[i * 4 + 0] = src[i * 3 + 2];
        out_bgra[i * 4 + 1] = src[i * 3 + 1];
        out_bgra[i * 4 + 2] = src[i * 3 + 0];
        out_bgra[i * 4 + 3] = 255;
    }
    free(ppm);
    return 1;
}

int32_t biopsy_unix_capture_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t *out_bgra, int32_t out_cap) {
    if (w <= 0 || h <= 0 || !out_bgra) return 0;
    if (biopsy_unix_os_kind() == BIOPSY_OS_LINUX_WAYLAND) {
        if (capture_via_grim(x, y, w, h, out_bgra, out_cap)) return 1;
    }
    if (biopsy_linux_x11_has_display()) {
        if (biopsy_linux_x11_capture_rect(x, y, w, h, out_bgra, out_cap)) return 1;
    }
    return capture_via_grim(x, y, w, h, out_bgra, out_cap);
}

int32_t biopsy_unix_cursor_pos(int32_t *out_xy) {
    if (!out_xy) return 0;
    if (biopsy_linux_x11_has_display() && biopsy_linux_x11_cursor_pos(out_xy)) return 1;
    out_xy[0] = 0;
    out_xy[1] = 0;
    return 0;
}

int32_t biopsy_unix_clipboard_set_png(const uint8_t *png_ptr, int32_t png_len) {
    if (!png_ptr || png_len <= 0) return 0;
    if (biopsy_unix_os_kind() == BIOPSY_OS_LINUX_WAYLAND) {
        char *wl[] = {"wl-copy", "--type", "image/png", NULL};
        if (run_pipe_stdin(wl, png_ptr, png_len)) return 1;
    }
    char *xc[] = {"xclip", "-selection", "clipboard", "-t", "image/png", "-i", NULL};
    return run_pipe_stdin(xc, png_ptr, png_len);
}

int32_t biopsy_unix_clipboard_set_text(const uint8_t *txt_ptr, int32_t txt_len) {
    if (!txt_ptr || txt_len < 0) return 0;
    if (biopsy_unix_os_kind() == BIOPSY_OS_LINUX_WAYLAND) {
        char *wl[] = {"wl-copy", NULL};
        if (run_pipe_stdin(wl, txt_ptr, txt_len)) return 1;
    }
    char *xc[] = {"xclip", "-selection", "clipboard", "-i", NULL};
    if (run_pipe_stdin(xc, txt_ptr, txt_len)) return 1;
    char *xs[] = {"xsel", "--clipboard", "--input", NULL};
    return run_pipe_stdin(xs, txt_ptr, txt_len);
}

int32_t biopsy_unix_ocr(const uint8_t *img_path, int32_t path_len, uint8_t *out_buf, int32_t out_cap) {
    char p[1024];
    if (!img_path || path_len <= 0 || path_len >= (int32_t)sizeof(p)) return -1;
    memcpy(p, img_path, (size_t)path_len);
    p[path_len] = '\0';
    char *argv[] = {"tesseract", p, "stdout", "--psm", "6", NULL};
    return run_capture_stdout(argv, out_buf, out_cap);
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
    const char *home = getenv("HOME");
    if (!home) return 0;
    char desktop[1024];
    snprintf(desktop, sizeof(desktop), "%s/.config/autostart/biopsy.desktop", home);
    if (uninstall) {
        unlink(desktop);
        return 1;
    }
    ensure_parent_dir(desktop);
    char exe[1024];
    if (!exe_path || exe_len <= 0 || exe_len >= (int32_t)sizeof(exe)) return 0;
    memcpy(exe, exe_path, (size_t)exe_len);
    exe[exe_len] = '\0';
    FILE *f = fopen(desktop, "wb");
    if (!f) return 0;
    fprintf(f,
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=biopsy\n"
        "Comment=Fast screen snipping tool written in Blood\n"
        "Exec=%s daemon\n"
        "X-GNOME-Autostart-enabled=true\n",
        exe);
    fclose(f);
    return 1;
}
