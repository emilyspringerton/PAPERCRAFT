/* arc_sim.c -- see arc_sim.h. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arc_sim.h"
#include "arc_rules.h"

#define RAD (3.14159265f / 180.0f)

const char *arc_map_name(int id) { static const char *const n[] = { "V0", "WASTE 77", "DUST" }; return id >= 0 && id < 3 ? n[id] : "?"; }
const char *arc_weapon_name(int w) { static const char *const n[] = { "KNIFE", "MAGNUM", "AR", "SHOTGUN", "SNIPER", "FLAG" }; return w >= 0 && w < 6 ? n[w] : "?"; }
float arc_wrap(float d) { d = fmodf(d, 360.0f); return d > 180.0f ? d - 360.0f : d < -180.0f ? d + 360.0f : d; }
void arc_forward(float yaw, float pitch, float *x, float *y, float *z) {
    float r = -yaw * RAD, p = pitch * RAD;
    *x = sinf(r) * cosf(p); *y = sinf(p); *z = -cosf(r) * cosf(p);
}
static uint32_t rnd(ArcWorld *w) { w->rng ^= w->rng << 13; w->rng ^= w->rng >> 17; w->rng ^= w->rng << 5; return w->rng; }
static float rnd1(ArcWorld *w) { return (float)(rnd(w) & 0xffff) / 32767.5f - 1.0f; }

/* ---- the map ------------------------------------------------------------------------------------------------------------------- */
void arc_map_load(ArcMap *m, int id) {
    memset(m, 0, sizeof *m);
    m->id = id; m->n = pc_map_box_count(id);
    if (m->n > ARC_BOXES_MAX) m->n = ARC_BOXES_MAX;
    for (int i = 0; i < m->n; i++) {
        ArcBox *b = &m->box[i];
        b->x = pc_map_box(id, i, 0); b->y = pc_map_box(id, i, 1); b->z = pc_map_box(id, i, 2);
        b->w = pc_map_box(id, i, 3); b->h = pc_map_box(id, i, 4); b->d = pc_map_box(id, i, 5);
    }
    m->min_x = m->box[0].x - m->box[0].w / 2; m->max_x = m->box[0].x + m->box[0].w / 2;
    m->min_z = m->box[0].z - m->box[0].d / 2; m->max_z = m->box[0].z + m->box[0].d / 2;
}
float arc_ray(const ArcMap *m, float ox, float oy, float oz, float dx, float dy, float dz, float max) {
    const float o[3] = { ox, oy, oz }, d[3] = { dx, dy, dz };
    if (dy < -1e-6f && -oy / dy < max && oy >= 0) max = -oy / dy;   /* the ground */
    for (int i = 1; i < m->n; i++) {
        const ArcBox *b = &m->box[i];
        const float c[3] = { b->x, b->y, b->z }, h[3] = { b->w / 2, b->h / 2, b->d / 2 };
        float t0 = 0.0f, t1 = max; int hit = 1;
        for (int a = 0; a < 3 && hit; a++) {
            if (fabsf(d[a]) < 1e-7f) { if (fabsf(o[a] - c[a]) > h[a]) hit = 0; continue; }
            float u = (c[a] - h[a] - o[a]) / d[a], v = (c[a] + h[a] - o[a]) / d[a];
            if (u > v) { float t = u; u = v; v = t; }
            if (u > t0) t0 = u;
            if (v < t1) t1 = v;
            if (t0 > t1) hit = 0;
        }
        if (hit && t0 < max) max = t0;
    }
    return max;
}

