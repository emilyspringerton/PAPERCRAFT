/* arc_client.c -- see arc_client.h. */
#include "../common/pc_net.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arc_client.h"
#include "arc_rules.h"

static struct sockaddr_in to(const ArcClient *c) {
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_addr.s_addr = c->to_ip; a.sin_port = (unsigned short)c->to_port_n; return a;
}
static int lost(const ArcClient *c) { return c->drop_percent && rand() % 100 < c->drop_percent; }
static void send_to(ArcClient *c, const void *p, size_t n) { struct sockaddr_in a = to(c); if (!lost(c)) pc_sendto(c->sock, p, n, &a, sizeof a); }

int arc_client_open(ArcClient *c, unsigned ip, int port, const unsigned char *connect, int len) {
    memset(c, 0, sizeof *c);
    c->sock = (int)socket(AF_INET, SOCK_DGRAM, 0);
    if (c->sock < 0 || len > (int)sizeof c->connect) return 0;
    pc_net_nonblock(c->sock);
    c->to_ip = ip; c->to_port_n = htons((unsigned short)port); memcpy(c->connect, connect, (size_t)len); c->connect_len = len;
    c->start_ms = c->heard_ms = pc_clock_ms(); c->map.id = -1; c->seat = -1;
    return 1;
}
void arc_client_close(ArcClient *c) {
    if (c->sock < 0) return;
    PcHeader bye; memset(&bye, 0, sizeof bye); bye.type = PC_PACKET_ARC_LEAVE;
    if (c->state == ARC_CL_IN) for (int i = 0; i < 3; i++) send_to(c, &bye, sizeof bye);
    pc_net_close(c->sock); c->sock = -1;
}
const ArcSnapPacket *arc_client_now(const ArcClient *c) { return c->snaps ? &c->snap[c->newest / ARC_SNAP_EVERY % ARC_SNAPS] : NULL; }

