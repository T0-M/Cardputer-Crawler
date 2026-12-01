/* platform/platform.h - presents the framebuffer and reads keys. One backend is linked in. */
#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdint.h>
enum { KEY_NONE = 0, KEY_TAB = 9, KEY_ENTER = 13, KEY_ESC = 27,
       KEY_UP = 0x101, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_S_LEFT, KEY_S_RIGHT, KEY_QUIT = 0x1ff };
/* KEY_S_LEFT/RIGHT: Shift + left/right arrow (strafe) */
int  plat_init(int w, int h, int scale);       /* returns 0 on success */
void plat_present(const uint8_t *fb, const uint32_t *pal, int w, int h);
int  plat_getkey(void);                         /* blocks until a key */
void plat_quit(void);
#endif
