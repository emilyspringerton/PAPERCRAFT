/* arcade.c -- ARCADE on the screen: the world in paper, the hands, the HUD, and the keys. The game itself is packages/arcade
 * (arc_client.h predicts and remembers; the server decides; PARENA rules both). */
#ifdef _WIN32
#include <winsock2.h>
#else
#include <netdb.h>
#include <netinet/in.h>
#endif
#include <GL/gl.h>
#include <GL/glu.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "client.h"
#include "platform.h"
#include "touch.h"
#include "../../../packages/arcade/arc_client.h"
#include "../../../packages/arcade/arc_rules.h"
#include "../../../packages/common/hud_text.h"
#include "../../../packages/common/pc_net.h"

#define RAD (3.14159265f / 180.0f)
#define KILLS_SHOWN 5
static const float TEAM[2][3] = { { 0.84f, 0.27f, 0.20f }, { 0.20f, 0.45f, 0.80f } };
static const float TEAM_TEXT[2][3] = { { 1.0f, 0.55f, 0.46f }, { 0.52f, 0.76f, 1.0f } };
static const char *const TEAM_NAME[2] = { "RED", "BLUE" };
static const struct { float sky[3], floor[3], box[4][3]; } PAPER[3] = {
    { { 0.74f, 0.83f, 0.88f }, { 0.80f, 0.79f, 0.72f }, { { 0.93f, 0.89f, 0.78f }, { 0.84f, 0.80f, 0.70f }, { 0.90f, 0.78f, 0.62f }, { 0.78f, 0.83f, 0.78f } } },
    { { 0.90f, 0.78f, 0.64f }, { 0.76f, 0.63f, 0.48f }, { { 0.86f, 0.74f, 0.58f }, { 0.74f, 0.60f, 0.48f }, { 0.93f, 0.86f, 0.72f }, { 0.66f, 0.62f, 0.58f } } },
    { { 0.80f, 0.86f, 0.90f }, { 0.87f, 0.79f, 0.60f }, { { 0.93f, 0.85f, 0.65f }, { 0.85f, 0.75f, 0.55f }, { 0.96f, 0.91f, 0.78f }, { 0.78f, 0.69f, 0.55f } } } };

typedef struct { char text[64]; int team; unsigned until; } Line;
typedef struct { float a[3], b[3]; int team; unsigned until; } Tracer;
typedef struct {
    ArcClient c;
    GLuint list; int list_map;
    float yaw, pitch, fov, bob, recoil; int weapon, zoom_toggle;
    Line kill[KILLS_SHOWN], big; Tracer tr[24]; int tr_n;
    int shots[ARC_PLAYERS]; int have_shots; uint8_t hits, hurt; int have_hits; unsigned hit_until, hurt_until, dead_since[ARC_PLAYERS]; int was_alive[ARC_PLAYERS];
    double now_ticks;   /* the server's clock, smooth */
} Arcade;
static Arcade A;

