/* tests/test_keys.c - the device keyboard translation (fbdev.c), fed fake evdev events through a pipe */
#include "../src/platform/fbdev.c"
#include <stdlib.h>
static int pf[2];
static void ev(int code, int val) { struct input_event e; memset(&e, 0, sizeof e); e.type = EV_KEY; e.code = code; e.value = val; if (write(pf[1], &e, sizeof e) != sizeof e) abort(); }
static int next(void) { return read_evdev_key(0); }
int main(void) {
    if (pipe(pf)) return 1;
    fcntl(pf[0], F_SETFL, O_NONBLOCK); kfd[0] = pf[0]; kfd_tca[0] = 1;
    /* driver sends the Fn layer codes itself (Fn locked) */
    ev(KEY_INSERT,1); ev(KEY_INSERT,0); int a = next();
    ev(KEY_END,1); int b = next();
    /* app-side Fn: Fn held + B / N */
    ev(KEY_FN,1); ev(KEY_B,1); int c = next(); ev(KEY_N,1); int d = next(); ev(KEY_F,1); int e2 = next(); ev(KEY_FN,0);
    /* sticky shift: tap, then left arrow */
    ev(KEY_LEFTSHIFT,1); ev(KEY_LEFTSHIFT,0); ev(105,1); int f = next(); ev(105,1); int g = next();
    /* held shift */
    ev(KEY_LEFTSHIFT,1); ev(106,1); int h = next(); ev(KEY_LEFTSHIFT,0); ev(KEY_A,1); int i = next();
    printf("%x %x %x %x %x %x %x %x %c\n", a, b, c, d, e2, f, g, h, i);
    int ok = a==KEY_S_LEFT && b==KEY_S_RIGHT && c==KEY_S_LEFT && d==KEY_S_RIGHT && e2==KEY_UP && f==KEY_S_LEFT && g==KEY_LEFT && h==KEY_S_RIGHT && i=='a';
    puts(ok ? "OK" : "FAIL"); return !ok;
}
