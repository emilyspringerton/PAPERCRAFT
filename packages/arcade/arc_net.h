/* arc_net.h -- ARCADE on the wire. CONNECT, WELCOME and REJECT are the sandbox's (papercraft_protocol.h); WELCOME's level_id says
 * PC_LEVEL_ARCADE and its client_id is the seat. Everything here fits in one packet that no network cuts up (< 600 bytes).
 *
 * client -> server, 31 times a second: the last ARC_CMDS ticks of what the player did, so a lost packet costs nothing.
 * server -> client, 21 times a second: the whole of what can be seen, never a difference, so again a lost one costs nothing.
 * Numbers are little-endian, as everywhere in this repo. */
#ifndef ARC_NET_H
#define ARC_NET_H
#include "../common/papercraft_protocol.h"
#include "../common/papercraft_world.h"
#include "arc_sim.h"

#define PC_PACKET_ARC_CMD   30
#define PC_PACKET_ARC_SNAP  31
#define PC_PACKET_ARC_NAMES 32
#define PC_PACKET_ARC_LEAVE 33      /* client -> server: goodbye */
#define ARC_CMDS 8
#define ARC_SNAP_EVERY 3
#define ARC_WIRE_EVENTS 6
#define ARC_POS 32.0f               /* a unit is this many steps on the wire; no map is wider than +-1000 */

typedef struct { uint16_t yaw; int16_t pitch; int8_t fwd, strafe; uint8_t buttons, weapon; } ArcWireCmd;
typedef struct { PcHeader hdr; uint32_t view_tick; uint32_t n; ArcWireCmd cmd[ARC_CMDS]; } ArcCmdPacket;   /* hdr.sequence: the number of the last one; cmd[n-1] is it */

enum { ARC_P_ALIVE = 1, ARC_P_CROUCH = 2, ARC_P_CARRYING = 4, ARC_P_BOT = 8, ARC_P_BLUE = 16, ARC_P_SAFE = 32, ARC_P_GROUND = 64 };
typedef struct { int16_t x, y, z; uint16_t yaw; int8_t pitch; uint8_t flags, weapon, health, shots, shield; } ArcWirePlayer;
typedef struct { int16_t x, y, z; uint8_t state; int8_t carrier; uint16_t ticks; } ArcWireFlag;
typedef struct {
    PcHeader hdr;                   /* sequence: the last command of yours that is in here */
    uint32_t tick;
    uint16_t game_nr, ticks_left;
    uint8_t map, phase; int8_t winner; uint8_t seat;
    uint8_t score[2]; uint16_t present;           /* a bit per seat */
    ArcWireFlag flag[2];
    ArcBody you;                    /* exactly, for the prediction to stand on */
    int16_t health, shield, respawn, hurt_from_yaw; uint8_t hits, hurt; uint16_t ev_next;
    ArcEvent ev[ARC_WIRE_EVENTS];   /* the last ones, ev[0] the oldest */
    ArcWirePlayer p[ARC_PLAYERS];   /* only as many as there are, in seat order */
} ArcSnapPacket;
typedef struct { PcHeader hdr; char name[ARC_PLAYERS][ARC_NAME]; uint8_t kills[ARC_PLAYERS], deaths[ARC_PLAYERS], caps[ARC_PLAYERS]; } ArcNamesPacket;

static inline ArcWireCmd arc_cmd_pack(const ArcCmd *c) {
    ArcWireCmd w; w.yaw = (uint16_t)(int32_t)(c->yaw * (65536.0f / 360.0f)); w.pitch = (int16_t)(c->pitch * 256.0f);
    w.fwd = c->fwd; w.strafe = c->strafe; w.buttons = c->buttons; w.weapon = c->weapon; return w;
}
static inline ArcCmd arc_cmd_unpack(const ArcWireCmd *w) {
    ArcCmd c; c.yaw = (float)(int16_t)w->yaw * (360.0f / 65536.0f); c.pitch = (float)w->pitch / 256.0f;
    c.fwd = w->fwd < -127 ? -127 : w->fwd; c.strafe = w->strafe < -127 ? -127 : w->strafe; c.buttons = w->buttons; c.weapon = w->weapon; return c;
}
#endif
