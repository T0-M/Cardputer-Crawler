/* platform/fbdev.c - Linux framebuffer backend for the device (no SDL needed).

   Screen: the CardputerZero's LCD is an ST7789V framebuffer that is not always /dev/fb0
   (fb0 can be HDMI). We pick it the way the launcher does:
     $CRAWLER_FB, $LV_LINUX_FBDEV_DEVICE / $APPLAUNCH_LINUX_FBDEV_DEVICE (set by the launcher),
     /dev/fb_lcd, the /proc/fb entry named st7789, then /dev/fb0.

   Keys: the built-in keyboard is a TCA8418 matrix read through evdev, not a terminal.
   We read every evdev keyboard (shared, no grab, as the launcher expects), and also the
   terminal when stdin is one (for example over SSH). The TCA8418 sends some symbols with
   non-standard key codes; those come from the launcher's keymap file when it exists, or
   from a built-in copy of its default table.

   Set CRAWLER_DEBUG=1 to log the devices found and every key code to stderr. */
#define _DEFAULT_SOURCE
#include <linux/input.h>
/* linux/input.h and platform.h both name keys KEY_UP etc.: keep the evdev codes as EVK_* */
enum { EVK_UP = KEY_UP, EVK_DOWN = KEY_DOWN, EVK_LEFT = KEY_LEFT, EVK_RIGHT = KEY_RIGHT,
       EVK_ESC = KEY_ESC, EVK_ENTER = KEY_ENTER, EVK_KPENTER = KEY_KPENTER, EVK_TAB = KEY_TAB,
       EVK_LSHIFT = KEY_LEFTSHIFT, EVK_RSHIFT = KEY_RIGHTSHIFT, EVK_FN = KEY_FN, EVK_A = KEY_A,
       EVK_F = KEY_F, EVK_X = KEY_X, EVK_Z = KEY_Z, EVK_C = KEY_C, EVK_B = KEY_B, EVK_N = KEY_N,
       EVK_K = KEY_K, EVK_M = KEY_M, EVK_L = KEY_L,
       EVK_INSERT = KEY_INSERT, EVK_END = KEY_END, EVK_HOME = KEY_HOME, EVK_PGUP = KEY_PAGEUP, EVK_PGDN = KEY_PAGEDOWN };
#undef KEY_UP
#undef KEY_DOWN
#undef KEY_LEFT
#undef KEY_RIGHT
#undef KEY_ESC
#undef KEY_ENTER
#undef KEY_TAB
#include "platform.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <termios.h>
#include <unistd.h>

#define MAX_KBD 8
#define TCA_DEFAULT_PATH "/dev/input/by-path/platform-3f804000.i2c-event"
#define TCA_KEYMAP_PATH  "/usr/share/keymaps/tca8418_keypad_m5stack_keymap.map"

static int fbfd = -1, ttyfd = -1, kd_set = 0, debug = 0;
static uint8_t *fbmem; static size_t fblen;
static struct fb_var_screeninfo vi; static struct fb_fix_screeninfo fi;
static struct termios old_tio; static int tio_saved = 0, stdin_ok = 0;
static int scale = 1, offx = 0, offy = 0;
static int kfd[MAX_KBD], kfd_tca[MAX_KBD], nkbd = 0;
static int shift_down = 0, fn_down = 0;
static volatile sig_atomic_t got_signal = 0;

/* ---- framebuffer choice ---- */

static const char *pick_fb(char *buf, size_t n) {
    const char *e;
    if ((e = getenv("CRAWLER_FB")) && *e) return e;
    if ((e = getenv("LV_LINUX_FBDEV_DEVICE")) && *e) return e;
    if ((e = getenv("APPLAUNCH_LINUX_FBDEV_DEVICE")) && *e) return e;
    if (access("/dev/fb_lcd", F_OK) == 0) return "/dev/fb_lcd";
    FILE *f = fopen("/proc/fb", "r");
    if (f) {
        char line[128]; int num = -1;
        while (fgets(line, sizeof line, f))
            if (strstr(line, "st7789") && sscanf(line, "%d", &num) == 1) break;
        fclose(f);
        if (num >= 0) { snprintf(buf, n, "/dev/fb%d", num); return buf; }
    }
    return "/dev/fb0";
}