/* ---- one body, one tick ---------------------------------------------------------------------------------------------------------- */
static void collide(const ArcMap *m, ArcBody *b, float before_y) {
    const float pw = pc_arc_half_width(), ph = pc_arc_height(b->crouch);
    b->ground = 0;
    if (b->y <= 0.0f && b->x > m->min_x && b->x < m->max_x && b->z > m->min_z && b->z < m->max_z) { b->y = 0; b->vy = 0; b->ground = 1; }
    for (int i = 1; i < m->n; i++) {
        const ArcBox *q = &m->box[i];
        const float hw = q->w / 2, hd = q->d / 2, top = q->y + q->h / 2, bot = q->y - q->h / 2;
        if (b->x + pw <= q->x - hw || b->x - pw >= q->x + hw || b->z + pw <= q->z - hd || b->z - pw >= q->z + hd) continue;
        if (b->y >= top || b->y + ph <= bot) continue;
        const float dx = b->x - q->x, dz = b->z - q->z;
        switch (pc_arc_contact(before_y, ph, bot, top, dx, dz, q->w, q->d)) {
            case 0: b->y = top; b->vy = 0; b->ground = 1; break;
            case 1: b->vx = 0; b->x = dx > 0 ? q->x + hw + pw : q->x - hw - pw; break;
            case 2: b->vz = 0; b->z = dz > 0 ? q->z + hd + pw : q->z - hd - pw; break;
            default: b->y = bot - ph; if (b->vy > 0) b->vy = 0; break;
        }
    }
}
int arc_body_step(const ArcMap *m, ArcBody *b, const ArcCmd *c) {
    const int jump = (c->buttons & ARC_JUMP) != 0, fire = (c->buttons & ARC_FIRE) != 0;
    b->yaw = c->yaw; b->pitch = c->pitch < -89 ? -89 : c->pitch > 89 ? 89 : c->pitch;
    b->crouch = (c->buttons & ARC_CROUCH) != 0;
    /* move */
    float r = -b->yaw * RAD, f = (float)c->fwd / 127.0f, s = (float)c->strafe / 127.0f, push = sqrtf(f * f + s * s);
    float wx = 0, wz = 0;
    if (push > 0.001f) { wx = (sinf(r) * f + cosf(r) * s) / push; wz = (-cosf(r) * f + sinf(r) * s) / push; }
    float speed = sqrtf(b->vx * b->vx + b->vz * b->vz);
    float add = pc_arc_push(pc_arc_wish_speed(push, speed, b->ground, b->crouch), b->vx * wx + b->vz * wz);
    b->vx += wx * add; b->vz += wz * add;
    if (jump && b->ground) { b->vy += pc_arc_jump_speed(); b->ground = 0; }
    speed = sqrtf(b->vx * b->vx + b->vz * b->vz);
    float k = pc_arc_friction_scale(speed, b->ground, b->crouch);
    b->vx *= k; b->vz *= k;
    b->vy -= pc_arc_gravity(jump);
    float before = b->y;
    b->y += b->vy; collide(m, b, before);
    before = b->y; const int stood = b->ground;
    b->x += b->vx; b->z += b->vz; collide(m, b, before);
    b->ground |= (uint8_t)stood;
    /* hands */
    int was = b->weapon;
    b->weapon = (uint8_t)pc_arw_in_hand(c->weapon, b->weapon, b->carrying);
    if (b->weapon != was) { b->reload = 0; if (b->cooldown < 12) b->cooldown = 12; }
    if (b->cooldown > 0) b->cooldown--;
    const int w = b->weapon, max = pc_arw_ammo_max(w);
    if (b->reload > 0 && --b->reload == 0) b->ammo[w] = (uint8_t)max;
    if (b->reload == 0 && max > 0 && (b->ammo[w] == 0 || ((c->buttons & ARC_RELOAD) && b->ammo[w] < max))) b->reload = (int16_t)pc_arw_reload_ticks(b->ammo[w]);
    int fired = 0;
    if (fire && b->cooldown == 0 && b->reload == 0 && (pc_arw_automatic(w) || !b->fire_held)) {
        fired = 1; b->cooldown = (int16_t)pc_arw_cooldown(w);
        if (max > 0) b->ammo[w]--;
    }
    b->fire_held = (uint8_t)(fire && (b->fire_held || fired));   /* pressed a moment too early still counts */
    return fired;
}

