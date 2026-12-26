/* arcade_server.h -- the server when its level is ARCADE: its own loop and its own packets (packages/arcade/arc_net.h) on the socket,
 * tickets and LAN rules main.c already has. */
#ifndef ARCADE_SERVER_H
#define ARCADE_SERVER_H
#include <signal.h>
#include "../../../packages/common/pc_net.h"
#include "../../../packages/common/papercraft_lan.h"
typedef struct {
    int sock, first_map;
    volatile sig_atomic_t *stop;
    int (*may_send)(const struct sockaddr_in *from);                               /* is this address one we talk to at all */
    int (*ticket_ok)(const unsigned char *ticket, unsigned char out_player_id[16]);
    int (*lan_info)(PcLanInfoPacket *out);                                          /* name, game id; 0 = this is not a LAN game */
} ArcadeServer;
int arcade_server_run(const ArcadeServer *sv);
#endif