/* ---- key tables ---- */

/* standard US layout for evdev codes 2..57 (unshifted, shifted) */
static const char us_lo[] = "\0\0" "1234567890-=" "\b\t" "qwertyuiop[]" "\r\0" "asdfghjkl;'`" "\0\\" "zxcvbnm,./" "\0*\0 ";
static const char us_hi[] = "\0\0" "!@#$%^&*()_+" "\b\t" "QWERTYUIOP{}" "\r\0" "ASDFGHJKL:\"~" "\0|" "ZXCVBNM<>?" "\0*\0 ";

/* TCA8418 symbol codes: keycode -> character (the launcher's default table) */
static struct { unsigned code; char ch; } tca[64] = {
    {26,'!'},{27,'@'},{39,'#'},{40,'$'},{41,'%'},{43,'^'},{51,'&'},{52,'*'},{53,'('},{94,')'},
    {55,'~'},{69,'`'},{70,'_'},{71,'-'},{72,'+'},{73,'='},{74,'['},{75,']'},{76,'{'},{77,'}'},
    {79,';'},{80,':'},{81,'\''},{82,'"'},{83,'<'},{85,'>'},{86,'\\'},{89,'|'},{90,','},{91,'.'},
    {92,'/'},{93,'?'},
};
static int ntca = 32;

static int keysym_char(const char *name) {
    static const struct { const char *n; char c; } t[] = {
        {"exclam",'!'},{"at",'@'},{"numbersign",'#'},{"dollar",'$'},{"percent",'%'},{"asciicircum",'^'},
        {"ampersand",'&'},{"asterisk",'*'},{"parenleft",'('},{"parenright",')'},{"asciitilde",'~'},
        {"grave",'`'},{"underscore",'_'},{"minus",'-'},{"plus",'+'},{"equal",'='},{"bracketleft",'['},
        {"bracketright",']'},{"braceleft",'{'},{"braceright",'}'},{"semicolon",';'},{"colon",':'},
        {"apostrophe",'\''},{"quotedbl",'"'},{"less",'<'},{"greater",'>'},{"backslash",'\\'},{"bar",'|'},
        {"comma",','},{"period",'.'},{"slash",'/'},{"question",'?'},{"space",' '},
    };
    if (name[0] && !name[1]) return (unsigned char)name[0];
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) if (!strcmp(name, t[i].n)) return t[i].c;
    return 0;
}

static void load_tca_keymap(void) {
    FILE *f = fopen(TCA_KEYMAP_PATH, "r");
    if (!f) return;
    char line[256]; int n = 0;
    while (n < 64 && fgets(line, sizeof line, f)) {
        char *h = strchr(line, '#'); if (h) *h = 0;
        unsigned code; char name[64];
        if (sscanf(line, " keycode %u = %63s", &code, name) != 2) continue;
        int c = keysym_char(name);
        if (c) { tca[n].code = code; tca[n].ch = (char)c; n++; }
    }
    fclose(f);
    if (n > 0) ntca = n;   /* the file replaces the built-in table, as in the launcher */
    if (debug) fprintf(stderr, "crawler: %d keymap entries from %s\n", n, TCA_KEYMAP_PATH);
}

/* Shift on the CardputerZero is sticky: a tap applies to the next key only, so the
   release can arrive before that key. A Shift tapped on its own counts for the next key. */
static int shift_once = 0, shift_used = 0;

