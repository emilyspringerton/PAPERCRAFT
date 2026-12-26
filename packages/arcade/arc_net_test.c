/* arc_net_test: a real server on a thread and three real clients on loopback, one of them on a bad line. They join, play with the bots,
 * are where the server says they are, see each other move, fetch a flag, and leave. Takes about 9 seconds. */
#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../common/pc_net.h"
#include "../common/papercraft_lan.h"
#include "../../apps/server/src/embed.h"
#include "arc_client.h"
#include "arc_rules.h"
static char *g_args[] = { "server", "--lan", "--lan-name", "TEST", "--level", "arcade", "--map", "1", "--port", "7931", NULL };
static void *serve(void *x) { (void)x; papercraft_server_main(10, g_args); return NULL; }
static ArcClient g_c[3];
static void join(ArcClient *c, int who, int bad_ticket) {
    unsigned char pkt[sizeof(PcConnectPacket) + 1 + PC_NAME_MAX]; memset(pkt, 0, sizeof pkt);
    PcConnectPacket cp; memset(&cp, 0, sizeof cp); unsigned char id[16] = { 9, (unsigned char)who }; cp.hdr.type = PC_PACKET_CONNECT; pc_lan_mint_ticket(id, cp.ticket);
    if (bad_ticket) cp.ticket[30] ^= 1;
    memcpy(pkt, &cp, sizeof cp); pkt[sizeof cp] = 0; snprintf((char *)pkt + sizeof cp + 1, PC_NAME_MAX, "tester%d", who);
    assert(arc_client_open(c, htonl(0x7f000001u), 7931, pkt, sizeof pkt));
}
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    pthread_t th; papercraft_server_expect(); pthread_create(&th, NULL, serve, NULL);
    for (int i = 0; i < 300 && papercraft_server_state() == PC_SERVER_STARTING; i++) pc_nap_ms(10);
    assert(papercraft_server_state() == PC_SERVER_UP);
    ArcClient liar; join(&liar, 77, 1);
    for (int i = 0; i < 100 && liar.state == ARC_CL_JOINING; i++) { arc_client_poll(&liar, pc_clock_ms()); pc_nap_ms(5); }
    assert(liar.state == ARC_CL_REFUSED); arc_client_close(&liar);
    join(&g_c[0], 0, 0);
    for (int i = 0; i < 100 && !arc_client_now(&g_c[0]); i++) { arc_client_poll(&g_c[0], pc_clock_ms()); pc_nap_ms(5); }
    join(&g_c[1], 1, 0); join(&g_c[2], 2, 0); g_c[2].drop_percent = 20;
    unsigned next = pc_clock_ms(), t0 = next; int ticks = 0, joins = 0, moved = 0; float far = 0, worst_see = 0;
    while (pc_clock_ms() - t0 < 8000) {
        const unsigned now = pc_clock_ms();
        for (int i = 0; i < 3; i++) { arc_client_poll(&g_c[i], now); ArcEvent e; while (arc_client_event(&g_c[i], &e)) joins += i == 0 && e.type == ARC_EV_JOIN; }
        if ((int)(now - next) < 0) { pc_nap_ms(1); continue; }
        next += (unsigned)pc_arc_tick_ms(); ticks++;
        for (int i = 0; i < 3; i++) {
            ArcCmd c; memset(&c, 0, sizeof c); c.weapon = 2; const ArcSnapPacket *s = arc_client_now(&g_c[i]);
            if (!s) continue;
            const float fx = pc_map_flag(1, !(s->p[g_c[i].seat].flags & ARC_P_BLUE), 0);
            c.yaw = -90.0f * (fx > 0 ? 1 : -1) + (float)((ticks / 60 + i) % 3 - 1) * 35; c.fwd = 127; c.buttons = (uint8_t)((ticks / 25 % 4 == 0 ? ARC_JUMP : 0) | (ticks % 90 < 40 ? ARC_FIRE : 0));
            arc_client_tick(&g_c[i], &c, now);
            if (s->health > 0) { const float d = fabsf(s->you.x - pc_map_spawn(1, !!(s->p[g_c[i].seat].flags & ARC_P_BLUE), 0, 0)); if (d > far) far = d; }
        }
        /* client 0's view of client 1, against where client 1 says it is */
        ArcPose p; const int s1 = g_c[1].seat;
        if (ticks > 120 && arc_client_pose(&g_c[0], s1, arc_client_server_tick(&g_c[0], now) - ARC_BEHIND, &p) && p.alive && arc_client_now(&g_c[1])->health > 0) {
            const float dx = p.x - g_c[1].me.x, dz = p.z - g_c[1].me.z, d = sqrtf(dx * dx + dz * dz); moved++;
            if (d > worst_see && d < 60) worst_see = d;
        }
    }
    for (int i = 0; i < 3; i++) {
        const ArcSnapPacket *s = arc_client_now(&g_c[i]); assert(g_c[i].state == ARC_CL_IN && s);
        printf("  client %d: seat %d, ping %u ms, worst correction %.3f units%s\n", i, g_c[i].seat, g_c[i].ping_ms, g_c[i].worst_fix, g_c[i].drop_percent ? " (20% lost each way)" : "");
        assert(pc_clock_ms() - g_c[i].heard_ms < 500);
        int people = 0, n = 0; for (int k = 0; k < ARC_PLAYERS; k++) if (s->present >> k & 1) { n++; people += !(s->p[k].flags & ARC_P_BOT); }
        assert(people == 3 && n == 8);
    }
    assert(strcmp(g_c[0].names.name[g_c[1].seat], "TESTER1") == 0);
    printf("  got %.0f units from home, %d joins seen, the other one is drawn at most %.1f units behind; snapshot %zu bytes at most\n", far, joins, worst_see, sizeof(ArcSnapPacket));
    assert(far > 150 && moved > 100 && joins == 2 && worst_see < 25 && sizeof(ArcSnapPacket) < 600);
    assert(g_c[0].worst_fix < 0.05f && g_c[1].worst_fix < 0.05f);    /* on a good line the prediction is the truth */
    arc_client_close(&g_c[1]); arc_client_close(&g_c[2]);
    for (int i = 0; i < 60; i++) { arc_client_poll(&g_c[0], pc_clock_ms()); pc_nap_ms(5); }
    { const ArcSnapPacket *s = arc_client_now(&g_c[0]); int people = 0; for (int k = 0; k < ARC_PLAYERS; k++) people += (s->present >> k & 1) && !(s->p[k].flags & ARC_P_BOT); assert(people == 1);
      int leaves = 0; ArcEvent e; while (arc_client_event(&g_c[0], &e)) leaves += e.type == ARC_EV_LEAVE; assert(leaves == 2); }
    arc_client_close(&g_c[0]); papercraft_server_stop(); pthread_join(th, NULL);
    assert(papercraft_server_state() == PC_SERVER_DOWN);
    printf("arc_net_test: OK\n");
    return 0;
}
