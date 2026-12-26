/* arc_bots.c -- how bots find their way and what they see. What they want and how good they are is PARENA (arcade_bot_mod.prn).
 *
 * The way: the map as a grid of cells, each with the lowest floor a body can stand on there. For each of the four places a bot may want
 * to go (either flag, either base) the distance from every cell; a bot walks downhill in that. A flag that moves makes its distances
 * old, so they are made again, at most one of the four a tick. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "arc_sim.h"
#include "arc_rules.h"

#define CELL 5.0f
#define FAR 0x7fffffff
#define CLIMB 7.5f          /* what a jump gets you up */
#define RING 64             /* Dial's buckets: more than the dearest step */
#define RAD (3.14159265f / 180.0f)

struct ArcNav {
    int nx, nz; float x0, z0;
    float *floor;                         /* a cell's floor, or < -1 where nobody can stand */
    int *dist[4]; int goal[4]; uint32_t made[4];
    int *queue, *next;                    /* scratch: bucket lists */
};
enum { G_FLAG0, G_FLAG1, G_HOME0, G_HOME1 };

static float floor_at(const ArcMap *m, float x, float z) {
    const float pad = pc_arc_half_width() + 0.15f, tall = pc_arc_height(0);
    float h = 0;
    if (x < m->min_x + 2 || x > m->max_x - 2 || z < m->min_z + 2 || z > m->max_z - 2) return -2;
    for (int guard = 0; guard < 12; guard++) {
        float up = -1;
        for (int i = 1; i < m->n; i++) {
            const ArcBox *b = &m->box[i];
            if (fabsf(x - b->x) >= b->w / 2 + pad || fabsf(z - b->z) >= b->d / 2 + pad) continue;
            if (h < b->y + b->h / 2 - 0.01f && h + tall > b->y - b->h / 2 && b->y + b->h / 2 > up) up = b->y + b->h / 2;
        }
        if (up < 0) return h;
        h = up;
    }
    return -2;
}
static int cell_of(const ArcNav *n, float x, float z) {
    int i = (int)lroundf((x - n->x0) / CELL), k = (int)lroundf((z - n->z0) / CELL);
    i = i < 0 ? 0 : i >= n->nx ? n->nx - 1 : i; k = k < 0 ? 0 : k >= n->nz ? n->nz - 1 : k;
    return k * n->nx + i;
}
/* A step from a to b: what it costs, or 0 when it cannot be made. */
static int step_cost(const ArcNav *n, int a, int b, int diagonal) {
    if (n->floor[b] < -1) return 0;
    const float up = n->floor[b] - n->floor[a];
    if (up > CLIMB) return 0;
    return (diagonal ? 7 : 5) + (up > 0.5f ? 18 : 0) + (up < -14.0f ? 10 : 0);
}
static const int DI[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, DK[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
static int neighbour(const ArcNav *n, int c, int d) {
    const int i = c % n->nx + DI[d], k = c / n->nx + DK[d];
    if (i < 0 || k < 0 || i >= n->nx || k >= n->nz) return -1;
    if (d >= 4 && (n->floor[c + DI[d]] < -1 || n->floor[c + DK[d] * n->nx] < -1 ||
                   fabsf(n->floor[c + DI[d]] - n->floor[c]) > 0.6f || fabsf(n->floor[c + DK[d] * n->nx] - n->floor[c]) > 0.6f)) return -1;   /* no cutting corners */
    return k * n->nx + i;
}
static void fill(ArcNav *n, int which, int goal) {
    int *dist = n->dist[which], head[RING], total = n->nx * n->nz, waiting = 1;
    for (int i = 0; i < total; i++) dist[i] = FAR;
    for (int i = 0; i < RING; i++) head[i] = -1;
    /* queue[] is a list per bucket; a cell may be reached twice, the stale one is skipped */
    static const int none = -1; (void)none;
    dist[goal] = 0; n->next[goal] = -1; head[0] = goal;
    for (int d = 0; waiting > 0; d++) {
        int c = head[d % RING]; head[d % RING] = -1;
        while (c >= 0) {
            const int nx = n->next[c]; waiting--;
            if (dist[c] == d) for (int e = 0; e < 8; e++) {
                const int o = neighbour(n, c, e);
                if (o < 0) continue;
                const int cost = step_cost(n, o, c, e >= 4);   /* backwards: from o to c */
                if (n->floor[o] < -1 || cost == 0 || d + cost >= dist[o]) continue;
                if (dist[o] != FAR) {                           /* take it out of the bucket it waits in */
                    int *at = &head[dist[o] % RING];
                    while (*at != o) at = &n->next[*at];
                    *at = n->next[o]; waiting--;
                }
                dist[o] = d + cost; n->next[o] = head[dist[o] % RING]; head[dist[o] % RING] = o; waiting++;
            }
            c = nx;
        }
    }
    n->goal[which] = goal;
}
void arc_nav_free(ArcWorld *w) {
    if (!w->nav) return;
    free(w->nav->floor); free(w->nav->next);
    for (int i = 0; i < 4; i++) free(w->nav->dist[i]);
    free(w->nav); w->nav = NULL;
}
/* the nearest cell to (x, z) somebody can stand in */
static int stand_cell(const ArcNav *n, float x, float z) {
    const int c = cell_of(n, x, z);
    if (n->floor[c] > -1) return c;
    for (int r = 1; r < 8; r++) for (int k = -r; k <= r; k++) for (int i = -r; i <= r; i++) {
        const int o = cell_of(n, x + (float)i * CELL, z + (float)k * CELL);
        if (n->floor[o] > -1) return o;
    }
    return c;
}
static void goal_place(const ArcWorld *w, int g, float *x, float *z) {
    if (g < 2) { *x = w->flag[g].x; *z = w->flag[g].z; }
    else { *x = pc_map_flag(w->map.id, g - 2, 0); *z = pc_map_flag(w->map.id, g - 2, 2); }
}
void arc_nav_new_map(ArcWorld *w) {
    arc_nav_free(w);
    ArcNav *n = calloc(1, sizeof *n);
    const ArcMap *m = &w->map;
    const int hx = (int)((m->max_x - m->min_x) / 2 / CELL), hz = (int)((m->max_z - m->min_z) / 2 / CELL);
    n->nx = hx * 2 + 1; n->nz = hz * 2 + 1; n->x0 = -(float)hx * CELL; n->z0 = -(float)hz * CELL;   /* 0, 0 is the middle of a cell */
    const size_t total = (size_t)(n->nx * n->nz);
    n->floor = malloc(total * sizeof *n->floor); n->next = malloc(total * sizeof *n->next);
    for (int k = 0; k < n->nz; k++) for (int i = 0; i < n->nx; i++) n->floor[k * n->nx + i] = floor_at(m, n->x0 + (float)i * CELL, n->z0 + (float)k * CELL);
    w->nav = n;
    for (int g = 0; g < 4; g++) { float x, z; goal_place(w, g, &x, &z); n->dist[g] = malloc(total * sizeof(int)); fill(n, g, stand_cell(n, x, z)); }
}
int arc_nav_distance(ArcWorld *w, float fx, float fz, float tx, float tz) {
    ArcNav *n = w->nav; const int keep = n->goal[0];
    fill(n, 0, stand_cell(n, tx, tz));
    const int d = n->dist[0][stand_cell(n, fx, fz)];
    fill(n, 0, keep);
    return d == FAR ? -1 : d;
}

static int sees(const ArcWorld *w, const ArcBody *a, const ArcBody *b, float *dist) {
    const float ey = a->y + pc_arc_eye(a->crouch), dx = b->x - a->x, dy = b->y + 3.0f - ey, dz = b->z - a->z, d = sqrtf(dx * dx + dy * dy + dz * dz);
    *dist = d;
    if (d < 0.01f || d > pc_bot_sight()) return 0;
    return arc_ray(&w->map, a->x, ey, a->z, dx / d, dy / d, dz / d, d) >= d - 0.5f;
}
static float turn(float from, float to, float by) { const float d = arc_wrap(to - from); return arc_wrap(from + (d > by ? by : d < -by ? -by : d)); }
static uint32_t dice(ArcWorld *w) { w->rng ^= w->rng << 13; w->rng ^= w->rng >> 17; w->rng ^= w->rng << 5; return w->rng; }
static float dice1(ArcWorld *w) { return (float)(dice(w) & 0xffff) / 32767.5f - 1.0f; }

static void think(ArcWorld *w, int s, int nr) {
    ArcPlayer *p = &w->p[s]; ArcBody *b = &p->b; ArcNav *n = w->nav; ArcCmd *c = &p->cmd;
    /* who is in sight: the nearest enemy, a carrier counts as half as far. Looked at every fourth tick. */
    if (((int)w->tick + s) % 4 == 0) {
        int best = -1; float best_d = 1e9f;
        for (int i = 0; i < ARC_PLAYERS; i++) {
            const ArcPlayer *q = &w->p[i]; float d;
            if (!q->active || !q->alive || q->team == p->team || !sees(w, b, &q->b, &d)) continue;
            if (q->b.carrying) d *= 0.5f;
            if (i == p->seen) d *= 0.8f;                       /* and it does not change its mind all the time */
            if (d < best_d) { best_d = d; best = i; }
        }
        p->seen_ticks = best >= 0 && best == p->seen ? p->seen_ticks + 4 : 0; p->seen = best;
    }
    /* the way */
    const int g = pc_bot_goal(nr, b->carrying, w->flag[p->team].state, w->flag[!p->team].state);
    const int field = g == 0 ? G_FLAG0 + !p->team : g == 1 ? G_FLAG0 + p->team : G_HOME0 + p->team;
    const int *dist = n->dist[field];
    int cell = stand_cell(n, b->x, b->z), at = cell;
    float tx, tz, goal_x, goal_z; goal_place(w, field, &goal_x, &goal_z);
    int climb = 0, there = dist[cell] <= 15;
    for (int k = 0; k < 6; k++) {                              /* look a few cells ahead, as far as the floor stays level */
        int best = -1;
        for (int e = 0; e < 8; e++) { const int o = neighbour(n, at, e); if (o >= 0 && dist[o] != FAR && step_cost(n, at, o, e >= 4) && dist[o] < dist[best < 0 ? at : best]) best = o; }
        if (best < 0) break;
        const float up = n->floor[best] - n->floor[at];
        if (k > 0 && fabsf(up) > 0.6f) break;
        if (up > 0.6f) { climb = 1; at = best; break; }
        at = best;
        /* straight there, or round a corner? the cells beside the line have to be level too */
        const int ci = cell % n->nx, ck = cell / n->nx, ai = at % n->nx, ak = at / n->nx; int clear = 1;
        for (int q = 1; q < 6 && clear; q++) { const int o = (int)lroundf((float)ck + (float)(ak - ck) * (float)q / 6.0f) * n->nx + (int)lroundf((float)ci + (float)(ai - ci) * (float)q / 6.0f); clear = n->floor[o] > -1 && fabsf(n->floor[o] - n->floor[cell]) < 0.6f; }
        if (!clear) break;
    }
    if (there) { tx = goal_x; tz = goal_z; } else { tx = n->x0 + (float)(at % n->nx) * CELL; tz = n->z0 + (float)(at / n->nx) * CELL; }
    if (there && g == 2 && !b->carrying) { const float a = (float)(w->tick / 200 + (uint32_t)s * 7) * 2.4f; tx += sinf(a) * 14.0f; tz += cosf(a) * 14.0f; }   /* a guard walks about */
    if (n->floor[at] > b->y + 0.6f) climb = 1;
    float wx = tx - b->x, wz = tz - b->z, wl = sqrtf(wx * wx + wz * wz);
    c->buttons = 0; c->weapon = b->weapon < pc_arw_count() ? b->weapon : 2;
    /* where to look */
    float want_yaw = wl > 0.5f ? atan2f(-wx, -wz) / RAD : b->yaw, want_pitch = 0, off = 180;
    if (p->seen >= 0 && w->p[p->seen].alive) {
        const ArcBody *q = &w->p[p->seen].b;
        const float dx = q->x - b->x, dz = q->z - b->z, flat = sqrtf(dx * dx + dz * dz), dy = q->y + 3.2f - (b->y + pc_arc_eye(b->crouch));
        if (w->tick % 24 == (uint32_t)s) { const float e = pc_bot_error(flat, sqrtf(q->vx * q->vx + q->vz * q->vz)); p->err_yaw = dice1(w) * e; p->err_pitch = dice1(w) * e * 0.6f; }
        want_yaw = atan2f(-dx, -dz) / RAD + p->err_yaw; want_pitch = atan2f(dy, flat) / RAD + p->err_pitch;
        off = fabsf(arc_wrap(want_yaw - b->yaw)) + fabsf(want_pitch - b->pitch);
        c->weapon = (uint8_t)pc_bot_weapon(flat, nr);
        const float reach = pc_arw_range(b->weapon);
        if (pc_bot_fires(off, p->seen_ticks, nr) && flat < reach && w->p[p->seen].protect == 0 && (pc_arw_automatic(b->weapon) || w->tick % 3)) c->buttons |= ARC_FIRE;
        if (pc_bot_strafes(b->carrying, flat) && wl > 0.01f && !climb) {   /* sideways while still getting on */
            if (--p->strafe_ticks <= 0) { p->strafe_dir = (dice(w) & 1) ? 1 : -1; p->strafe_ticks = 25 + (int)(dice(w) % 45); }
            const float ux = wx / wl, uz = wz / wl; wx = ux + (float)p->strafe_dir * -uz * 0.7f; wz = uz + (float)p->strafe_dir * ux * 0.7f; wl = sqrtf(wx * wx + wz * wz);
        }
    }
    c->yaw = turn(b->yaw, want_yaw, pc_bot_turn(fabsf(arc_wrap(want_yaw - b->yaw))));
    c->pitch = b->pitch + (want_pitch - b->pitch) * 0.2f;
    /* the stick, relative to where it looks */
    const float r = -c->yaw * RAD; float f = 0, st = 0;
    if (wl > 0.5f || climb) { const float l = wl > 0.01f ? wl : 1; f = (sinf(r) * wx - cosf(r) * wz) / l; st = (cosf(r) * wx + sinf(r) * wz) / l; }
    c->fwd = (int8_t)(f * 127); c->strafe = (int8_t)(st * 127);
    /* up a step: jump, and stay light until on top */
    if (climb || (!b->ground && b->vy > 0)) c->buttons |= ARC_JUMP;
    /* going nowhere: jump, and lean to one side */
    if ((w->tick + (uint32_t)s) % 30 == 0) {
        const float mx = b->x - p->last_x, mz = b->z - p->last_z;
        p->stuck_ticks = mx * mx + mz * mz < 9.0f && !there ? p->stuck_ticks + 30 : 0;
        p->last_x = b->x; p->last_z = b->z;
    }
    if (p->stuck_ticks >= 60) { c->buttons |= ARC_JUMP; c->strafe = (int8_t)((p->stuck_ticks / 60 + s) % 2 ? 127 : -127); if (p->stuck_ticks % 120 == 90) c->fwd = (int8_t)-c->fwd; }
    if (p->seen < 0 && pc_arw_ammo_max(b->weapon) && b->ammo[b->weapon] * 2 < pc_arw_ammo_max(b->weapon)) c->buttons |= ARC_RELOAD;
}
void arc_bots_think(ArcWorld *w) {
    ArcNav *n = w->nav;
    /* the oldest of the distances that are wrong by now */
    int old = -1;
    for (int g = 0; g < 2; g++) {
        float x, z; goal_place(w, g, &x, &z);
        if (stand_cell(n, x, z) != n->goal[g] && w->tick - n->made[g] >= 24 && (old < 0 || n->made[g] < n->made[old])) old = g;
    }
    if (old >= 0) { float x, z; goal_place(w, old, &x, &z); fill(n, old, stand_cell(n, x, z)); n->made[old] = w->tick; }
    int nr[2] = { 0, 0 };
    for (int i = 0; i < ARC_PLAYERS; i++) if (w->p[i].active && w->p[i].bot) { const int k = nr[w->p[i].team]++; if (w->p[i].alive) think(w, i, k); }
}