/* evdev code -> platform key, or KEY_NONE */
static int translate(unsigned code, int is_tca) {
    int shifted = shift_down || shift_once;
    /* the CardputerZero's Fn layer (printed in orange): F X Z C arrows, B Insert, K Home,
       N End, L PgUp, M PgDn. The keyboard may send these codes itself (Fn held or locked)
       or send Fn and the letter: take both. */
    if (fn_down) switch (code) {
    case EVK_F: code = EVK_UP; break;
    case EVK_X: code = EVK_DOWN; break;
    case EVK_Z: code = EVK_LEFT; break;
    case EVK_C: code = EVK_RIGHT; break;
    case EVK_B: code = EVK_INSERT; break;
    case EVK_N: code = EVK_END; break;
    case EVK_K: code = EVK_HOME; break;
    case EVK_L: code = EVK_PGUP; break;
    case EVK_M: code = EVK_PGDN; break;
    }
    switch (code) {
    case EVK_UP: return KEY_UP;
    case EVK_DOWN: return KEY_DOWN;
    case EVK_LEFT: return shifted ? KEY_S_LEFT : KEY_LEFT;
    case EVK_RIGHT: return shifted ? KEY_S_RIGHT : KEY_RIGHT;
    /* strafe without Shift, so it works with Fn locked on: Fn+B (Ins) left, Fn+N (End) right;
       Home and PgUp (Fn+K, Fn+L) do the same for the other hand */
    case EVK_INSERT: case EVK_HOME: return KEY_S_LEFT;
    case EVK_END: case EVK_PGUP: return KEY_S_RIGHT;
    case EVK_PGDN: return KEY_NONE;
    case EVK_ESC: return KEY_ESC;
    case EVK_ENTER: case EVK_KPENTER: return KEY_ENTER;
    case EVK_TAB: return KEY_TAB;
    }
    if (is_tca)
        for (int i = 0; i < ntca; i++) if (tca[i].code == code) return (unsigned char)tca[i].ch;
    if (code < sizeof us_lo - 1) return (unsigned char)(shifted ? us_hi : us_lo)[code];
    return KEY_NONE;
}

/* ---- keyboards ---- */

static int test_bit(const unsigned long *bits, int b) {
    return (int)(bits[b / (8 * sizeof(long))] >> (b % (8 * sizeof(long))) & 1);
}

static void add_kbd(const char *path, int is_tca) {
    if (nkbd >= MAX_KBD) return;
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) { if (debug) fprintf(stderr, "crawler: %s: %s\n", path, strerror(errno)); return; }
    unsigned long keys[(KEY_MAX + 8 * sizeof(long)) / (8 * sizeof(long))];
    memset(keys, 0, sizeof keys);
    char name[128] = "";
    ioctl(fd, EVIOCGNAME(sizeof name), name);
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys) < 0 || !test_bit(keys, EVK_A)) { close(fd); return; }
    /* the by-path link and its eventN are the same device: keep one */
    for (int i = 0; i < nkbd; i++) {
        char other[128] = ""; ioctl(kfd[i], EVIOCGNAME(sizeof other), other);
        if (!strcmp(other, name) && (kfd_tca[i] || is_tca)) { kfd_tca[i] |= is_tca; close(fd); return; }
    }
    for (char *p = name; *p; p++) *p = (char)tolower((unsigned char)*p);
    if (strstr(name, "tca8418")) is_tca = 1;
    kfd[nkbd] = fd; kfd_tca[nkbd] = is_tca; nkbd++;
    if (debug) fprintf(stderr, "crawler: keyboard %s \"%s\"%s\n", path, name, is_tca ? " (TCA8418 keymap)" : "");
}

static void open_keyboards(void) {
    const char *e = getenv("CRAWLER_KBD");                 /* any keyboard you name */
    if (e && *e) add_kbd(e, 0);
    e = getenv("APPLAUNCH_LINUX_KEYBOARD_DEVICE");         /* the built-in one, as the launcher names it */
    if (e && *e) add_kbd(e, 1);
    else if (access(TCA_DEFAULT_PATH, F_OK) == 0) add_kbd(TCA_DEFAULT_PATH, 1);
    DIR *d = opendir("/dev/input");
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d))) {
        if (strncmp(de->d_name, "event", 5)) continue;
        char path[300]; snprintf(path, sizeof path, "/dev/input/%s", de->d_name);
        add_kbd(path, 0);
    }
    closedir(d);
}

static void on_signal(int sig) { (void)sig; got_signal = 1; }

