/* platform/sdl.c - SDL2 backend (desktop; also usable on the device under KMSDRM). */
#include "platform.h"
#include <SDL.h>
#include <stdio.h>
static SDL_Window *win; static SDL_Renderer *ren; static SDL_Texture *tex;
static uint32_t *pix;
int plat_init(int w, int h, int scale) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return -1; }
    win = SDL_CreateWindow("crawler", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w * scale, h * scale, 0);
    if (!win) { fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError()); return -1; }
    ren = SDL_CreateRenderer(win, -1, 0);
    if (!ren) { fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError()); return -1; }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_RenderSetLogicalSize(ren, w, h);
    SDL_RenderSetIntegerScale(ren, SDL_TRUE);
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    pix = SDL_malloc((size_t)w * h * 4);
    SDL_StartTextInput();
    return (tex && pix) ? 0 : -1;
}
void plat_present(const uint8_t *fb, const uint32_t *pal, int w, int h) {
    for (int i = 0; i < w * h; i++) pix[i] = 0xff000000u | pal[fb[i]];
    SDL_UpdateTexture(tex, NULL, pix, w * 4);
    SDL_RenderClear(ren); SDL_RenderCopy(ren, tex, NULL, NULL); SDL_RenderPresent(ren);
}
int plat_getkey(void) {
    SDL_Event e;
    while (SDL_WaitEvent(&e)) {
        if (e.type == SDL_QUIT) return KEY_QUIT;
        if (e.type == SDL_TEXTINPUT && e.text.text[0] && !(e.text.text[0] & 0x80)) return e.text.text[0];
        if (e.type == SDL_KEYDOWN) {
            switch (e.key.keysym.sym) {
            case SDLK_UP: return KEY_UP;     case SDLK_DOWN: return KEY_DOWN;
            case SDLK_LEFT: return (e.key.keysym.mod & KMOD_SHIFT) ? KEY_S_LEFT : KEY_LEFT;
            case SDLK_RIGHT: return (e.key.keysym.mod & KMOD_SHIFT) ? KEY_S_RIGHT : KEY_RIGHT;
            case SDLK_INSERT: case SDLK_HOME: return KEY_S_LEFT;     /* as on the device's Fn layer */
            case SDLK_END: case SDLK_PAGEUP: return KEY_S_RIGHT;
            case SDLK_TAB: return KEY_TAB;   case SDLK_ESCAPE: return KEY_ESC;
            case SDLK_RETURN: return KEY_ENTER;  case SDLK_BACKSPACE: return 8;
            default: break;
            }
        }
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_EXPOSED) SDL_RenderPresent(ren);
    }
    return KEY_QUIT;
}
void plat_quit(void) { SDL_free(pix); SDL_Quit(); }