/* ---- paper boxes ---------------------------------------------------------------------------------------------------------------- */
static void box(float x, float y, float z, float w, float h, float d, const float c[3], int lines) {
    const float X[2] = { x - w / 2, x + w / 2 }, Y[2] = { y - h / 2, y + h / 2 }, Z[2] = { z - d / 2, z + d / 2 };
    static const unsigned char F[6][4] = { { 2, 3, 7, 6 }, { 0, 4, 5, 1 }, { 1, 5, 7, 3 }, { 0, 2, 6, 4 }, { 4, 6, 7, 5 }, { 0, 1, 3, 2 } };   /* corner = x | y<<1 | z<<2 */
    static const float S[6] = { 1.0f, 0.55f, 0.86f, 0.78f, 0.92f, 0.70f };
    static const unsigned char E[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
    glBegin(GL_QUADS);
    for (int f = 0; f < 6; f++) { glColor3f(c[0] * S[f], c[1] * S[f], c[2] * S[f]); for (int k = 0; k < 4; k++) glVertex3f(X[F[f][k] & 1], Y[F[f][k] >> 1 & 1], Z[F[f][k] >> 2]); }
    glEnd();
    if (!lines) return;
    glColor3f(c[0] * 0.35f, c[1] * 0.33f, c[2] * 0.33f); glBegin(GL_LINES);
    for (int e = 0; e < 12; e++) for (int k = 0; k < 2; k++) glVertex3f(X[E[e][k] & 1], Y[E[e][k] >> 1 & 1], Z[E[e][k] >> 2]);
    glEnd();
}
static void build_map(void) {
    const ArcMap *m = &A.c.map; const int id = m->id;
    if (A.list_map == id) return;
    if (!A.list) A.list = glGenLists(1);
    glNewList(A.list, GL_COMPILE);
    const float *f = PAPER[id].floor;
    glBegin(GL_QUADS);
    for (float x = m->min_x; x < m->max_x; x += 50) for (float z = m->min_z; z < m->max_z; z += 50) {
        const int odd = ((int)floorf(x / 50) + (int)floorf(z / 50)) & 1; const float s = odd ? 0.965f : 1.0f; const float x1 = x + 50 < m->max_x ? x + 50 : m->max_x, z1 = z + 50 < m->max_z ? z + 50 : m->max_z;
        glColor3f(f[0] * s, f[1] * s, f[2] * s); glVertex3f(x, 0, z); glVertex3f(x, 0, z1); glVertex3f(x1, 0, z1); glVertex3f(x1, 0, z);
    }
    glEnd();
    for (int t = 0; t < 2; t++) {                             /* whose end this is: a coloured mat under the flag */
        const float x = pc_map_flag(id, t, 0), y = pc_map_flag(id, t, 1), z = pc_map_flag(id, t, 2);
        const float c[3] = { f[0] * 0.4f + TEAM[t][0] * 0.6f, f[1] * 0.4f + TEAM[t][1] * 0.6f, f[2] * 0.4f + TEAM[t][2] * 0.6f }; box(x, y + 0.04f, z, 14, 0.16f, 14, c, 1);
    }
    for (int i = 1; i < m->n; i++) {
        const ArcBox *b = &m->box[i]; const int wall = b->h > 100 || b->w > 300 || b->d > 300; float c[3];
        for (int k = 0; k < 3; k++) c[k] = wall ? PAPER[id].sky[k] * 0.72f + 0.05f : PAPER[id].box[i % 4][k];
        if (!wall) { float dr = 1e9f, db = 1e9f; dr = hypotf(b->x - pc_map_flag(id, 0, 0), b->z - pc_map_flag(id, 0, 2)); db = hypotf(b->x - pc_map_flag(id, 1, 0), b->z - pc_map_flag(id, 1, 2)); const int t = db < dr; if ((t ? db : dr) < 70) for (int k = 0; k < 3; k++) c[k] = c[k] * 0.72f + TEAM[t][k] * 0.28f; }
        box(b->x, b->y, b->z, b->w, b->h, b->d, c, 1);
    }
    glEndList();
    A.list_map = id;
}
static void cloth(int team, float t) {                         /* a flag on its pole, at the origin */
    static const float pole[3] = { 0.93f, 0.90f, 0.82f }; const float *c = TEAM[team];
    box(0, 5.5f, 0, 0.35f, 11.0f, 0.35f, pole, 1);
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= 8; i++) { const float x = 0.2f + (float)i * 0.75f, w = sinf(t * 5 - (float)i * 0.8f) * 0.09f * (float)i, s = 0.86f + 0.14f * cosf(t * 5 - (float)i * 0.8f); glColor3f(c[0] * s, c[1] * s, c[2] * s); glVertex3f(x, 11.0f, w); glVertex3f(x, 7.2f, w * 0.8f); }
    glEnd();
}
static void gun(int w, int team) {                             /* in a hand at the origin, pointing at -z */
    static const float dark[3] = { 0.30f, 0.31f, 0.34f }, wood[3] = { 0.62f, 0.45f, 0.30f }, steel[3] = { 0.82f, 0.84f, 0.86f };
    switch (w) {
        case 0: box(0, 0.05f, -0.7f, 0.08f, 0.26f, 1.3f, steel, 1); box(0, 0, 0.1f, 0.16f, 0.2f, 0.5f, wood, 1); break;
        case 1: box(0, 0.15f, -0.6f, 0.2f, 0.26f, 1.3f, dark, 1); box(0, -0.2f, 0, 0.18f, 0.55f, 0.3f, wood, 1); break;
        case 2: box(0, 0.12f, -0.9f, 0.24f, 0.32f, 2.2f, dark, 1); box(0, -0.3f, -0.8f, 0.16f, 0.6f, 0.3f, dark, 1); box(0, 0, 0.5f, 0.2f, 0.36f, 0.8f, wood, 1); break;
        case 3: box(0, 0.12f, -1.0f, 0.34f, 0.22f, 2.4f, dark, 1); box(0, -0.1f, -1.2f, 0.28f, 0.2f, 0.8f, wood, 1); box(0, -0.05f, 0.5f, 0.24f, 0.36f, 0.9f, wood, 1); break;
        case 4: box(0, 0.1f, -1.3f, 0.18f, 0.2f, 3.4f, dark, 1); box(0, 0.38f, -0.5f, 0.2f, 0.2f, 0.9f, steel, 1); box(0, -0.05f, 0.6f, 0.22f, 0.4f, 1.1f, wood, 1); break;
        default: glPushMatrix(); glRotatef(-20, 1, 0, 0); glScalef(0.45f, 0.45f, 0.45f); glTranslatef(0, -2, 0); cloth(!team, A.now_ticks > 0 ? (float)fmod(A.now_ticks * 0.016, 600) : 0); glPopMatrix(); break;
    }
}
static void doll(const ArcPose *p, int team, float t, float fall) {
    static const float paper[3] = { 0.96f, 0.93f, 0.86f }; const float *c = TEAM[team]; const float dark[3] = { c[0] * 0.6f, c[1] * 0.6f, c[2] * 0.6f };
    const float swing = p->ground && p->speed > 0.05f ? sinf(t * 11) * 34 * (p->speed > 0.8f ? 1 : p->speed) : p->ground ? 0 : 24;
    glPushMatrix();
    glTranslatef(p->x, p->y, p->z); glRotatef(p->yaw, 0, 1, 0);
    if (fall > 0) { glRotatef(fall * 88, 1, 0, 0); glScalef(1, 1, 1 - fall * 0.75f); }        /* it was only ever paper */
    if (p->crouch) glScalef(1, 0.55f, 1);
    for (int s = -1; s <= 1; s += 2) { glPushMatrix(); glTranslatef(0.42f * (float)s, 2.6f, 0); glRotatef(swing * (float)s, 1, 0, 0); box(0, -1.3f, 0, 0.62f, 2.6f, 0.7f, dark, 1); glPopMatrix(); }
    box(0, 3.75f, 0, 1.7f, 2.4f, 0.95f, c, 1); box(0, 4.1f, -0.49f, 0.9f, 0.7f, 0.06f, paper, 1);
    glPushMatrix(); glTranslatef(0, 5.0f, 0); glRotatef(p->pitch * 0.7f, 1, 0, 0); box(0, 0.72f, 0, 1.25f, 1.35f, 1.2f, paper, 1);
    { static const float ink[3] = { 0.12f, 0.12f, 0.14f }; box(-0.28f, 0.85f, -0.61f, 0.17f, 0.22f, 0.04f, ink, 0); box(0.28f, 0.85f, -0.61f, 0.17f, 0.22f, 0.04f, ink, 0); }
    glPopMatrix();
    glPushMatrix(); glTranslatef(1.05f, 4.5f, 0); glRotatef(p->pitch + (p->carrying ? 20 : 0), 1, 0, 0); box(0, -0.1f, -0.8f, 0.42f, 0.42f, 1.9f, c, 1); glTranslatef(0, 0.1f, -1.8f); glScalef(1.3f, 1.3f, 1.3f); if (!p->carrying) gun(p->weapon, team); glPopMatrix();
    glPushMatrix(); glTranslatef(-1.05f, 4.5f, 0); glRotatef(p->pitch - 10, 1, 0, 0); box(0, -0.1f, -0.7f, 0.42f, 0.42f, 1.7f, c, 1); glPopMatrix();
    if (p->carrying) { glPushMatrix(); glTranslatef(0, 2.6f, 0.75f); glRotatef(14, 1, 0, 0); cloth(!team, t); glPopMatrix(); }
    glPopMatrix();
    if (p->safe) { glPushMatrix(); glTranslatef(p->x, p->y, p->z); glColor3f(1, 1, 1); glBegin(GL_LINE_LOOP); for (int i = 0; i < 16; i++) glVertex3f(2 * cosf((float)i * 0.3927f), 0.3f + 2.5f * fabsf(sinf(t * 2)), 2 * sinf((float)i * 0.3927f)); glEnd(); glPopMatrix(); }
}

