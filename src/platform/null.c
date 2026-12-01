/* platform/null.c - headless backend for tests and screenshots (--keys / --shot). */
#include "platform.h"
int plat_init(int w, int h, int scale) { (void)w; (void)h; (void)scale; return 0; }
void plat_present(const uint8_t *fb, const uint32_t *pal, int w, int h) { (void)fb; (void)pal; (void)w; (void)h; }
int plat_getkey(void) { return KEY_QUIT; }
void plat_quit(void) {}
