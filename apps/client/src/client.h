/* client.h -- what the client's parts know about each other. */
#ifndef PC_CLIENT_H
#define PC_CLIENT_H
#include <SDL2/SDL.h>
#include "../../../packages/common/papercraft_protocol.h"
#include "../../../packages/common/papercraft_lan.h"

typedef struct {
    const char *worldapi_host; int worldapi_port;
    char server_host[128]; int server_port;
    const char *iduna_host; int iduna_port;
    const char *email, *password;
    int lan;                       /* no IDUNA: we write our own ticket (papercraft_lan.h) */
    unsigned char guest_id[16];
    char name[PC_NAME_MAX];
    int start_level;
    int argc; char **argv;
} PcCfg;

/* menu.c */
enum { PC_MENU_QUIT, PC_MENU_HOST, PC_MENU_JOIN, PC_MENU_ONLINE };
int pc_menu(SDL_Window *win, PcCfg *cfg, const char *notice);   /* HOST and JOIN: cfg says which level, or which game */

/* arcade.c: 1 = the window was closed; notice says what went wrong, if something did */
int pc_run_arcade(SDL_Window *win, const PcCfg *cfg, const unsigned char ticket[PC_TICKET_TOTAL_LEN], char *notice, size_t notice_len);

/* lan.c */
typedef struct { char ip[16]; int port; PcLanInfoPacket info; unsigned int seen_ms; } PcLanGame;
#define PC_LAN_GAMES_MAX 8
void pc_lan_scan_open(void);
void pc_lan_scan_step(void);               /* once a frame: asks again now and then, takes the answers */
int  pc_lan_scan_games(PcLanGame out[PC_LAN_GAMES_MAX]);
void pc_lan_scan_close(void);
int  pc_lan_ask(PcCfg *cfg);               /* what does the game at cfg->server_host play? sets start_level; 0 = nobody answers */
int  pc_lan_host_start(PcCfg *cfg);        /* our own server, on a thread; 1 = up, and cfg points at it */
void pc_lan_host_stop(void);
void pc_lan_my_address(char out[16]);      /* "" when there is no network */
void pc_guest_load(PcCfg *cfg);            /* who we are without an account: kept in guest.dat */
#endif
