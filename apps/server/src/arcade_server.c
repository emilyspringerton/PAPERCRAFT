/* arcade_server.c -- see arcade_server.h. */
#include "arcade_server.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "../../../packages/arcade/arc_net.h"
#include "../../../packages/arcade/arc_rules.h"

#define QUEUE 16                /* commands that wait for their tick */
#define SILENT_MS 10000

typedef struct {
    int in, seat; unsigned char id[16];
    struct sockaddr_in at; socklen_t at_len; unsigned heard_ms;
    ArcWireCmd queue[QUEUE]; uint32_t got, done;   /* the numbers of the last command that came and the last one carried out */
    uint32_t view_tick; int hungry;
} Guest;

static ArcWorld g_w;
static Guest g_guest[ARC_PLAYERS];

static Guest *by_address(const struct sockaddr_in *a) {
    for (int i = 0; i < ARC_PLAYERS; i++) if (g_guest[i].in && g_guest[i].at.sin_addr.s_addr == a->sin_addr.s_addr && g_guest[i].at.sin_port == a->sin_port) return &g_guest[i];
    return NULL;
}
static void refuse(const ArcadeServer *sv, const struct sockaddr_in *a, socklen_t al, const char *why) {
    PcRejectPacket r; memset(&r, 0, sizeof r); r.hdr.type = PC_PACKET_REJECT; snprintf(r.reason, sizeof r.reason, "%s", why);
    pc_sendto(sv->sock, &r, sizeof r, a, al);
}
static void on_connect(const ArcadeServer *sv, const unsigned char *buf, long n, const struct sockaddr_in *a, socklen_t al, unsigned now) {
    PcConnectPacket cp; unsigned char id[16]; char name[PC_NAME_MAX + 1] = "";
    if ((size_t)n < sizeof cp) return;
    memcpy(&cp, buf, sizeof cp);
    if (!sv->ticket_ok(cp.ticket, id)) { refuse(sv, a, al, "BAD OR EXPIRED TICKET"); return; }
    Guest *g = NULL;
    for (int i = 0; i < ARC_PLAYERS; i++) if (g_guest[i].in && memcmp(g_guest[i].id, id, 16) == 0) g = &g_guest[i];   /* the same person again: the same seat */
    if (!g) {
        if ((size_t)n > sizeof cp + 1) { size_t k = (size_t)n - sizeof cp - 1; memcpy(name, buf + sizeof cp + 1, k < PC_NAME_MAX ? k : PC_NAME_MAX); }
        int k = 0; for (const char *c = name; *c; c++) { char ch = *c >= 'a' && *c <= 'z' ? (char)(*c - 32) : *c; if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == ' ') name[k++] = ch; }
        name[k] = 0; if (!k) snprintf(name, sizeof name, "PLAYER");
        for (int i = 0; i < ARC_PLAYERS && !g; i++) if (!g_guest[i].in) g = &g_guest[i];
        const int seat = g ? arc_join(&g_w, name) : -1;
        if (seat < 0) { refuse(sv, a, al, "THE GAME IS FULL"); return; }
        memset(g, 0, sizeof *g); g->in = 1; g->seat = seat; memcpy(g->id, id, 16);
        printf("[arcade] %s joined, seat %d, %s\n", name, seat, g_w.p[seat].team ? "blue" : "red");
    } else if (g->at.sin_port != a->sin_port || g->at.sin_addr.s_addr != a->sin_addr.s_addr) g->got = g->done = 0;   /* a new program: it counts from one */
    g->at = *a; g->at_len = al; g->heard_ms = now;
    PcWelcomePacket w; memset(&w, 0, sizeof w); w.hdr.type = PC_PACKET_WELCOME; w.hdr.client_id = w.client_id = (unsigned char)g->seat; w.level_id = PC_LEVEL_ARCADE;
    pc_sendto(sv->sock, &w, sizeof w, a, al);
}
static void on_cmds(Guest *g, const unsigned char *buf, long n, unsigned now) {
    ArcCmdPacket p;
    if ((size_t)n < sizeof p) return;
    memcpy(&p, buf, sizeof p);
    if (p.n > ARC_CMDS || p.n == 0 || p.hdr.sequence < p.n) return;
    g->heard_ms = now; g->view_tick = p.view_tick;
    if ((int32_t)(p.hdr.sequence - g->got) <= 0) return;
    if (p.hdr.sequence - g->got > QUEUE) g->got = g->done = p.hdr.sequence - p.n;                  /* a hole nothing will fill */
    for (uint32_t i = 0; i < p.n; i++) { const uint32_t q = p.hdr.sequence - p.n + 1 + i; if ((int32_t)(q - g->got) > 0) g->queue[q % QUEUE] = p.cmd[i]; }
    /* more than the last packet can mend was lost: what is missing is done as the oldest we have */
    for (uint32_t q = g->got + 1; (int32_t)(q - (p.hdr.sequence - p.n)) <= 0; q++) g->queue[q % QUEUE] = p.cmd[0];
    g->got = p.hdr.sequence;
    if (g->got - g->done > QUEUE - 2) g->done = g->got - (QUEUE - 2);
}
/* One command a tick; two when they pile up, so that nobody runs faster than time and nobody falls behind it. */
static void play(Guest *g) {
    int waiting = (int)(g->got - g->done), k = waiting > 4 ? 2 : waiting > 0 ? 1 : 0;
    if (k == 0) {
        if (++g->hungry > 12) { ArcCmd c; memset(&c, 0, sizeof c); c.yaw = g_w.p[g->seat].b.yaw; c.pitch = g_w.p[g->seat].b.pitch; c.weapon = g_w.p[g->seat].b.weapon; arc_player_cmd(&g_w, g->seat, &c, 0); }
        return;
    }
    g->hungry = 0;
    for (; k > 0; k--) { const ArcCmd c = arc_cmd_unpack(&g->queue[++g->done % QUEUE]); arc_player_cmd(&g_w, g->seat, &c, (int)(g_w.tick - g->view_tick)); }
}
static int16_t pos(float v) { v *= ARC_POS; return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
static void send_snaps(const ArcadeServer *sv) {
    static ArcSnapPacket s; int n = 0;
    memset(&s, 0, sizeof s);
    s.hdr.type = PC_PACKET_ARC_SNAP; s.tick = g_w.tick; s.game_nr = (uint16_t)g_w.game_nr; s.ticks_left = (uint16_t)(g_w.ticks_left > 0 ? g_w.ticks_left : 0);
    s.map = (uint8_t)g_w.map.id; s.phase = (uint8_t)g_w.phase; s.winner = (int8_t)g_w.winner; s.score[0] = (uint8_t)g_w.score[0]; s.score[1] = (uint8_t)g_w.score[1];
    for (int t = 0; t < 2; t++) { const ArcFlag *f = &g_w.flag[t]; s.flag[t].x = pos(f->x); s.flag[t].y = pos(f->y); s.flag[t].z = pos(f->z); s.flag[t].state = f->state; s.flag[t].carrier = f->carrier; s.flag[t].ticks = (uint16_t)f->ticks; }
    s.ev_next = g_w.ev_next; for (int i = 0; i < ARC_WIRE_EVENTS; i++) s.ev[i] = g_w.ev[(uint16_t)(g_w.ev_next - ARC_WIRE_EVENTS + i) % ARC_EVENTS];
    for (int i = 0; i < ARC_PLAYERS; i++) {
        const ArcPlayer *p = &g_w.p[i]; ArcCmd aim; memset(&aim, 0, sizeof aim); aim.yaw = p->b.yaw;
        if (!p->active) continue;
        ArcWirePlayer *w = &s.p[n++]; s.present |= (uint16_t)(1u << i);
        w->x = pos(p->b.x); w->y = pos(p->b.y); w->z = pos(p->b.z); w->yaw = arc_cmd_pack(&aim).yaw; w->pitch = (int8_t)p->b.pitch;
        w->flags = (uint8_t)((p->alive ? ARC_P_ALIVE : 0) | (p->b.crouch ? ARC_P_CROUCH : 0) | (p->b.carrying ? ARC_P_CARRYING : 0) | (p->bot ? ARC_P_BOT : 0) | (p->team ? ARC_P_BLUE : 0) | (p->protect > 0 ? ARC_P_SAFE : 0) | (p->b.ground ? ARC_P_GROUND : 0));
        w->weapon = p->b.weapon; w->health = (uint8_t)p->health; w->shield = (uint8_t)p->shield; w->shots = p->shots;
    }
    const size_t len = sizeof s - sizeof s.p + (size_t)n * sizeof s.p[0];
    for (int i = 0; i < ARC_PLAYERS; i++) {
        Guest *g = &g_guest[i]; const ArcPlayer *p;
        if (!g->in) continue;
        p = &g_w.p[g->seat];
        s.hdr.sequence = g->done; s.seat = (uint8_t)g->seat; s.you = p->b; s.health = (int16_t)p->health; s.shield = (int16_t)p->shield; s.respawn = (int16_t)p->respawn;
        s.hurt_from_yaw = (int16_t)p->hurt_from_yaw; s.hits = p->hits; s.hurt = p->hurt;
        pc_sendto(sv->sock, &s, len, &g->at, g->at_len);
    }
}
static void send_names(const ArcadeServer *sv) {
    ArcNamesPacket m; memset(&m, 0, sizeof m); m.hdr.type = PC_PACKET_ARC_NAMES;
    for (int i = 0; i < ARC_PLAYERS; i++) { const ArcPlayer *p = &g_w.p[i]; if (!p->active) continue; memcpy(m.name[i], p->name, ARC_NAME); m.kills[i] = (uint8_t)(p->kills > 255 ? 255 : p->kills); m.deaths[i] = (uint8_t)(p->deaths > 255 ? 255 : p->deaths); m.caps[i] = (uint8_t)p->caps; }
    for (int i = 0; i < ARC_PLAYERS; i++) if (g_guest[i].in) pc_sendto(sv->sock, &m, sizeof m, &g_guest[i].at, g_guest[i].at_len);
}
static void goodbye(Guest *g, const char *how) { printf("[arcade] %s %s\n", g_w.p[g->seat].name, how); arc_leave(&g_w, g->seat); g->in = 0; }

int arcade_server_run(const ArcadeServer *sv) {
    memset(g_guest, 0, sizeof g_guest);
    arc_world_init(&g_w, sv->first_map % pc_ctf_map_count(), (uint32_t)time(NULL) ^ pc_clock_ms());
    printf("[arcade] capture the flag on %s, then %s; %d to win\n", arc_map_name(g_w.map.id), arc_map_name(pc_ctf_next_map(g_w.map.id)), pc_ctf_score_limit());
    unsigned next = pc_clock_ms(); const unsigned tick_ms = (unsigned)pc_arc_tick_ms(); uint16_t ev = g_w.ev_next;
    while (!*sv->stop) {
        unsigned char buf[600]; struct sockaddr_in from; socklen_t fl = sizeof from; long n; const unsigned now = pc_clock_ms();
        for (int k = 0; k < 256 && (n = (long)pc_recvfrom(sv->sock, buf, sizeof buf, &from, &fl)) >= (long)sizeof(PcHeader); k++, fl = sizeof from) {
            PcHeader h; memcpy(&h, buf, sizeof h);
            if (!sv->may_send(&from)) continue;
            Guest *g = by_address(&from);
            if (h.type == PC_PACKET_CONNECT) on_connect(sv, buf, n, &from, fl, now);
            else if (h.type == PC_PACKET_ARC_CMD && g) on_cmds(g, buf, n, now);
            else if (h.type == PC_PACKET_ARC_LEAVE && g) goodbye(g, "left");
            else if (h.type == PC_PACKET_LAN_QUERY) {
                PcLanInfoPacket in; memset(&in, 0, sizeof in);
                if (!sv->lan_info(&in)) continue;
                in.hdr.type = PC_PACKET_LAN_INFO; in.hdr.sequence = h.sequence; in.version = PC_LAN_VERSION; in.level_id = PC_LEVEL_ARCADE;
                in.players = (unsigned char)arc_people(&g_w); in.players_max = ARC_PLAYERS; in.map = (unsigned char)g_w.map.id; in.score[0] = (unsigned char)g_w.score[0]; in.score[1] = (unsigned char)g_w.score[1];
                for (int i = 0; i < ARC_PLAYERS; i++) in.bots += g_w.p[i].active && g_w.p[i].bot;
                pc_sendto(sv->sock, &in, sizeof in, &from, fl);
            }
        }
        if ((int)(now - next) < 0) { pc_nap_ms(1); continue; }
        if (now - next > 250) next = now;                       /* the machine slept: do not run after the time that is gone */
        next += tick_ms;
        for (int i = 0; i < ARC_PLAYERS; i++) if (g_guest[i].in) { if (now - g_guest[i].heard_ms > SILENT_MS) goodbye(&g_guest[i], "went silent"); else play(&g_guest[i]); }
        arc_world_step(&g_w);
        for (; ev != g_w.ev_next; ev++) {
            const ArcEvent *e = &g_w.ev[ev % ARC_EVENTS];
            if (e->type == ARC_EV_OVER) printf("[arcade] %s: red %d, blue %d\n", arc_map_name(g_w.map.id), g_w.score[0], g_w.score[1]);
            if (e->type == ARC_EV_MATCH) printf("[arcade] next map: %s\n", arc_map_name(e->what));
        }
        if (g_w.tick % ARC_SNAP_EVERY == 0) send_snaps(sv);
        if (g_w.tick % 48 == 1) send_names(sv);
    }
    arc_world_free(&g_w);
    return 0;
}