/* ---- events, spawns, flags -------------------------------------------------------------------------------------------------------- */
static void event(ArcWorld *w, int type, int a, int b, int what) {
    ArcEvent *e = &w->ev[w->ev_next++ % ARC_EVENTS];
    e->type = (uint8_t)type; e->a = (int8_t)a; e->b = (int8_t)b; e->what = (uint8_t)what;
}
static void spawn(ArcWorld *w, int seat) {
    ArcPlayer *p = &w->p[seat];
    int best = 0; float best_d = -1;
    const int n = pc_map_spawn_count(), first = (int)(rnd(w) % (uint32_t)n);
    for (int k = 0; k < n; k++) {   /* the one with the most room around it */
        int s = (first + k) % n; float near = 1e9f;
        for (int i = 0; i < ARC_PLAYERS; i++) {
            if (i == seat || !w->p[i].active || !w->p[i].alive) continue;
            float dx = w->p[i].b.x - pc_map_spawn(w->map.id, p->team, s, 0), dz = w->p[i].b.z - pc_map_spawn(w->map.id, p->team, s, 2);
            if (dx * dx + dz * dz < near) near = dx * dx + dz * dz;
        }
        if (near > 10000.0f) near = 10000.0f;
        if (near > best_d) { best_d = near; best = s; }
    }
    const int keep = p->b.weapon < pc_arw_count() ? p->b.weapon : 2;
    memset(&p->b, 0, sizeof p->b);
    p->b.x = pc_map_spawn(w->map.id, p->team, best, 0); p->b.y = pc_map_spawn(w->map.id, p->team, best, 1); p->b.z = pc_map_spawn(w->map.id, p->team, best, 2);
    p->b.yaw = atan2f(p->b.x, p->b.z) / RAD;   /* to the middle */
    p->b.weapon = (uint8_t)keep;
    for (int i = 0; i < ARC_WEAPONS; i++) p->b.ammo[i] = (uint8_t)pc_arw_ammo_max(i);
    p->alive = 1; p->health = pc_arw_health_max(); p->shield = pc_arw_shield_max(); p->shield_delay = 0; p->respawn = 0; p->protect = pc_arw_protect_ticks();
    p->last_hurt_by = -1; p->seen = -1; p->seen_ticks = 0; p->stuck_ticks = 0;
    p->cmd.yaw = p->b.yaw; p->cmd.pitch = 0;
}
static void flag_home(ArcWorld *w, int t) {
    ArcFlag *f = &w->flag[t];
    f->state = ARC_FLAG_HOME; f->carrier = -1; f->ticks = 0;
    f->x = pc_map_flag(w->map.id, t, 0); f->y = pc_map_flag(w->map.id, t, 1); f->z = pc_map_flag(w->map.id, t, 2);
}
static void flag_drop(ArcWorld *w, int seat) {
    ArcPlayer *p = &w->p[seat];
    if (!p->b.carrying) return;
    const int t = !p->team; ArcFlag *f = &w->flag[t];
    p->b.carrying = 0;
    if (p->b.y < pc_arc_fall_y() / 2) { flag_home(w, t); event(w, ARC_EV_RETURN, -1, -1, t); return; }
    f->state = ARC_FLAG_DROPPED; f->carrier = -1; f->ticks = pc_ctf_drop_ticks();
    /* to the ground under them, so that everybody can reach it */
    f->x = p->b.x; f->z = p->b.z; f->y = p->b.y + 1.0f - arc_ray(&w->map, p->b.x, p->b.y + 1.0f, p->b.z, 0, -1, 0, 1000.0f);
    event(w, ARC_EV_DROP, seat, -1, t);
}
static void start_match(ArcWorld *w, int map) {
    arc_map_load(&w->map, map);
    w->phase = ARC_PLAY; w->ticks_left = pc_ctf_match_ticks(); w->winner = -1; w->score[0] = w->score[1] = 0; w->game_nr++;
    flag_home(w, 0); flag_home(w, 1);
    memset(w->was, 0, sizeof w->was);
    for (int i = 0; i < ARC_PLAYERS; i++) if (w->p[i].active) { w->p[i].alive = 0; w->p[i].kills = w->p[i].deaths = w->p[i].caps = 0; }
    for (int i = 0; i < ARC_PLAYERS; i++) if (w->p[i].active) spawn(w, i);
    arc_nav_new_map(w);
    event(w, ARC_EV_MATCH, -1, -1, map);
}
static void flags_step(ArcWorld *w) {
    for (int t = 0; t < 2; t++) {
        ArcFlag *f = &w->flag[t];
        if (f->state == ARC_FLAG_CARRIED) { const ArcBody *b = &w->p[(int)f->carrier].b; f->x = b->x; f->y = b->y; f->z = b->z; }
        else if (f->state == ARC_FLAG_DROPPED && --f->ticks <= 0) { flag_home(w, t); event(w, ARC_EV_RETURN, -1, -1, t); }
    }
    for (int i = 0; i < ARC_PLAYERS; i++) {
        ArcPlayer *p = &w->p[i];
        if (!p->active || !p->alive) continue;
        for (int t = 0; t < 2; t++) {
            ArcFlag *f = &w->flag[t];
            const float dx = p->b.x - f->x, dz = p->b.z - f->z;
            switch (pc_ctf_touch(t, p->team, f->state, dx * dx + dz * dz, p->b.y - f->y)) {
                case 1: f->state = ARC_FLAG_CARRIED; f->carrier = (int8_t)i; p->b.carrying = 1; p->protect = 0; event(w, ARC_EV_TAKE, i, -1, t); break;
                case 2: flag_home(w, t); event(w, ARC_EV_RETURN, i, -1, t); break;
                default: break;
            }
        }
        const float hx = p->b.x - pc_map_flag(w->map.id, p->team, 0), hy = p->b.y - pc_map_flag(w->map.id, p->team, 1), hz = p->b.z - pc_map_flag(w->map.id, p->team, 2);
        if (pc_ctf_captures(p->b.carrying, w->flag[p->team].state, hx * hx + hz * hz, hy)) {
            p->b.carrying = 0; p->caps++; w->score[p->team]++;
            flag_home(w, !p->team); event(w, ARC_EV_CAPTURE, i, -1, p->team);
        }
    }
}

