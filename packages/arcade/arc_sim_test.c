/* arc_sim_test: the maps are fit to play on, the CTF rules do what they say in a real world, prediction equals the server, the maps go
 * round, and bots left alone play whole matches. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "arc_sim.h"
#include "arc_rules.h"
static ArcWorld W;
static ArcEvent last(void) { return W.ev[(W.ev_next - 1) % ARC_EVENTS]; }
static void only_people(void) { for (int i = 0; i < ARC_PLAYERS; i++) if (W.p[i].bot) W.p[i].alive = 0, W.p[i].respawn = 1 << 30; }
static void put(int s, float x, float y, float z) { ArcBody *b = &W.p[s].b; b->x = x; b->y = y; b->z = z; b->vx = b->vy = b->vz = 0; }
static void at_flag(int s, int t) { put(s, pc_map_flag(W.map.id, t, 0), pc_map_flag(W.map.id, t, 1), pc_map_flag(W.map.id, t, 2)); }

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    /* maps: nobody spawns in a wall, everything can be walked to */
    for (int m = 0; m < pc_ctf_map_count(); m++) {
        arc_world_init(&W, m, 7);
        for (int t = 0; t < 2; t++) {
            for (int s = 0; s < pc_map_spawn_count(); s++) {
                const float x = pc_map_spawn(m, t, s, 0), z = pc_map_spawn(m, t, s, 2);
                ArcBody b; memset(&b, 0, sizeof b); b.x = x; b.z = z; b.y = pc_map_spawn(m, t, s, 1);
                ArcCmd c; memset(&c, 0, sizeof c); c.weapon = 2;
                for (int i = 0; i < 20; i++) arc_body_step(&W.map, &b, &c);
                if (fabsf(b.x - x) > 0.01f || fabsf(b.z - z) > 0.01f || !b.ground) { printf("map %d team %d spawn %d is in a wall\n", m, t, s); return 1; }
                for (int f = 0; f < 2; f++) { int d = arc_nav_distance(&W, x, z, pc_map_flag(m, f, 0), pc_map_flag(m, f, 2)); if (d < 0) { printf("map %d: no way from team %d spawn %d to flag %d\n", m, t, s, f); return 1; } }
            }
        }
        arc_world_free(&W);
    }
    /* the rules, by hand */
    arc_world_init(&W, 1, 3);
    int a = arc_join(&W, "A"), b = arc_join(&W, "B");
    assert(a >= 0 && b >= 0 && W.p[a].team != W.p[b].team && arc_people(&W) == 2);
    int teams[2] = { 0, 0 }; for (int i = 0; i < ARC_PLAYERS; i++) if (W.p[i].active) teams[W.p[i].team]++;
    assert(teams[0] == 4 && teams[1] == 4);
    only_people();
    const int ta = W.p[a].team, tb = W.p[b].team;
    at_flag(a, tb); arc_world_step(&W);
    assert(W.flag[tb].state == ARC_FLAG_CARRIED && W.flag[tb].carrier == a && W.p[a].b.carrying && last().type == ARC_EV_TAKE);
    at_flag(b, ta); arc_world_step(&W);                                       /* both are gone: nobody can capture */
    at_flag(a, ta); arc_world_step(&W); assert(W.score[ta] == 0 && W.p[a].b.carrying);
    ArcCmd c; memset(&c, 0, sizeof c); c.weapon = 4; arc_player_cmd(&W, a, &c, 0); assert(W.p[a].b.weapon == pc_arw_flag());   /* no gun with a flag in hand */
    /* a swings the flag at b: 80, 80, 80 = dead, and b's flag falls */
    put(a, -200, 0, -100); put(b, -200, 0, -106); W.p[a].protect = W.p[b].protect = 0; W.p[a].b.cooldown = 0;
    int swings = 0;
    for (int i = 0; i < 200 && W.p[b].alive; i++) { c.yaw = 0; c.buttons = i % 2 ? ARC_FIRE : 0; int sh = W.p[a].shots; arc_player_cmd(&W, a, &c, 0); swings += W.p[a].shots != sh; }
    assert(!W.p[b].alive && swings == 3 && W.p[a].kills == 1 && W.p[b].deaths == 1 && W.flag[ta].state == ARC_FLAG_DROPPED);
    put(a, W.flag[ta].x, W.flag[ta].y, W.flag[ta].z); arc_world_step(&W);     /* touching our own sends it home */
    assert(W.flag[ta].state == ARC_FLAG_HOME);
    at_flag(a, ta); arc_world_step(&W);
    assert(W.score[ta] == 1 && !W.p[a].b.carrying && W.flag[tb].state == ARC_FLAG_HOME && W.p[a].caps == 1 && last().type == ARC_EV_CAPTURE);
    /* one that lies about goes home by itself; a carrier who leaves drops it */
    at_flag(a, tb); arc_world_step(&W); put(a, 0, 11, 100); arc_leave(&W, a); assert(W.flag[tb].state == ARC_FLAG_DROPPED && W.flag[tb].y < 0.1f);
    only_people(); for (int i = 0; i < pc_ctf_drop_ticks() + 1; i++) { only_people(); arc_world_step(&W); }
    assert(W.flag[tb].state == ARC_FLAG_HOME);
    /* friends are not hurt; a wall stops a bullet; a head without a shield counts three times */
    assert(pc_arw_hurt(20, 0, 0, 0, 1) == 0 && pc_arw_hurt(45, 1, 0, 0, 0) == 135 && pc_arw_hurt(45, 1, 10, 0, 0) == 45);
    assert(arc_ray(&W.map, 0, 3, -60, 0, 0, 1, 200) < 60);
    /* three captures end it, and the next map comes up */
    W.score[0] = 3; arc_world_step(&W); assert(W.phase == ARC_BREAK && W.winner == 0);
    for (int i = 0; i <= pc_ctf_break_ticks(); i++) arc_world_step(&W);
    assert(W.phase == ARC_PLAY && W.map.id == 2 && W.score[0] == 0);
    W.ticks_left = 1; W.score[1] = 1; arc_world_step(&W); assert(W.phase == ARC_BREAK && W.winner == 1);
    arc_world_free(&W);
    /* two bodies, the same commands, the same place: what prediction stands on. And nobody falls out of a map. */
    for (int m = 0; m < 3; m++) {
        ArcMap map; arc_map_load(&map, m); ArcBody p, q; memset(&p, 0, sizeof p); p.x = pc_map_spawn(m, 0, 0, 0); p.z = pc_map_spawn(m, 0, 0, 2); q = p;
        uint32_t r = 99;
        for (int i = 0; i < 60000; i++) {
            if (i % 40 == 0) { r = r * 1664525u + 1013904223u; memset(&c, 0, sizeof c); c.yaw = (float)(r >> 8 & 1023) * 0.35f; c.fwd = 127; c.strafe = (int8_t)((r >> 20 & 255) - 128); c.buttons = r >> 28; c.weapon = r >> 5 & 3; }
            arc_body_step(&map, &p, &c); arc_body_step(&map, &q, &c);
            assert(memcmp(&p, &q, sizeof p) == 0);
            if (p.y < -0.01f || !(fabsf(p.x) < 700 && fabsf(p.z) < 700) || p.y > 230) { printf("map %d: out of the world at %f %f %f\n", m, p.x, p.y, p.z); return 1; }
        }
    }
    /* bots by themselves: the whole rotation, with flags taken, brought home and shot down */
    uint32_t since = 0; int matches = argc > 1 ? atoi(argv[1]) : 6, caps = 0, takes = 0, kills = 0, returns = 0, caps_on[3] = { 0 }, seen_maps = 0; uint16_t ev = 0;
    arc_world_init(&W, 0, 12345);
    while (W.game_nr <= matches) {
        arc_world_step(&W);
        for (; ev != W.ev_next; ev++) {
            const ArcEvent e = W.ev[ev % ARC_EVENTS];
            kills += e.type == ARC_EV_KILL; takes += e.type == ARC_EV_TAKE; returns += e.type == ARC_EV_RETURN; caps += e.type == ARC_EV_CAPTURE;
            if (e.type == ARC_EV_CAPTURE) caps_on[W.map.id]++;
            if (e.type == ARC_EV_MATCH) seen_maps |= 1 << e.what;
            if (e.type == ARC_EV_OVER) printf("  match %d on %-8s %d:%d after %3d s\n", W.game_nr, arc_map_name(W.map.id), W.score[0], W.score[1], (int)(W.tick - since) * pc_arc_tick_ms() / 1000);
            if (e.type == ARC_EV_MATCH) since = W.tick;
        }
        for (int i = 0; i < ARC_PLAYERS; i++) if (W.p[i].active && W.p[i].alive) assert(W.p[i].b.y > -1 && fabsf(W.p[i].b.x) < 700);
        for (int t = 0; t < 2; t++) if (W.flag[t].state == ARC_FLAG_CARRIED) assert(W.p[(int)W.flag[t].carrier].b.carrying && W.p[(int)W.flag[t].carrier].team != t);
    }
    printf("  %d matches: %d kills, %d takes, %d returns, %d captures (%d %d %d)\n", matches, kills, takes, returns, caps, caps_on[0], caps_on[1], caps_on[2]);
    assert(seen_maps == 7 && caps_on[0] && caps_on[1] && caps_on[2] && kills > 20 * matches);
    arc_world_free(&W);
    printf("arc_sim_test: OK\n");
    return 0;
}