int plat_init(int w, int h, int want_scale) {
    debug = getenv("CRAWLER_DEBUG") != NULL;
    char fbbuf[32];
    const char *dev = pick_fb(fbbuf, sizeof fbbuf);
    fbfd = open(dev, O_RDWR | O_CLOEXEC);
    if (fbfd < 0) { perror(dev); return -1; }
    if (ioctl(fbfd, FBIOGET_VSCREENINFO, &vi) || ioctl(fbfd, FBIOGET_FSCREENINFO, &fi)) { perror("fb ioctl"); return -1; }
    if (vi.bits_per_pixel != 16 && vi.bits_per_pixel != 32) {
        fprintf(stderr, "unsupported framebuffer depth %u\n", vi.bits_per_pixel); return -1;
    }
    if (debug) fprintf(stderr, "crawler: framebuffer %s %ux%u %ubpp\n", dev, vi.xres, vi.yres, vi.bits_per_pixel);
    fblen = (size_t)fi.line_length * vi.yres_virtual;
    fbmem = mmap(NULL, fblen, PROT_READ | PROT_WRITE, MAP_SHARED, fbfd, 0);
    if (fbmem == MAP_FAILED) { perror("mmap"); return -1; }
    int sx = (int)vi.xres / w, sy = (int)vi.yres / h;
    scale = sx < sy ? sx : sy; if (scale < 1) scale = 1;
    if (want_scale > 0 && want_scale < scale) scale = want_scale;
    offx = ((int)vi.xres - w * scale) / 2; if (offx < 0) offx = 0;
    offy = ((int)vi.yres - h * scale) / 2; if (offy < 0) offy = 0;
    memset(fbmem, 0, fblen);

    load_tca_keymap();
    open_keyboards();
    /* the terminal too, when there is one (SSH or the text console) */
    if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &old_tio) == 0) {
        struct termios t = old_tio; tio_saved = 1; stdin_ok = 1;
        t.c_lflag &= ~(unsigned)(ICANON | ECHO); t.c_cc[VMIN] = 1; t.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &t);
        /* stop the text console drawing over us (only works on a VT) */
        ttyfd = open("/dev/tty", O_RDWR | O_CLOEXEC);
        if (ttyfd >= 0 && ioctl(ttyfd, KDSETMODE, KD_GRAPHICS) == 0) kd_set = 1;
    }
    if (nkbd == 0 && !stdin_ok) { fprintf(stderr, "crawler: no keyboard found (try CRAWLER_KBD=/dev/input/eventN)\n"); return -1; }
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_signal;
    sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL); sigaction(SIGHUP, &sa, NULL);
    return 0;
}

static inline uint32_t conv(uint32_t rgb) {
    uint32_t r = rgb >> 16 & 255, g = rgb >> 8 & 255, b = rgb & 255;
    if (vi.bits_per_pixel == 16)
        return (r >> (8 - vi.red.length)) << vi.red.offset | (g >> (8 - vi.green.length)) << vi.green.offset |
               (b >> (8 - vi.blue.length)) << vi.blue.offset;
    return r << vi.red.offset | g << vi.green.offset | b << vi.blue.offset;
}

void plat_present(const uint8_t *fb, const uint32_t *pal, int w, int h) {
    uint32_t lut[256];
    for (int i = 0; i < 256; i++) lut[i] = conv(pal[i]);
    int bpp = (int)vi.bits_per_pixel / 8;
    for (int y = 0; y < h; y++)
        for (int s = 0; s < scale; s++) {
            int oy = offy + y * scale + s;
            if (oy >= (int)vi.yres) break;
            uint8_t *row = fbmem + (size_t)(oy + (int)vi.yoffset) * fi.line_length + (size_t)(offx + (int)vi.xoffset) * bpp;
            for (int x = 0; x < w; x++) {
                uint32_t c = lut[fb[y * w + x]];
                for (int k = 0; k < scale; k++) {
                    int ox = x * scale + k;
                    if (offx + ox >= (int)vi.xres) break;
                    if (bpp == 2) ((uint16_t *)row)[ox] = (uint16_t)c; else ((uint32_t *)row)[ox] = c;
                }
            }
        }
    /* drivers with deferred I/O pick the change up from the mapping; panning nudges the rest */
    ioctl(fbfd, FBIOPAN_DISPLAY, &vi);
}