/* ---- damage ---------------------------------------------------------------------------------------------------------------------- */
static void die(ArcWorld *w, int seat, int by, int what) {
    ArcPlayer *p = &w->p[seat];
    p->alive = 0; p->health = 0; p->deaths++; p->respawn = pc_arw_respawn_ticks();
    if (by >= 0 && by != seat) w->p[by].kills++;
    flag_drop(w, seat);
    event(w, ARC_EV_KILL, by, seat, what);
}
static void shoot(ArcWorld *w, int seat, int rewind) {
    ArcPlayer *p = &w->p[seat];
    const int wpn = p->b.weapon; int hurt_total[ARC_PLAYERS] = { 0 }, head_any[ARC_PLAYERS] = { 0 };
    const float ox = p->b.x, oy = p->b.y + pc_arc_eye(p->b.crouch), oz = p->b.z;
    p->shots++; p->protect = 0;
    rewind = pc_arw_rewind_ticks(rewind);
    for (int k = 0; k < pc_arw_pellets(wpn); k++) {
        float dx, dy, dz, sp = pc_arw_spread(wpn);
        arc_forward(p->b.yaw, p->b.pitch, &dx, &dy, &dz);
        if (sp > 0) {
            dx += rnd1(w) * sp; dy += rnd1(w) * sp; dz += rnd1(w) * sp;
            float l = 1.0f / sqrtf(dx * dx + dy * dy + dz * dz); dx *= l; dy *= l; dz *= l;
        }
        float reach = arc_ray(&w->map, ox, oy, oz, dx, dy, dz, pc_arw_range(wpn)); int who = -1, head = 0;
        for (int i = 0; i < ARC_PLAYERS; i++) {
            const ArcPlayer *q = &w->p[i];
            if (i == seat || !q->active || !q->alive) continue;
            float x = q->b.x, y = q->b.y, z = q->b.z; int cr = q->b.crouch;
            if (rewind > 0) {
                uint32_t at = (w->tick - (uint32_t)rewind) % ARC_HISTORY;
                if (w->was[at][i].alive) { x = w->was[at][i].x; y = w->was[at][i].y; z = w->was[at][i].z; cr = w->was[at][i].crouch; }
            }
            for (int ball = 0; ball < 2; ball++) {   /* the head first: it wins when both are hit */
                const float rad = ball ? pc_arw_body_radius() : pc_arw_head_radius();
                const float vx = x - ox, vy = y + (ball ? pc_arw_body_y(cr) : pc_arw_head_y(cr)) - oy, vz = z - oz;
                const float t = vx * dx + vy * dy + vz * dz;
                const float off = vx * vx + vy * vy + vz * vz - t * t;
                if (t <= 0 || off > rad * rad) continue;
                const float at = t - sqrtf(rad * rad - off);
                if (at < reach) { reach = at; who = i; head = !ball; }
                break;
            }
        }
        if (who < 0) continue;
        ArcPlayer *q = &w->p[who];
        const int hurt = pc_arw_hurt(pc_arw_damage(wpn), head, q->shield - hurt_total[who], q->protect, q->team == p->team);
        hurt_total[who] += hurt; head_any[who] |= head && hurt > pc_arw_damage(wpn);
    }
    for (int i = 0; i < ARC_PLAYERS; i++) {
        if (hurt_total[i] <= 0) continue;
        ArcPlayer *q = &w->p[i];
        q->health = pc_arw_health_after(q->health, q->shield, hurt_total[i]); q->shield = pc_arw_shield_after(q->shield, hurt_total[i]);
        q->shield_delay = pc_arw_shield_delay(); q->last_hurt_by = seat; q->hurt++; p->hits++;
        q->hurt_from_yaw = atan2f(q->b.x - p->b.x, q->b.z - p->b.z) / RAD;   /* the yaw that looks at the shooter */
        if (q->health <= 0) die(w, i, seat, wpn | (head_any[i] ? 128 : 0));
    }
}