/* ---- words ---------------------------------------------------------------------------------------------------------------------- */
static float text_w(const char *s, float size) { return 1.2f * size * (float)strlen(s) - 0.2f * size; }
static void text(const char *s, float x, float y, float size, float r, float g, float b) { glColor4f(0, 0, 0, 0.55f); pc_draw_string(s, x + 1.5f, y - 1.5f, size); glColor3f(r, g, b); pc_draw_string(s, x, y, size); }
static void text_c(const char *s, float cx, float y, float size, float r, float g, float b) { text(s, cx - text_w(s, size) / 2, y, size, r, g, b); }
static void bar(float x, float y, float w, float h, float full, float r, float g, float b) { glColor4f(0.06f, 0.08f, 0.10f, 0.62f); glRectf(x - 2, y - 2, x + w + 2, y + h + 2); glColor3f(r, g, b); glRectf(x, y, x + w * (full < 0 ? 0 : full > 1 ? 1 : full), y + h); }
static const char *name_of(int seat) { return seat >= 0 && seat < ARC_PLAYERS && A.c.names.name[seat][0] ? A.c.names.name[seat] : "SOMEBODY"; }
static int team_of(const ArcSnapPacket *s, int seat) { return seat >= 0 && seat < ARC_PLAYERS ? !!(s->p[seat].flags & ARC_P_BLUE) : 0; }
static void say(const char *s, int team, unsigned ms) { snprintf(A.big.text, sizeof A.big.text, "%s", s); A.big.team = team; A.big.until = SDL_GetTicks() + ms; }

