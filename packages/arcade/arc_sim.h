/* arc_sim.h -- ARCADE's world: CTF on a rotation of maps, sixteen seats, bots in the empty ones. No sockets and no GL in here: the
 * server steps a whole ArcWorld, a client steps only its own ArcBody (arc_body_step) to predict it, a test does either. What happens
 * is decided in PARENA (arc_rules.h). */
#ifndef ARC_SIM_H
#define ARC_SIM_H
#include <stdint.h>

#define ARC_PLAYERS 16
#define ARC_BOXES_MAX 96
#define ARC_WEAPONS 6            /* pc_arw_count() and the flag in hand */
#define ARC_NAME 16
#define ARC_HISTORY 32           /* ticks of where everybody was, for judging a shot by what the shooter saw */
#define ARC_EVENTS 16

enum { ARC_FWD_MAX = 127 };
enum { ARC_JUMP = 1, ARC_CROUCH = 2, ARC_FIRE = 4, ARC_RELOAD = 8 };
enum { ARC_RED = 0, ARC_BLUE = 1 };
enum { ARC_FLAG_HOME = 0, ARC_FLAG_CARRIED = 1, ARC_FLAG_DROPPED = 2 };
enum { ARC_PLAY = 0, ARC_BREAK = 1 };
enum { ARC_EV_NONE, ARC_EV_KILL, ARC_EV_TAKE, ARC_EV_DROP, ARC_EV_RETURN, ARC_EV_CAPTURE, ARC_EV_MATCH, ARC_EV_OVER, ARC_EV_JOIN, ARC_EV_LEAVE };

typedef struct { float x, y, z, w, h, d; } ArcBox;
typedef struct { int id, n; ArcBox box[ARC_BOXES_MAX]; float min_x, max_x, min_z, max_z; } ArcMap;

/* What a player does for one tick. yaw and pitch in degrees; forward is (sin -yaw, -cos -yaw). */
typedef struct { float yaw, pitch; int8_t fwd, strafe; uint8_t buttons, weapon; } ArcCmd;

/* The part of a player that follows from their own commands alone, so that their own machine can run ahead of the server. */
typedef struct {
    float x, y, z, vx, vy, vz, yaw, pitch;
    uint8_t ground, crouch, weapon, carrying, fire_held;
    uint8_t ammo[ARC_WEAPONS];
    int16_t reload, cooldown;
} ArcBody;

typedef struct {
    uint8_t active, bot, alive, team, weapon_wanted;
    char name[ARC_NAME];
    ArcBody b;
    int health, shield, shield_delay, respawn, protect;
    int kills, deaths, caps;
    uint8_t shots, hits, hurt;   /* counters that only go round: a client sees one change and draws a tracer, a hit marker, a red edge */
    float hurt_from_yaw;
    int last_hurt_by;
    ArcCmd cmd;                  /* a bot's; a person's come from the network */
    /* bots */
    int seen, seen_ticks, strafe_dir, strafe_ticks, stuck_ticks; float err_yaw, err_pitch, last_x, last_z;
} ArcPlayer;

typedef struct { uint8_t state; int8_t carrier; float x, y, z; int ticks; } ArcFlag;
typedef struct { uint8_t type; int8_t a, b; uint8_t what; } ArcEvent;   /* what: a weapon (+128: a head), a team, a map */

typedef struct ArcNav ArcNav;
typedef struct {
    ArcMap map;
    uint32_t tick, rng;
    int game_nr, phase, ticks_left, winner, score[2];
    ArcFlag flag[2];
    ArcPlayer p[ARC_PLAYERS];
    ArcEvent ev[ARC_EVENTS]; uint16_t ev_next;           /* ev[n % ARC_EVENTS] */
    struct { float x, y, z; uint8_t alive, crouch; } was[ARC_HISTORY][ARC_PLAYERS];
    ArcNav *nav;
} ArcWorld;

/* shared with the client */
void  arc_map_load(ArcMap *m, int id);
int   arc_body_step(const ArcMap *m, ArcBody *b, const ArcCmd *c);   /* one tick; 1 = it fired */
void  arc_forward(float yaw, float pitch, float *x, float *y, float *z);
float arc_ray(const ArcMap *m, float ox, float oy, float oz, float dx, float dy, float dz, float max);  /* how far until a wall */
const char *arc_map_name(int id);
const char *arc_weapon_name(int w);
float arc_wrap(float degrees);                            /* to -180..180 */

/* the server */
void  arc_world_init(ArcWorld *w, int first_map, uint32_t seed);
void  arc_world_free(ArcWorld *w);
int   arc_join(ArcWorld *w, const char *name);            /* a person; the seat, or -1 when all sixteen are people */
void  arc_leave(ArcWorld *w, int seat);
void  arc_player_cmd(ArcWorld *w, int seat, const ArcCmd *c, int rewind);   /* one tick of one player */
void  arc_world_step(ArcWorld *w);                        /* one tick of everything else, bots included */
int   arc_people(const ArcWorld *w);

/* arc_bots.c */
void  arc_nav_new_map(ArcWorld *w);
void  arc_nav_free(ArcWorld *w);
void  arc_bots_think(ArcWorld *w);                        /* fills in p[].cmd */
int   arc_nav_distance(ArcWorld *w, float fx, float fz, float tx, float tz);   /* for tests: steps, or -1 = no way */
#endif