static int read_tty_key(void) {
    unsigned char c;
    ssize_t n = read(STDIN_FILENO, &c, 1);
    if (n == 0) { stdin_ok = 0; return KEY_NONE; }   /* terminal went away: keep the evdev keys */
    if (n != 1) return KEY_NONE;
    if (c == 27) {
        /* arrow keys arrive as ESC [ A..D; a lone ESC times out */
        struct pollfd p = { STDIN_FILENO, POLLIN, 0 };
        unsigned char a = 0, b = 0;
        if (poll(&p, 1, 100) == 1 && read(STDIN_FILENO, &a, 1) == 1 && a == '[' &&
            poll(&p, 1, 100) == 1 && read(STDIN_FILENO, &b, 1) == 1) {
            switch (b) { case 'A': return KEY_UP; case 'B': return KEY_DOWN; case 'C': return KEY_RIGHT; case 'D': return KEY_LEFT; }
            if (b == '1') {   /* ESC [ 1 ; 2 C/D = Shift+arrow */
                unsigned char r[3];
                if (poll(&p, 1, 100) == 1 && read(STDIN_FILENO, r, 3) == 3 && r[1] == '2')
                    return r[2] == 'C' ? KEY_S_RIGHT : r[2] == 'D' ? KEY_S_LEFT : KEY_NONE;
            }
            return KEY_NONE;
        }
        return KEY_ESC;
    }
    if (c == '\n' || c == '\r') return KEY_ENTER;
    return c;
}

static int read_evdev_key(int i) {
    struct input_event ev;
    int key = KEY_NONE;
    ssize_t n;
    while (key == KEY_NONE && (n = read(kfd[i], &ev, sizeof ev)) == (ssize_t)sizeof ev) {
        if (ev.type != EV_KEY) continue;
        if (ev.code == EVK_LSHIFT || ev.code == EVK_RSHIFT) {
            if (ev.value == 1) { shift_down = 1; shift_used = 0; }
            else if (ev.value == 0) { shift_down = 0; if (!shift_used) shift_once = 1; }   /* a tap: the next key */
            continue;
        }
        if (ev.code == EVK_FN) { fn_down = ev.value != 0; continue; }
        if (ev.value != 1) continue;               /* presses only: no auto-repeat, no releases */
        key = translate(ev.code, kfd_tca[i]);
        shift_used = 1; shift_once = 0;
        if (debug) fprintf(stderr, "crawler: key code %u shift %d fn %d -> %d '%c'\n", ev.code, shift_down, fn_down,
                           key, key > 32 && key < 127 ? key : ' ');
    }
    return key;
}

int plat_getkey(void) {
    for (;;) {
        if (got_signal) return KEY_QUIT;
        struct pollfd p[MAX_KBD + 1]; int n = 0;
        for (int i = 0; i < nkbd; i++) p[n++] = (struct pollfd){ kfd[i], POLLIN, 0 };
        if (stdin_ok) p[n++] = (struct pollfd){ STDIN_FILENO, POLLIN, 0 };
        if (n == 0) return KEY_QUIT;
        if (poll(p, (nfds_t)n, -1) < 0) { if (errno == EINTR) continue; return KEY_QUIT; }
        for (int i = 0; i < n; i++) {
            if (!p[i].revents) continue;
            int k = KEY_NONE;
            if (i < nkbd) {
                if (p[i].revents & (POLLERR | POLLHUP | POLLNVAL)) { /* unplugged */
                    close(kfd[i]); kfd[i] = kfd[--nkbd]; kfd_tca[i] = kfd_tca[nkbd]; break;
                }
                k = read_evdev_key(i);
            } else k = read_tty_key();
            if (k != KEY_NONE) return k;
        }
    }
}

void plat_quit(void) {
    if (fbmem && fbmem != MAP_FAILED) { memset(fbmem, 0, fblen); munmap(fbmem, fblen); }
    if (kd_set) ioctl(ttyfd, KDSETMODE, KD_TEXT);
    if (ttyfd >= 0) close(ttyfd);
    if (fbfd >= 0) close(fbfd);
    for (int i = 0; i < nkbd; i++) close(kfd[i]);
    if (tio_saved) tcsetattr(STDIN_FILENO, TCSANOW, &old_tio);
}
