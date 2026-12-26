/* arc_client.h -- a player's end of an ARCADE game, without a window: joins, sends commands, runs ahead of the server with its own
 * body and is put right by it, and knows where everybody else was a tenth of a second ago. apps/client/src/arcade.c draws it. */
#ifndef ARC_CLIENT_H
#define ARC_CLIENT_H
#include "arc_net.h"

#define ARC_SNAPS 32
#define ARC_CMD_RING 128
#define ARC_BEHIND 7.0f              /* ticks: others are drawn this far in the past, between two snapshots */
enum { ARC_CL_JOINING, ARC_CL_IN, ARC_CL_REFUSED, ARC_CL_LOST };

typedef struct { float x, y, z, yaw, pitch; int alive, crouch, carrying, bot, team, safe, ground, weapon, health, shots; float speed; } ArcPose;
typedef struct {
    int sock, state, seat; char why[64];
    unsigned char connect[128]; int connect_len; unsigned to_ip, to_port_n;
    unsigned start_ms, asked_ms, heard_ms;
    ArcMap map;
    ArcSnapPacket snap[ARC_SNAPS]; int snaps; uint32_t newest;      /* snap[tick / ARC_SNAP_EVERY % ARC_SNAPS] */
    ArcNamesPacket names;
    ArcBody me, me_before; float off_x, off_y, off_z;               /* off: what the server's last word moved us by, fading */
    ArcWireCmd cmd[ARC_CMD_RING]; uint32_t seq;
    double clock_off; int clocked;                                  /* server tick - ours */
    uint16_t ev_read; int fired;
    unsigned ping_ms, sent_ms[ARC_CMD_RING]; float worst_fix;       /* worst_fix: for tests */
    int drop_percent;                                               /* for tests: this much of what comes and goes is lost */
} ArcClient;

int  arc_client_open(ArcClient *c, unsigned ip_net_order, int port, const unsigned char *connect, int connect_len);
void arc_client_close(ArcClient *c);
void arc_client_poll(ArcClient *c, unsigned now_ms);               /* takes what came in; joins; notices silence */
int  arc_client_tick(ArcClient *c, const ArcCmd *cmd, unsigned now_ms);   /* every pc_arc_tick_ms(); 1 = we fired */
const ArcSnapPacket *arc_client_now(const ArcClient *c);           /* the newest snapshot, NULL before the first */
int  arc_client_pose(const ArcClient *c, int seat, double now_ticks, ArcPose *out);  /* 0 = nobody there */
int  arc_client_event(ArcClient *c, ArcEvent *out);                /* the next one not seen yet */
double arc_client_server_tick(const ArcClient *c, double now_ms);  /* what the server's clock says now, as far as we know */
#endif