static void on_event(const ArcSnapPacket *s, const ArcEvent *e, int me) {
    const int mine = team_of(s, me); char t[96];
    switch (e->type) {
        case ARC_EV_KILL: {
            memmove(&A.kill[1], &A.kill[0], sizeof A.kill[0] * (KILLS_SHOWN - 1));
            if (e->a < 0) snprintf(t, sizeof t, "%s FELL", name_of(e->b)); else snprintf(t, sizeof t, "%s  %s%s  %s", name_of(e->a), arc_weapon_name(e->what & 127), e->what & 128 ? " HEAD" : "", name_of(e->b));
            snprintf(A.kill[0].text, sizeof A.kill[0].text, "%s", t); A.kill[0].team = e->a >= 0 ? team_of(s, e->a) : team_of(s, e->b); A.kill[0].until = SDL_GetTicks() + 6000;
            if (e->a == me && e->b != me) { snprintf(t, sizeof t, "YOU GOT %s", name_of(e->b)); say(t, mine, 1300); }
            break;
        }
        case ARC_EV_TAKE: if (e->a == me) say("YOU HAVE THE FLAG: BRING IT HOME", mine, 3000); else { snprintf(t, sizeof t, e->what == mine ? "%s TOOK YOUR FLAG" : "%s HAS THEIR FLAG", name_of(e->a)); say(t, !e->what, 2500); } break;
        case ARC_EV_DROP: say(e->what == mine ? "YOUR FLAG IS DOWN: TOUCH IT" : "THEIR FLAG IS DOWN", e->what, 2500); break;
        case ARC_EV_RETURN: say(e->what == mine ? "YOUR FLAG IS HOME" : "THEIR FLAG IS HOME", e->what, 2000); break;
        case ARC_EV_CAPTURE: snprintf(t, sizeof t, "%s SCORES: %s", TEAM_NAME[e->what & 1], name_of(e->a)); say(t, e->what & 1, 3500); break;
        case ARC_EV_MATCH: snprintf(t, sizeof t, "CAPTURE THE FLAG: %s", arc_map_name(e->what)); say(t, mine, 3500); break;
        case ARC_EV_JOIN: if (e->a != me) { snprintf(t, sizeof t, "%s JOINED %s", name_of(e->a), TEAM_NAME[e->what & 1]); say(t, e->what & 1, 2000); } break;
        case ARC_EV_LEAVE: break;
        default: break;
    }
}
/* a place in the world, on the page; 0 = behind us */
static int project(const float eye[3], float x, float y, float z, int vw, int vh, float *px, float *py) {
    float f[3]; arc_forward(A.yaw, A.pitch, &f[0], &f[1], &f[2]);
    const float r = -A.yaw * RAD, rx = cosf(r), rz = sinf(r); const float u[3] = { -rz * f[1], rz * f[0] - rx * f[2], rx * f[1] };
    const float dx = x - eye[0], dy = y - eye[1], dz = z - eye[2], fw = dx * f[0] + dy * f[1] + dz * f[2], k = (float)vh / 2 / tanf(A.fov * RAD / 2);
    if (fw < 0.5f) return 0;
    *px = (float)vw / 2 + (dx * rx + dz * rz) / fw * k; *py = (float)vh / 2 + (dx * u[0] + dy * u[1] + dz * u[2]) / fw * k;
    return 1;
}
static void hud(const ArcSnapPacket *s, const float eye[3], int vw, int vh, int board, int touch) {
    const float cx = (float)vw / 2, cy = (float)vh / 2; const unsigned now = SDL_GetTicks(); char t[96]; const int me = A.c.seat, mine = team_of(s, me), w = A.c.me.weapon;
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, vw, 0, vh, -1, 1); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    /* where the flags are, through every wall: the maps are big */
    for (int f = 0; f < 2 && s->phase == ARC_PLAY; f++) {
        float px, py, x = (float)s->flag[f].x / ARC_POS, y = (float)s->flag[f].y / ARC_POS, z = (float)s->flag[f].z / ARC_POS; ArcPose p;
        if (s->flag[f].state == ARC_FLAG_CARRIED) { if (s->flag[f].carrier == me) continue; if (arc_client_pose(&A.c, s->flag[f].carrier, A.now_ticks - ARC_BEHIND, &p)) { x = p.x; y = p.y; z = p.z; } }
        if (!project(eye, x, y + 13, z, vw, vh, &px, &py)) continue;
        px = px < 40 ? 40 : px > (float)vw - 40 ? (float)vw - 40 : px; py = py < 150 ? 150 : py > (float)vh - 110 ? (float)vh - 110 : py;
        const int home = s->flag[f].state == ARC_FLAG_HOME; const float a = home ? 0.75f : 0.6f + 0.4f * sinf((float)now * 0.012f);
        glColor4f(TEAM[f][0], TEAM[f][1], TEAM[f][2], a); glBegin(GL_TRIANGLE_FAN); glVertex2f(px, py + 11); glVertex2f(px - 9, py); glVertex2f(px, py - 11); glVertex2f(px + 9, py); glEnd();
        const float dist = sqrtf((x - eye[0]) * (x - eye[0]) + (z - eye[2]) * (z - eye[2]));
        snprintf(t, sizeof t, "%s%d", home ? "" : s->flag[f].state == ARC_FLAG_DROPPED ? "DOWN " : f == mine ? "STOP " : "HELP ", (int)(dist / 3.5f)); text_c(t, px, py - 27, 8, 1, 1, 1);
    }
    /* friends' names */
    for (int i = 0; i < ARC_PLAYERS; i++) {
        ArcPose p; float px, py;
        if (i == me || !arc_client_pose(&A.c, i, A.now_ticks - ARC_BEHIND, &p) || !p.alive || p.team != mine || !project(eye, p.x, p.y + 7.6f, p.z, vw, vh, &px, &py)) continue;
        text_c(name_of(i), px, py, 6.5f, TEAM_TEXT[mine][0], TEAM_TEXT[mine][1], TEAM_TEXT[mine][2]);
    }
    /* score and clock */
    const int left = (int)s->ticks_left * pc_arc_tick_ms() / 1000;
    for (int k = 0; k < 2; k++) {
        const float x = k ? cx + 58 : cx - 148; static const char *const ST[3] = { "HOME", "TAKEN", "DOWN" }; glColor4f(TEAM[k][0], TEAM[k][1], TEAM[k][2], 0.88f); glRectf(x, (float)vh - 58, x + 90, (float)vh - 12);
        snprintf(t, sizeof t, "%d", s->score[k]); text_c(t, x + 45, (float)vh - 45, 24, 1, 1, 1);
        if (k == mine) text_c("YOU", x + 45, (float)vh - 88, 7, 1, 1, 1);
        snprintf(t, sizeof t, "FLAG %s", ST[s->flag[k].state % 3]); const int out = s->flag[k].state != ARC_FLAG_HOME; text_c(t, x + 45, (float)vh - 74, 7, 1, out ? 0.85f : 1, out ? 0.35f : 1);
    }
    glColor4f(0.06f, 0.08f, 0.10f, 0.62f); glRectf(cx - 54, (float)vh - 58, cx + 54, (float)vh - 12);
    snprintf(t, sizeof t, "%d:%02d", left / 60, left % 60); text_c(t, cx, (float)vh - 40, 16, 1, 1, left < 30 && s->phase == ARC_PLAY ? 0.4f : 1); text_c(arc_map_name(s->map), cx, (float)vh - 55, 6.5f, 0.8f, 0.85f, 0.88f);
    snprintf(t, sizeof t, "%u MS", A.c.ping_ms); text(t, 14, (float)vh - 26, 7, 0.9f, 0.9f, 0.9f);
    for (int i = 0; i < KILLS_SHOWN; i++) if (A.kill[i].until > now) { const float *c = TEAM_TEXT[A.kill[i].team]; text(A.kill[i].text, (float)vw - 14 - text_w(A.kill[i].text, 7.5f), (float)vh - 28 - 18 * (float)i, 7.5f, c[0], c[1], c[2]); }
    if (A.big.until > now && s->phase == ARC_PLAY) { const float *c = TEAM_TEXT[A.big.team & 1]; text_c(A.big.text, cx, cy + 150, 14, c[0], c[1], c[2]); }
    if (s->health > 0 && s->phase == ARC_PLAY) {
        /* the middle */
        const float g = 5 + A.recoil * 9 + (w == 3 ? 7 : 0); glLineWidth(2); glColor4f(1, 1, 1, 0.92f); glBegin(GL_LINES);
        for (int k = 0; k < 4; k++) { const float dx = k == 0 ? 1 : k == 1 ? -1 : 0, dy = k == 2 ? 1 : k == 3 ? -1 : 0; glVertex2f(cx + dx * g, cy + dy * g); glVertex2f(cx + dx * (g + 8), cy + dy * (g + 8)); }
        if (A.hit_until > now) { glColor3f(1, 0.3f, 0.2f); for (int k = 0; k < 4; k++) { const float dx = k & 1 ? 1 : -1, dy = k & 2 ? 1 : -1; glVertex2f(cx + dx * 9, cy + dy * 9); glVertex2f(cx + dx * 18, cy + dy * 18); } }
        glEnd();
        if (A.hurt_until > now) {                             /* from over there */
            const float a = arc_wrap((float)s->hurt_from_yaw - A.yaw) * RAD, al = (float)(A.hurt_until - now) / 700.0f; glColor4f(1, 0.15f, 0.1f, al); glBegin(GL_TRIANGLE_STRIP);
            for (int k = -5; k <= 5; k++) { const float b = a + (float)k * 0.07f, r1 = 108, r2 = 108 + 16 * (1 - fabsf((float)k) / 6); glVertex2f(cx - sinf(b) * r1, cy + cosf(b) * r1); glVertex2f(cx - sinf(b) * r2, cy + cosf(b) * r2); }
            glEnd(); glColor4f(0.8f, 0.05f, 0.05f, al * 0.16f); glRectf(0, 0, (float)vw, (float)vh);
        }
        bar(cx - 250, 34, 200, 14, (float)s->health / (float)pc_arw_health_max(), 0.92f, s->health > 35 ? 0.90f : 0.25f, s->health > 35 ? 0.82f : 0.2f);
        bar(cx - 250, 54, 200, 7, (float)s->shield / (float)pc_arw_shield_max(), 0.36f, 0.68f, 0.95f);
        snprintf(t, sizeof t, "%d", s->health); text(t, cx - 250, 70, 13, 1, 1, 1);
        const int max = pc_arw_ammo_max(w); glColor4f(0.06f, 0.08f, 0.10f, 0.55f); glRectf(cx + 80, 28, cx + 256, 74);
        if (A.c.me.reload > 0) snprintf(t, sizeof t, "RELOADING"); else if (max) snprintf(t, sizeof t, "%d / %d", A.c.me.ammo[w], max); else snprintf(t, sizeof t, "%s", w == pc_arw_flag() ? "SWING IT" : "-");
        text(t, cx + 250 - text_w(t, 13), 34, 13, 1, 1, 1); text(arc_weapon_name(w), cx + 250 - text_w(arc_weapon_name(w), 9), 58, 9, 0.85f, 0.88f, 0.9f);
        if (A.c.me.carrying) { const int gone = s->flag[mine].state != ARC_FLAG_HOME; text_c(gone ? "YOUR FLAG IS GONE: HOLD ON UNTIL IT IS BACK" : "TAKE THE FLAG TO YOUR BASE", cx, 92, 10, 1, 0.9f, 0.5f); }
    } else if (s->phase == ARC_PLAY) {
        glColor4f(0.05f, 0.06f, 0.08f, 0.35f); glRectf(0, 0, (float)vw, (float)vh); snprintf(t, sizeof t, "BACK IN %d", s->respawn * pc_arc_tick_ms() / 1000 + 1); text_c(t, cx, cy + 100, 20, 1, 1, 1);
        if (touch) board = 1;
    }
    if (s->phase == ARC_BREAK || board) {
        glColor4f(0.06f, 0.08f, 0.11f, 0.84f); glRectf(cx - 400, cy - 180, cx + 400, cy + 190);
        if (s->phase == ARC_BREAK) {
            if (s->winner == 2) snprintf(t, sizeof t, "A DRAW"); else snprintf(t, sizeof t, "%s WINS", TEAM_NAME[s->winner & 1]);
            const float *c = s->winner == 2 ? TEAM_TEXT[mine] : TEAM_TEXT[s->winner & 1]; text_c(t, cx, cy + 212, 28, c[0], c[1], c[2]);
            snprintf(t, sizeof t, "NEXT: %s IN %d", arc_map_name(pc_ctf_next_map(s->map)), left + 1); text_c(t, cx, cy - 208, 12, 1, 1, 1);
        }
        for (int k = 0; k < 2; k++) {
            const float x = cx - 380 + (float)k * 395; float y = cy + 150; const float *c = TEAM_TEXT[k]; int done[ARC_PLAYERS] = { 0 };
            snprintf(t, sizeof t, "%s %d", TEAM_NAME[k], s->score[k]); text(t, x, y, 15, c[0], c[1], c[2]); text("FLAGS  KILLS  DEATHS", x + 190, y + 2, 6.5f, 0.7f, 0.75f, 0.8f);
            for (;;) {
                int best = -1; for (int i = 0; i < ARC_PLAYERS; i++) if (!done[i] && (s->present >> i & 1) && team_of(s, i) == k && (best < 0 || A.c.names.caps[i] * 100 + A.c.names.kills[i] > A.c.names.caps[best] * 100 + A.c.names.kills[best])) best = i;
                if (best < 0) break;
                done[best] = 1; y -= 34; const int bot = !!(s->p[best].flags & ARC_P_BOT), us = best == me;
                snprintf(t, sizeof t, "%s%s", name_of(best), bot ? " (BOT)" : ""); text(t, x, y, 8.5f, us ? 1 : 0.85f, us ? 0.9f : 0.88f, us ? 0.4f : 0.9f);
                snprintf(t, sizeof t, "%d", A.c.names.caps[best]); text(t, x + 205, y, 9, 1, 1, 1); snprintf(t, sizeof t, "%d", A.c.names.kills[best]); text(t, x + 262, y, 9, 1, 1, 1); snprintf(t, sizeof t, "%d", A.c.names.deaths[best]); text(t, x + 322, y, 9, 1, 1, 1);
            }
        }
    }
    if (pc_clock_ms() - A.c.heard_ms > 1500) text_c("THE CONNECTION IS WEAK", cx, (float)vh - 118, 10, 1, 0.5f, 0.4f);
    glDisable(GL_BLEND);
}
static void add_tracer(float ox, float oy, float oz, float yaw, float pitch, int team, int w) {
    if (pc_arw_range(w) < 50) return;
    Tracer *q = &A.tr[A.tr_n++ % 24]; float f[3]; arc_forward(yaw, pitch, &f[0], &f[1], &f[2]);
    const float d = arc_ray(&A.c.map, ox, oy, oz, f[0], f[1], f[2], 600), r = -yaw * RAD;
    q->a[0] = ox + cosf(r) * 0.9f + f[0] * 3; q->a[1] = oy - 0.7f + f[1] * 3; q->a[2] = oz + sinf(r) * 0.9f + f[2] * 3; q->b[0] = ox + f[0] * d; q->b[1] = oy + f[1] * d; q->b[2] = oz + f[2] * d; q->team = team; q->until = SDL_GetTicks() + 70;
}
static void draw(SDL_Window *win, float part, int vw, int vh, int board, int touch) {
    const ArcSnapPacket *s = arc_client_now(&A.c); const int me = A.c.seat, mine = team_of(s, me); const float t = (float)fmod(A.now_ticks * 0.016, 600); const unsigned now = SDL_GetTicks();
    build_map();
    const ArcBody *a = &A.c.me_before, *b = &A.c.me; float eye[3] = { a->x + (b->x - a->x) * part + A.c.off_x, a->y + (b->y - a->y) * part + A.c.off_y + (s->health > 0 ? pc_arc_eye(b->crouch) : 1.5f), a->z + (b->z - a->z) * part + A.c.off_z };
    if (s->health <= 0) {                                     /* dead: from behind and above, as far as the walls let us */
        float f[3]; arc_forward(A.yaw, -20, &f[0], &f[1], &f[2]); const float d = arc_ray(&A.c.map, eye[0], eye[1] + 2, eye[2], -f[0], -f[1], -f[2], 16) - 0.6f; eye[1] += 2; for (int k = 0; k < 3; k++) eye[k] -= f[k] * (d > 0 ? d : 0);
    }
    const float *sky = PAPER[s->map].sky; glClearColor(sky[0], sky[1], sky[2], 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); glEnable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluPerspective(A.fov, (double)vw / vh, 0.4, 2400.0); glMatrixMode(GL_MODELVIEW); glLoadIdentity(); glRotatef(-A.pitch, 1, 0, 0); glRotatef(-A.yaw, 0, 1, 0); glTranslatef(-eye[0], -eye[1], -eye[2]);
    { const float fc[4] = { sky[0], sky[1], sky[2], 1 }; glEnable(GL_FOG); glFogi(GL_FOG_MODE, GL_LINEAR); glFogfv(GL_FOG_COLOR, fc); glFogf(GL_FOG_START, 150); glFogf(GL_FOG_END, 1300); }
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1, 1); glLineWidth(1.6f); glCallList(A.list);
    for (int f = 0; f < 2; f++) if (s->flag[f].state != ARC_FLAG_CARRIED) { glPushMatrix(); glTranslatef((float)s->flag[f].x / ARC_POS, (float)s->flag[f].y / ARC_POS, (float)s->flag[f].z / ARC_POS); glRotatef(t * 20, 0, 1, 0); if (s->flag[f].state == ARC_FLAG_DROPPED) glRotatef(18, 0, 0, 1); cloth(f, t); glPopMatrix(); }
    for (int i = 0; i < ARC_PLAYERS; i++) {
        ArcPose p; if (i == me) continue;
        if (!arc_client_pose(&A.c, i, A.now_ticks - ARC_BEHIND, &p)) { A.was_alive[i] = 0; continue; }
        if (p.alive) { if (A.have_shots >> i & 1 && p.shots != A.shots[i]) add_tracer(p.x, p.y + pc_arc_eye(p.crouch), p.z, p.yaw, p.pitch, p.team, p.weapon); A.shots[i] = p.shots; A.have_shots |= 1 << i; A.was_alive[i] = 1; doll(&p, p.team, t + (float)i, 0); }
        else { if (A.was_alive[i]) { A.was_alive[i] = 0; A.dead_since[i] = now; } const float k = (float)(now - A.dead_since[i]) / 350.0f; if (A.dead_since[i] && k < 6) doll(&p, p.team, 0, k < 1 ? k : 1); }
    }
    glLineWidth(2.5f); glBegin(GL_LINES);
    for (int i = 0; i < 24; i++) if (A.tr[i].until > now) { glColor3f(1, 0.95f, 0.7f); glVertex3fv(A.tr[i].a); glColor3fv(TEAM_TEXT[A.tr[i].team]); glVertex3fv(A.tr[i].b); }
    glEnd(); glLineWidth(1.6f);
    /* the hands */
    if (s->health > 0 && s->phase == ARC_PLAY && A.fov > 40) {
        glClear(GL_DEPTH_BUFFER_BIT); glDisable(GL_FOG); glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluPerspective(60, (double)vw / vh, 0.1, 50); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glTranslatef(0.80f + 0.03f * sinf(A.bob), -0.78f + 0.03f * fabsf(cosf(A.bob)) - (A.c.me.reload > 0 ? 0.5f : 0) - (float)(A.c.me.cooldown > 8 && A.c.me.weapon != A.weapon ? 0.3f : 0), -2.5f + A.recoil * 0.25f); glRotatef(A.recoil * 7, 1, 0, 0); glRotatef(4, 0, 1, 0);
        if (A.c.me.weapon == 0 || A.c.me.weapon == pc_arw_flag()) glRotatef(A.recoil * -70, 1, 0.4f, 0);
        glScalef(0.55f, 0.55f, 0.55f); gun(A.c.me.weapon, mine); { const float *c = TEAM[mine]; box(0.05f, -0.42f, 0.95f, 0.40f, 0.40f, 1.4f, c, 1); }
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    hud(s, eye, vw, vh, board, touch); if (touch) pc_touch_draw((float)vw, (float)vh);
    SDL_GL_SwapWindow(win);
}
static void waiting(SDL_Window *win, int vw, int vh, const char *what) {
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glClearColor(0.10f, 0.13f, 0.17f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, vw, 0, vh, -1, 1); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glColor3f(0.95f, 0.93f, 0.86f); pc_draw_string(what, (float)vw / 2 - text_w(what, 16) / 2, (float)vh / 2, 16); SDL_GL_SwapWindow(win);
}

