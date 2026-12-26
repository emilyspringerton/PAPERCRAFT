/* platform.h -- what is different about the machine the client runs on. Desktop: nothing, or nearly. Android: platform_android.c. */
#ifndef PC_PLATFORM_H
#define PC_PLATFORM_H
#include <SDL2/SDL.h>

#ifdef __ANDROID__
void pc_platform_start(void);                        /* first thing in main: logs, a folder we may write in */
void pc_platform_before_window(void);                /* GL attributes and hints */
void pc_platform_after_context(SDL_Window *win);     /* gl4es, once the context is there */
#else
static inline void pc_platform_start(void) {}
static inline void pc_platform_before_window(void) {}
static inline void pc_platform_after_context(SDL_Window *win) { (void)win; }
#endif

/* The HUD and the menus are laid out on a page PC_VIEW_H high and as wide as the screen's shape makes it, so text is as big on a
 * phone as it is on a monitor. Pixels are only for glViewport, and for turning a click into a place on the page. */
#define PC_VIEW_H 720
static inline void pc_view_update(SDL_Window *win, int *view_w, int *view_h) {
    int dw = 0, dh = 0;
    SDL_GL_GetDrawableSize(win, &dw, &dh);
    if (dw < 1 || dh < 1) return;
    glViewport(0, 0, dw, dh);
    *view_h = PC_VIEW_H; *view_w = (int)((float)PC_VIEW_H * (float)dw / (float)dh + 0.5f);
}
static inline void pc_view_from_window(SDL_Window *win, int x, int y, float *vx, float *vy) {
    int w = 1, h = 1; SDL_GetWindowSize(win, &w, &h);
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    *vx = (float)x * (float)PC_VIEW_H / (float)h; *vy = (float)PC_VIEW_H - (float)y * (float)PC_VIEW_H / (float)h;
}
#endif
