/* touch.h -- fingers as a stick, a look and buttons. What a finger means is PARENA (stdlib/papercraft/touch_mod.prn); this is
 * plumbing. On from the start on Android, and on any desktop from the first finger that lands. */
#ifndef PC_TOUCH_H
#define PC_TOUCH_H
#include <SDL2/SDL.h>

typedef struct {
    float move_x, move_z;         /* -1..1, right and forward */
    float look_dx, look_dy;       /* mouse pixels since the last take */
    int fire, jump, crouch;       /* held */
    int use_pressed, weapon_pressed, fire_pressed; /* went down since the last take */
} PcTouch;

void pc_touch_enable(void);
int  pc_touch_enabled(void);
void pc_touch_event(const SDL_Event *e, int win_px_w, int win_px_h);
void pc_touch_take(PcTouch *out);            /* read it once a frame: the deltas and the presses start over */
void pc_touch_release_all(void);             /* a menu came up */
void pc_touch_draw(float view_w, float view_h);
#endif