/* The server's word on us, plus everything we did since that it has not heard yet. */
static void put_right(ArcClient *c, const ArcSnapPacket *s, int new_life) {
    ArcBody b = s->you;
    if (c->seq - s->hdr.sequence < ARC_CMD_RING - 8 && s->phase == ARC_PLAY && s->health > 0)
        for (uint32_t q = s->hdr.sequence + 1; q <= c->seq; q++) { ArcCmd k = arc_cmd_unpack(&c->cmd[q % ARC_CMD_RING]); arc_body_step(&c->map, &b, &k); }
    const float ex = c->me.x - b.x, ey = c->me.y - b.y, ez = c->me.z - b.z, e = sqrtf(ex * ex + ey * ey + ez * ez);
    if (new_life || e > 12.0f) { c->off_x = c->off_y = c->off_z = 0; c->me_before = b; }
    else if (e > 0.002f) {
        c->off_x += ex; c->off_y += ey; c->off_z += ez; if (e > c->worst_fix) c->worst_fix = e;
        c->me_before.x -= ex; c->me_before.y -= ey; c->me_before.z -= ez;
    }
    c->me = b;
}
static void take_snap(ArcClient *c, const ArcSnapPacket *s, unsigned now) {
    if (c->snaps && (int32_t)(s->tick - c->newest) <= 0) return;                /* late: a newer one is here already */
    const ArcSnapPacket *old = arc_client_now(c);
    const int new_map = !old || old->game_nr != s->game_nr || c->map.id != s->map;
    const int new_life = new_map || (old->health <= 0 && s->health > 0);
    if (new_map) { arc_map_load(&c->map, s->map); c->snaps = 0; }
    if (!old) c->ev_read = s->ev_next;                                          /* what happened before we came is not news */
    c->snap[s->tick / ARC_SNAP_EVERY % ARC_SNAPS] = *s; c->newest = s->tick; if (c->snaps < ARC_SNAPS) c->snaps++;
    const double off = (double)s->tick - (double)now / pc_arc_tick_ms();
    if (!c->clocked || fabs(off - c->clock_off) > 20) { c->clock_off = off; c->clocked = 1; } else c->clock_off += (off - c->clock_off) * (off > c->clock_off ? 0.2 : 0.03);
    if (c->seq - s->hdr.sequence < ARC_CMD_RING && s->hdr.sequence) c->ping_ms = (c->ping_ms * 7 + (now - c->sent_ms[s->hdr.sequence % ARC_CMD_RING])) / 8;
    put_right(c, s, new_life);
}
void arc_client_poll(ArcClient *c, unsigned now) {
    unsigned char buf[1500]; long n;
    while ((n = (long)pc_recvfrom(c->sock, buf, sizeof buf, NULL, NULL)) > 0) {
        if ((size_t)n < sizeof(PcHeader) || lost(c)) continue;
        if (buf[0] == PC_PACKET_WELCOME && (size_t)n >= sizeof(PcWelcomePacket)) { PcWelcomePacket w; memcpy(&w, buf, sizeof w); c->seat = w.client_id; if (c->state == ARC_CL_JOINING) c->state = ARC_CL_IN; c->heard_ms = now; }
        else if (buf[0] == PC_PACKET_REJECT && c->state == ARC_CL_JOINING) {
            PcRejectPacket r; memset(&r, 0, sizeof r); memcpy(&r, buf, (size_t)n < sizeof r ? (size_t)n : sizeof r); r.reason[sizeof r.reason - 1] = 0;
            c->state = ARC_CL_REFUSED; snprintf(c->why, sizeof c->why, "%s", r.reason);
        } else if (buf[0] == PC_PACKET_ARC_SNAP && c->state == ARC_CL_IN) {
            ArcSnapPacket s; memset(&s, 0, sizeof s); memcpy(&s, buf, (size_t)n < sizeof s ? (size_t)n : sizeof s);
            int k = 0; for (int i = 0; i < ARC_PLAYERS; i++) k += s.present >> i & 1;
            if ((size_t)n < sizeof s - sizeof s.p + (size_t)k * sizeof s.p[0] || s.map >= pc_ctf_map_count()) continue;
            /* by seat from here on */
            ArcWirePlayer seat[ARC_PLAYERS]; memset(seat, 0, sizeof seat); k = 0;
            for (int i = 0; i < ARC_PLAYERS; i++) if (s.present >> i & 1) seat[i] = s.p[k++];
            memcpy(s.p, seat, sizeof seat);
            c->heard_ms = now; take_snap(c, &s, now);
        } else if (buf[0] == PC_PACKET_ARC_NAMES && (size_t)n >= sizeof(ArcNamesPacket)) { memcpy(&c->names, buf, sizeof c->names); for (int i = 0; i < ARC_PLAYERS; i++) c->names.name[i][ARC_NAME - 1] = 0; }
    }
    if (c->state == ARC_CL_JOINING && (!c->asked_ms || now - c->asked_ms > 400)) { c->asked_ms = now ? now : 1; send_to(c, c->connect, (size_t)c->connect_len); }
    if (c->state == ARC_CL_IN && now - c->heard_ms > 2000 && now - c->asked_ms > 1000) { c->asked_ms = now; send_to(c, c->connect, (size_t)c->connect_len); }  /* our address may have changed: say who we are again */
    if ((c->state == ARC_CL_JOINING && now - c->start_ms > 8000) || (c->state == ARC_CL_IN && now - c->heard_ms > 12000)) { c->state = ARC_CL_LOST; snprintf(c->why, sizeof c->why, "NO ANSWER FROM THE GAME"); }
}
int arc_client_tick(ArcClient *c, const ArcCmd *cmd, unsigned now) {
    const ArcSnapPacket *s = arc_client_now(c);
    if (c->state != ARC_CL_IN || !s) return 0;
    const uint32_t q = ++c->seq;
    c->cmd[q % ARC_CMD_RING] = arc_cmd_pack(cmd); c->sent_ms[q % ARC_CMD_RING] = now;
    int fired = 0;
    c->me_before = c->me;
    const ArcCmd k = arc_cmd_unpack(&c->cmd[q % ARC_CMD_RING]);          /* what the server will see, not what we meant */
    if (s->phase == ARC_PLAY && s->health > 0) fired = arc_body_step(&c->map, &c->me, &k);
    else { c->me.yaw = k.yaw; c->me.pitch = k.pitch; }
    c->off_x *= 0.86f; c->off_y *= 0.86f; c->off_z *= 0.86f;
    if (q % 2 == 0) {
        ArcCmdPacket p; memset(&p, 0, sizeof p);
        p.hdr.type = PC_PACKET_ARC_CMD; p.hdr.client_id = (unsigned char)c->seat; p.hdr.sequence = q; p.n = q < ARC_CMDS ? q : ARC_CMDS;
        for (uint32_t i = 0; i < p.n; i++) p.cmd[i] = c->cmd[(q - p.n + 1 + i) % ARC_CMD_RING];
        const double at = arc_client_server_tick(c, now) - ARC_BEHIND; p.view_tick = at > 0 ? (uint32_t)at : 0;
        send_to(c, &p, sizeof p);
    }
    return fired;
}
double arc_client_server_tick(const ArcClient *c, double now_ms) { return now_ms / pc_arc_tick_ms() + c->clock_off; }
int arc_client_event(ArcClient *c, ArcEvent *out) {
    const ArcSnapPacket *s = arc_client_now(c);
    if (!s || c->ev_read == s->ev_next) return 0;
    const uint16_t behind = (uint16_t)(s->ev_next - c->ev_read);
    if (behind > ARC_WIRE_EVENTS) c->ev_read = (uint16_t)(s->ev_next - ARC_WIRE_EVENTS);
    *out = s->ev[ARC_WIRE_EVENTS - (uint16_t)(s->ev_next - c->ev_read)]; c->ev_read++;
    return 1;
}
static void pose_of(const ArcWirePlayer *w, ArcPose *o) {
    memset(o, 0, sizeof *o);
    o->x = (float)w->x / ARC_POS; o->y = (float)w->y / ARC_POS; o->z = (float)w->z / ARC_POS; o->yaw = (float)(int16_t)w->yaw * (360.0f / 65536.0f); o->pitch = w->pitch;
    o->alive = w->flags & ARC_P_ALIVE; o->crouch = !!(w->flags & ARC_P_CROUCH); o->carrying = !!(w->flags & ARC_P_CARRYING); o->bot = !!(w->flags & ARC_P_BOT);
    o->team = !!(w->flags & ARC_P_BLUE); o->safe = !!(w->flags & ARC_P_SAFE); o->ground = !!(w->flags & ARC_P_GROUND); o->weapon = w->weapon; o->health = w->health; o->shots = w->shots;
}
int arc_client_pose(const ArcClient *c, int seat, double at, ArcPose *o) {
    const ArcSnapPacket *newest = arc_client_now(c), *a = NULL, *b = NULL;
    if (!newest || seat < 0 || seat >= ARC_PLAYERS || !(newest->present >> seat & 1)) return 0;
    for (int i = 0; i < c->snaps; i++) {                                 /* the two around that moment */
        const uint32_t t = c->newest - (uint32_t)i * ARC_SNAP_EVERY; const ArcSnapPacket *s = &c->snap[t / ARC_SNAP_EVERY % ARC_SNAPS];
        if (s->tick != t || s->game_nr != newest->game_nr || !(s->present >> seat & 1)) continue;
        if ((double)t > at) b = s; else { a = s; break; }
    }
    if (!a) a = b ? b : newest;
    if (!b) b = a;
    pose_of(&a->p[seat], o);
    if (a == b) return 1;
    ArcPose q; pose_of(&b->p[seat], &q);
    const float dt = (float)(b->tick - a->tick), dx = q.x - o->x, dy = q.y - o->y, dz = q.z - o->z;
    if (!q.alive || !o->alive || dx * dx + dy * dy + dz * dz > 900.0f) { *o = q; return 1; }      /* they died, or came back elsewhere */
    float k = (float)(at - a->tick) / dt; k = k < 0 ? 0 : k > 1 ? 1 : k;
    o->x += dx * k; o->y += dy * k; o->z += dz * k; o->yaw = arc_wrap(o->yaw + arc_wrap(q.yaw - o->yaw) * k); o->pitch += (q.pitch - o->pitch) * k;
    o->speed = sqrtf(dx * dx + dz * dz) / dt;
    o->weapon = q.weapon; o->shots = q.shots; o->health = q.health; o->carrying = q.carrying;
    return 1;
}