/* ---- the loop ------------------------------------------------------------------------------------------------------------------- */
int pc_run_arcade(SDL_Window *win, const PcCfg *cfg, const unsigned char ticket[PC_TICKET_TOTAL_LEN], char *notice, size_t notice_len) {
    unsigned char pkt[sizeof(PcConnectPacket) + 1 + PC_NAME_MAX]; PcConnectPacket cp; int quit = 0, running = 1, vw = 1280, vh = PC_VIEW_H, seen_yaw = 0; notice[0] = 0;
    memset(&A, 0, sizeof A); A.list_map = -1; A.weapon = 2; A.fov = 80; memset(pkt, 0, sizeof pkt); memset(&cp, 0, sizeof cp);
    cp.hdr.type = PC_PACKET_CONNECT; memcpy(cp.ticket, ticket, PC_TICKET_TOTAL_LEN); memcpy(pkt, &cp, sizeof cp); snprintf((char *)pkt + sizeof cp + 1, PC_NAME_MAX, "%s", cfg->name);
    struct hostent *he = gethostbyname(cfg->server_host); unsigned ip;
    if (!he) { snprintf(notice, notice_len, "THAT ADDRESS IS NOT A SERVER"); return 0; }
    memcpy(&ip, he->h_addr, 4);
    if (!arc_client_open(&A.c, ip, cfg->server_port, pkt, sizeof pkt)) { snprintf(notice, notice_len, "NO NETWORK"); return 0; }
    printf("[arcade] joining %s:%d as %s\n", cfg->server_host, cfg->server_port, cfg->name);
    SDL_GameController *pad = NULL; for (int i = 0; i < SDL_NumJoysticks() && !pad; i++) if (SDL_IsGameController(i)) pad = SDL_GameControllerOpen(i);
    SDL_SetRelativeMouseMode(SDL_TRUE); pc_touch_release_all();
    unsigned next = SDL_GetTicks(), last = next, clock_gap = pc_clock_ms() - next; int press_fire = 0, pad_down[SDL_CONTROLLER_BUTTON_MAX] = { 0 };
    while (running) {
        SDL_Event e; int dw = 1, dh = 1; const float sens = 0.13f * A.fov / 80.0f; SDL_GetWindowSize(win, &dw, &dh);
        while (SDL_PollEvent(&e)) {
            pc_touch_event(&e, dw, dh);
            if (e.type == SDL_QUIT) { running = 0; quit = 1; }
            else if (e.type == SDL_MOUSEMOTION && e.motion.which != SDL_TOUCH_MOUSEID) { A.yaw = arc_wrap(A.yaw - (float)e.motion.xrel * sens); A.pitch -= (float)e.motion.yrel * sens; }
            else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT) press_fire = 1;
            else if (e.type == SDL_MOUSEWHEEL && e.wheel.y) A.weapon = (A.weapon + (e.wheel.y > 0 ? pc_arw_count() - 1 : 1)) % pc_arw_count();
            else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                const int k = (int)e.key.keysym.sym;
                if (k == SDLK_ESCAPE || k == SDLK_AC_BACK) running = 0;
                if (k >= SDLK_1 && k < SDLK_1 + pc_arw_count()) A.weapon = k - SDLK_1;
            }
        }
        pc_view_update(win, &vw, &vh);
        unsigned now = SDL_GetTicks(); arc_client_poll(&A.c, now + clock_gap);
        if (A.c.state == ARC_CL_REFUSED || A.c.state == ARC_CL_LOST) { snprintf(notice, notice_len, "%s", A.c.why); printf("[arcade] %s\n", A.c.why); break; }
        const ArcSnapPacket *s = arc_client_now(&A.c);
        if (!s) { waiting(win, vw, vh, "JOINING"); SDL_Delay(16); next = last = SDL_GetTicks(); continue; }
        if (!seen_yaw) { seen_yaw = 1; printf("[arcade] in: seat %d, %s, %s\n", A.c.seat, TEAM_NAME[team_of(s, A.c.seat)], arc_map_name(s->map)); }
        { static int was; static int game; if ((s->health > 0 && !was) || game != s->game_nr) { A.yaw = s->you.yaw; A.pitch = 0; } was = s->health > 0; game = s->game_nr; }   /* a new life looks where the spawn does */
        ArcEvent ev; while (arc_client_event(&A.c, &ev)) on_event(s, &ev, A.c.seat);
        if (A.have_hits) { if (s->hits != A.hits) A.hit_until = now + 160; if (s->hurt != A.hurt) A.hurt_until = now + 700; }
        A.hits = s->hits; A.hurt = s->hurt; A.have_hits = 1;
        /* what the player wants */
        const Uint8 *k = SDL_GetKeyboardState(NULL); const Uint32 mb = pc_touch_enabled() ? 0 : SDL_GetMouseState(NULL, NULL); PcTouch t; pc_touch_take(&t);
        float mx = (float)(k[SDL_SCANCODE_D] - k[SDL_SCANCODE_A]) + t.move_x, mz = (float)(k[SDL_SCANCODE_W] - k[SDL_SCANCODE_S]) + t.move_z; ArcCmd c; memset(&c, 0, sizeof c);
        int zoom = (mb & SDL_BUTTON_RMASK) != 0, fire = press_fire || (mb & SDL_BUTTON_LMASK) || t.fire || t.fire_pressed, jump = k[SDL_SCANCODE_SPACE] || t.jump, crouch = k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_C] || k[SDL_SCANCODE_LSHIFT] || t.crouch, reload = k[SDL_SCANCODE_R], board = k[SDL_SCANCODE_TAB];
        if (pc_touch_enabled()) { A.yaw = arc_wrap(A.yaw - t.look_dx * sens); A.pitch -= t.look_dy * sens; if (t.weapon_pressed) A.weapon = (A.weapon + 1) % pc_arw_count(); if (t.use_pressed) { if (A.weapon == 4) A.zoom_toggle = !A.zoom_toggle; else reload = 1; } if (A.weapon != 4) A.zoom_toggle = 0; zoom |= A.zoom_toggle; }
        if (pad) {
#define AX(a) (abs(SDL_GameControllerGetAxis(pad, a)) > 6500 ? (float)SDL_GameControllerGetAxis(pad, a) / 32767.0f : 0.0f)
            const float dt = (float)(now - last) / 1000.0f, lx = AX(SDL_CONTROLLER_AXIS_RIGHTX), ly = AX(SDL_CONTROLLER_AXIS_RIGHTY); mx += AX(SDL_CONTROLLER_AXIS_LEFTX); mz -= AX(SDL_CONTROLLER_AXIS_LEFTY);
            A.yaw = arc_wrap(A.yaw - lx * fabsf(lx) * 210 * dt * A.fov / 80); A.pitch -= ly * fabsf(ly) * 140 * dt * A.fov / 80; fire |= SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 9000; zoom |= SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 9000;
            int edge[SDL_CONTROLLER_BUTTON_MAX]; for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++) { const int d = SDL_GameControllerGetButton(pad, (SDL_GameControllerButton)b); edge[b] = d && !pad_down[b]; pad_down[b] = d; }
            jump |= pad_down[SDL_CONTROLLER_BUTTON_A]; crouch |= pad_down[SDL_CONTROLLER_BUTTON_B]; reload |= pad_down[SDL_CONTROLLER_BUTTON_X]; board |= pad_down[SDL_CONTROLLER_BUTTON_BACK];
            if (edge[SDL_CONTROLLER_BUTTON_Y] || edge[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER]) A.weapon = (A.weapon + 1) % pc_arw_count();
            if (edge[SDL_CONTROLLER_BUTTON_LEFTSHOULDER]) A.weapon = (A.weapon + pc_arw_count() - 1) % pc_arw_count();
        }
        A.pitch = A.pitch > 88 ? 88 : A.pitch < -88 ? -88 : A.pitch;
        { const float l = sqrtf(mx * mx + mz * mz); if (l > 1) { mx /= l; mz /= l; } }
        c.fwd = (int8_t)(mz * 127); c.strafe = (int8_t)(mx * 127); c.yaw = A.yaw; c.pitch = A.pitch; c.weapon = (uint8_t)A.weapon; c.buttons = (uint8_t)((jump ? ARC_JUMP : 0) | (crouch ? ARC_CROUCH : 0) | (fire ? ARC_FIRE : 0) | (reload ? ARC_RELOAD : 0));
        A.fov += ((zoom && !A.c.me.carrying ? pc_arw_zoom(A.c.me.weapon) : 80) - A.fov) * 0.3f;
        /* its ticks */
        const unsigned tick = (unsigned)pc_arc_tick_ms(); if (now - next > 200) next = now;
        while ((int)(now - next) >= 0) {
            if (arc_client_tick(&A.c, &c, now + clock_gap)) { A.recoil = 1; add_tracer(A.c.me.x, A.c.me.y + pc_arc_eye(A.c.me.crouch), A.c.me.z, A.yaw, A.pitch, team_of(s, A.c.seat), A.c.me.weapon); }
            press_fire = 0; next += tick; A.recoil *= 0.86f; if (A.c.me.ground) A.bob += sqrtf(A.c.me.vx * A.c.me.vx + A.c.me.vz * A.c.me.vz) * 0.2f;
        }
        const double real = arc_client_server_tick(&A.c, (double)(now + clock_gap)), step = (double)(now - last) / tick;      /* smooth, and never backwards */
        A.now_ticks += step; if (fabs(real - A.now_ticks) > 12) A.now_ticks = real; else A.now_ticks += (real - A.now_ticks) * 0.05;
        last = now;
        draw(win, 1.0f - (float)(next - now) / (float)tick, vw, vh, board, pc_touch_enabled());
        SDL_Delay(1);
    }
    arc_client_close(&A.c);
    if (pad) SDL_GameControllerClose(pad);
    if (A.list) glDeleteLists(A.list, 1);
    glDisable(GL_FOG); glDisable(GL_BLEND); SDL_SetRelativeMouseMode(SDL_FALSE); pc_touch_release_all();
    return quit;
}
