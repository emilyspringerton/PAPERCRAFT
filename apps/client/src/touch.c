/* touch.c -- see touch.h. */
#include "touch.h"
#include <math.h>
#include <string.h>
#include <GL/gl.h>
#include "../../../packages/common/hud_text.h"

/* PARENA: stdlib/papercraft/touch_mod.prn */
int pc_touch_move(void); int pc_touch_look(void); int pc_touch_fire(void); int pc_touch_jump(void);
int pc_touch_crouch(void); int pc_touch_use(void); int pc_touch_weapon(void);
int pc_touch_first_button(void); int pc_touch_last_button(void);
int pc_touch_button_right(int region); int pc_touch_button_bottom(int region); int pc_touch_button_radius(int region);
int pc_touch_region_at(int right_h, int bottom_h, int left_w);
int pc_touch_region_turns(int region);
int pc_touch_stick_radius_px(int short_edge_px);
int pc_touch_stick_axis_permille(int offset_px, int radius_px);
int pc_touch_look_permille(int screen_h_px);

#define FINGERS 10
typedef struct { int down, region; SDL_FingerID id; float x0, y0, x, y; } Finger;
static Finger g_f[FINGERS];
static int g_on, g_w = 1, g_h = 1;
static float g_look_dx, g_look_dy;
static int g_use, g_weapon, g_fire;

void pc_touch_enable(void) { g_on = 1; }
int pc_touch_enabled(void) { return g_on; }
void pc_touch_release_all(void) { memset(g_f, 0, sizeof g_f); g_look_dx = g_look_dy = 0; g_use = g_weapon = g_fire = 0; }

static Finger *finger(SDL_FingerID id) {
    for (int i = 0; i < FINGERS; i++) if (g_f[i].down && g_f[i].id == id) return &g_f[i];
    return NULL;
}
static int held(int region) {
    for (int i = 0; i < FINGERS; i++) if (g_f[i].down && g_f[i].region == region) return 1;
    return 0;
}

void pc_touch_event(const SDL_Event *e, int w, int h) {
    if (e->type != SDL_FINGERDOWN && e->type != SDL_FINGERUP && e->type != SDL_FINGERMOTION) return;
    if (w < 1 || h < 1) return;
    g_on = 1; g_w = w; g_h = h;
    const SDL_TouchFingerEvent *t = &e->tfinger;
    if (e->type == SDL_FINGERDOWN) {
        Finger *f = finger(t->fingerId);
        for (int i = 0; !f && i < FINGERS; i++) if (!g_f[i].down) f = &g_f[i];
        if (!f) return;
        float px = t->x * (float)w, py = t->y * (float)h;
        int r = pc_touch_region_at((int)(((float)w - px) * 1000.0f / (float)h), (int)(((float)h - py) * 1000.0f / (float)h), (int)(t->x * 1000.0f));
        if (r == pc_touch_move() && held(r)) r = pc_touch_look();   /* one stick */
        *f = (Finger){ 1, r, t->fingerId, px, py, px, py };
        if (r == pc_touch_use()) g_use = 1;
        else if (r == pc_touch_weapon()) g_weapon = 1;
        else if (r == pc_touch_fire()) g_fire = 1;
        return;
    }
    Finger *f = finger(t->fingerId);
    if (!f) return;
    float px = t->x * (float)w, py = t->y * (float)h;
    if (pc_touch_region_turns(f->region)) {
        float k = (float)pc_touch_look_permille(h) / 1000.0f;
        g_look_dx += (px - f->x) * k; g_look_dy += (py - f->y) * k;
    }
    f->x = px; f->y = py;
    if (e->type == SDL_FINGERUP) f->down = 0;
}

void pc_touch_take(PcTouch *out) {
    memset(out, 0, sizeof *out);
    int r = pc_touch_stick_radius_px(g_w < g_h ? g_w : g_h);
    for (int i = 0; i < FINGERS; i++) {
        if (!g_f[i].down || g_f[i].region != pc_touch_move()) continue;
        out->move_x = (float)pc_touch_stick_axis_permille((int)(g_f[i].x - g_f[i].x0), r) / 1000.0f;
        out->move_z = -(float)pc_touch_stick_axis_permille((int)(g_f[i].y - g_f[i].y0), r) / 1000.0f;
    }
    out->fire = held(pc_touch_fire()) || g_fire;     /* a tap that is already over still counts for one take */
    out->jump = held(pc_touch_jump()); out->crouch = held(pc_touch_crouch());
    out->use_pressed = g_use; out->weapon_pressed = g_weapon; out->fire_pressed = g_fire;
    out->look_dx = g_look_dx; out->look_dy = g_look_dy;
    g_look_dx = g_look_dy = 0; g_use = g_weapon = g_fire = 0;
}

static void ring(float cx, float cy, float r, int fill) {
    glBegin(fill ? GL_TRIANGLE_FAN : GL_LINE_LOOP);
    if (fill) glVertex2f(cx, cy);
    for (int i = 0; i <= 28; i++) { float a = 6.2831853f * (float)i / 28.0f; glVertex2f(cx + r * cosf(a), cy + r * sinf(a)); }
    glEnd();
}

/* in the HUD's own coordinates: (0,0) bottom left */
void pc_touch_draw(float vw, float vh) {
    if (!g_on) return;
    static const char *label[] = { "", "", "", "FIRE", "JUMP", "DUCK", "HIT", "GUN" };
    float k = vh / 1000.0f;
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (int b = pc_touch_first_button(); b <= pc_touch_last_button(); b++) {
        float cx = vw - (float)pc_touch_button_right(b) * k, cy = (float)pc_touch_button_bottom(b) * k, r = (float)pc_touch_button_radius(b) * k;
        glColor4f(1.0f, 1.0f, 1.0f, held(b) ? 0.38f : 0.13f); ring(cx, cy, r, 1);
        glColor4f(1.0f, 1.0f, 1.0f, 0.55f); ring(cx, cy, r, 0);
        float s = 11.0f; const char *t = b < 8 ? label[b] : "";
        pc_draw_string(t, cx - 0.6f * s * (float)strlen(t), cy - s / 2.0f, s);
    }
    for (int i = 0; i < FINGERS; i++) {
        if (!g_f[i].down || g_f[i].region != pc_touch_move()) continue;
        float s = vh / (float)g_h, r = (float)pc_touch_stick_radius_px(g_w < g_h ? g_w : g_h) * s;
        float x0 = g_f[i].x0 * s, y0 = vh - g_f[i].y0 * s, dx = g_f[i].x * s - x0, dy = vh - g_f[i].y * s - y0, d = sqrtf(dx * dx + dy * dy);
        if (d > r) { dx *= r / d; dy *= r / d; }
        glColor4f(1.0f, 1.0f, 1.0f, 0.45f); ring(x0, y0, r, 0);
        glColor4f(1.0f, 1.0f, 1.0f, 0.30f); ring(x0 + dx, y0 + dy, r * 0.42f, 1);
    }
    glDisable(GL_BLEND);
}