/* ---- the world --------------------------------------------------------------------------------------------------------------------- */
void arc_world_init(ArcWorld *w, int first_map, uint32_t seed) {
    memset(w, 0, sizeof *w);
    w->rng = seed ? seed : 1;
    start_match(w, first_map);
}
void arc_world_free(ArcWorld *w) { arc_nav_free(w); }
int arc_people(const ArcWorld *w) { int n = 0; for (int i = 0; i < ARC_PLAYERS; i++) n += w->p[i].active && !w->p[i].bot; return n; }
static int people_on(const ArcWorld *w, int team) { int n = 0; for (int i = 0; i < ARC_PLAYERS; i++) n += w->p[i].active && !w->p[i].bot && w->p[i].team == team; return n; }

static void take_seat(ArcWorld *w, int s, int team, int bot, const char *name) {
    ArcPlayer *p = &w->p[s];
    memset(p, 0, sizeof *p);
    p->active = 1; p->bot = (uint8_t)bot; p->team = (uint8_t)team; p->b.weapon = 2;
    snprintf(p->name, sizeof p->name, "%s", name);
    spawn(w, s);
}
static void leave_seat(ArcWorld *w, int s) { flag_drop(w, s); w->p[s].active = 0; w->p[s].alive = 0; }

/* Bots come and go so that both sides are what the rule says. */
static void fill_with_bots(ArcWorld *w) {
    static const char *const names[ARC_PLAYERS] = { "CREASE", "FOLD", "TEAR", "PULP", "DECKLE", "VELLUM", "STAPLE", "ORIGAMI", "BLOTTER", "CRUMPLE", "REAM", "FOLIO", "SCRAP", "TISSUE", "CARDBOARD", "KRAFT" };
    for (int t = 0; t < 2; t++) {
        const int want = pc_ctf_bots_for_team(people_on(w, t), people_on(w, !t));
        int have = 0;
        for (int i = 0; i < ARC_PLAYERS; i++) have += w->p[i].active && w->p[i].bot && w->p[i].team == t;
        for (int i = ARC_PLAYERS - 1; i >= 0 && have > want; i--) if (w->p[i].active && w->p[i].bot && w->p[i].team == t && !w->p[i].b.carrying) { leave_seat(w, i); have--; }
        for (int i = ARC_PLAYERS - 1; i >= 0 && have < want; i--) if (!w->p[i].active) { take_seat(w, i, t, 1, names[i]); have++; }
    }
}
int arc_join(ArcWorld *w, const char *name) {
    int s = -1;
    const int team = pc_ctf_team_for_join(people_on(w, 0), people_on(w, 1), w->score[0], w->score[1]);
    for (int i = 0; i < ARC_PLAYERS && s < 0; i++) if (!w->p[i].active) s = i;
    for (int i = 0; i < ARC_PLAYERS && s < 0; i++) if (w->p[i].bot) { leave_seat(w, i); s = i; }
    if (s < 0) return -1;
    take_seat(w, s, team, 0, name);
    fill_with_bots(w);
    event(w, ARC_EV_JOIN, s, -1, team);
    return s;
}
void arc_leave(ArcWorld *w, int s) {
    if (s < 0 || s >= ARC_PLAYERS || !w->p[s].active) return;
    event(w, ARC_EV_LEAVE, s, -1, w->p[s].team);
    leave_seat(w, s); fill_with_bots(w);
}
void arc_player_cmd(ArcWorld *w, int s, const ArcCmd *c, int rewind) {
    ArcPlayer *p = &w->p[s];
    if (!p->active || !p->alive) { p->b.yaw = c->yaw; p->b.pitch = c->pitch; return; }
    ArcCmd still;
    if (w->phase == ARC_BREAK) { still = *c; still.fwd = still.strafe = 0; still.buttons = 0; c = &still; }
    if (arc_body_step(&w->map, &p->b, c)) shoot(w, s, rewind);
    if (p->b.y < pc_arc_fall_y()) die(w, s, p->last_hurt_by, 0);
}
void arc_world_step(ArcWorld *w) {
    w->tick++;
    fill_with_bots(w);
    if (w->phase == ARC_PLAY) {
        arc_bots_think(w);
        for (int i = 0; i < ARC_PLAYERS; i++) if (w->p[i].active && w->p[i].bot && w->p[i].alive) arc_player_cmd(w, i, &w->p[i].cmd, 0);
        flags_step(w);
    }
    for (int i = 0; i < ARC_PLAYERS; i++) {
        ArcPlayer *p = &w->p[i];
        if (!p->active) continue;
        if (!p->alive) { if (w->phase == ARC_PLAY && --p->respawn <= 0) spawn(w, i); continue; }
        if (p->protect > 0) p->protect--;
        if (p->shield_delay > 0) p->shield_delay--;
        p->shield = pc_arw_shield_next(p->shield, p->shield_delay);
    }
    for (int i = 0; i < ARC_PLAYERS; i++) {
        const ArcPlayer *p = &w->p[i]; const uint32_t at = w->tick % ARC_HISTORY;
        w->was[at][i].x = p->b.x; w->was[at][i].y = p->b.y; w->was[at][i].z = p->b.z; w->was[at][i].alive = p->active && p->alive; w->was[at][i].crouch = p->b.crouch;
    }
    w->ticks_left--;
    if (w->phase == ARC_PLAY) {
        const int r = pc_ctf_result(w->score[0], w->score[1], w->ticks_left);
        if (r >= 0) { w->phase = ARC_BREAK; w->winner = r; w->ticks_left = pc_ctf_break_ticks(); event(w, ARC_EV_OVER, -1, -1, r); }
    } else if (w->ticks_left <= 0) start_match(w, pc_ctf_next_map(w->map.id));
}
