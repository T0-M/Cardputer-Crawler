/* platform/fbdev.c - Linux framebuffer backend for the device (no SDL needed).
   Draws to /dev/fb0 (override with $CRAWLER_FB), reads keys from the terminal in raw mode.
   Run it from the device's console. */
#define _DEFAULT_SOURCE
#include "platform.h"
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <termios.h>
#include <unistd.h>

static int fbfd = -1, ttyfd = -1, kd_set = 0;
static uint8_t *fbmem; static size_t fblen;
static struct fb_var_screeninfo vi; static struct fb_fix_screeninfo fi;
static struct termios old_tio; static int tio_saved = 0;
static int scale = 1, offx = 0, offy = 0;

int plat_init(int w, int h, int want_scale) {
    const char *dev = getenv("CRAWLER_FB"); if (!dev) dev = "/dev/fb0";
    fbfd = open(dev, O_RDWR);
    if (fbfd < 0) { perror(dev); return -1; }
    if (ioctl(fbfd, FBIOGET_VSCREENINFO, &vi) || ioctl(fbfd, FBIOGET_FSCREENINFO, &fi)) { perror("fb ioctl"); return -1; }
    if (vi.bits_per_pixel != 16 && vi.bits_per_pixel != 32) {
        fprintf(stderr, "unsupported framebuffer depth %u\n", vi.bits_per_pixel); return -1;
    }
    fblen = (size_t)fi.line_length * vi.yres_virtual;
    fbmem = mmap(NULL, fblen, PROT_READ | PROT_WRITE, MAP_SHARED, fbfd, 0);
    if (fbmem == MAP_FAILED) { perror("mmap"); return -1; }
    int sx = (int)vi.xres / w, sy = (int)vi.yres / h;
    scale = sx < sy ? sx : sy; if (scale < 1) scale = 1;
    if (want_scale > 0 && want_scale < scale) scale = want_scale;
    offx = ((int)vi.xres - w * scale) / 2; if (offx < 0) offx = 0;
    offy = ((int)vi.yres - h * scale) / 2; if (offy < 0) offy = 0;
    memset(fbmem, 0, fblen);
    /* stop the text console drawing over us */
    ttyfd = open("/dev/tty", O_RDWR);
    if (ttyfd >= 0 && ioctl(ttyfd, KDSETMODE, KD_GRAPHICS) == 0) kd_set = 1;
    if (tcgetattr(STDIN_FILENO, &old_tio) == 0) {
        struct termios t = old_tio; tio_saved = 1;
        t.c_lflag &= ~(unsigned)(ICANON | ECHO); t.c_cc[VMIN] = 1; t.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &t);
    }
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
}

int plat_getkey(void) {
    unsigned char c;
    if (read(STDIN_FILENO, &c, 1) != 1) return KEY_QUIT;
    if (c == 27) {
        /* arrow keys arrive as ESC [ A..D; a lone ESC times out */
        struct termios t; tcgetattr(STDIN_FILENO, &t);
        struct termios q = t; q.c_cc[VMIN] = 0; q.c_cc[VTIME] = 1; tcsetattr(STDIN_FILENO, TCSANOW, &q);
        unsigned char a = 0, b = 0;
        int n = (int)read(STDIN_FILENO, &a, 1);
        if (n == 1 && a == '[' && read(STDIN_FILENO, &b, 1) == 1) {
            tcsetattr(STDIN_FILENO, TCSANOW, &t);
            switch (b) { case 'A': return KEY_UP; case 'B': return KEY_DOWN; case 'C': return KEY_RIGHT; case 'D': return KEY_LEFT; }
            return KEY_NONE;
        }
        tcsetattr(STDIN_FILENO, TCSANOW, &t);
        return KEY_ESC;
    }
    if (c == '\n' || c == '\r') return KEY_ENTER;
    return c;
}

void plat_quit(void) {
    if (fbmem && fbmem != MAP_FAILED) { memset(fbmem, 0, fblen); munmap(fbmem, fblen); }
    if (kd_set) ioctl(ttyfd, KDSETMODE, KD_TEXT);
    if (ttyfd >= 0) close(ttyfd);
    if (fbfd >= 0) close(fbfd);
    if (tio_saved) tcsetattr(STDIN_FILENO, TCSANOW, &old_tio);
}
