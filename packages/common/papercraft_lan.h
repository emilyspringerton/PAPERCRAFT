/* papercraft_lan.h -- a game on the local network: how a client finds one, and the ticket it walks in with when there is no IDUNA.
 *
 * LAN tickets are made by the client itself, with a key that is printed right here: they say who you are, they do not prove it.
 * A server only takes them when it was started for the LAN (--lan) and has no real secret, and then only from private addresses
 * (PARENA: lan_mod). The public server never passes --lan, and stays fail-closed. */
#ifndef PAPERCRAFT_LAN_H
#define PAPERCRAFT_LAN_H
#include <string.h>
#include "papercraft_protocol.h"
#include "hmac_sha256.h"

#define PC_PACKET_LAN_QUERY 20   /* client -> anyone: is there a game here? (just a header; sequence comes back) */
#define PC_PACKET_LAN_INFO  21   /* server -> whoever asked, --lan only */
#define PC_LAN_VERSION 1
#define PC_LAN_NAME_MAX 24
#define PC_LAN_TICKET_KEY "papercraft-lan"

typedef struct {
    PcHeader hdr;
    unsigned int game_id;            /* one game answers on several addresses; this is how you can tell */
    unsigned char version, level_id, players, players_max, map, bots, score[2];
    char name[PC_LAN_NAME_MAX];
} PcLanInfoPacket;

static inline void pc_lan_mint_ticket(const unsigned char player_id[16], unsigned char out[PC_TICKET_TOTAL_LEN]) {
    unsigned char mac[32];
    memcpy(out, player_id, 16);
    memset(out + 16, 0xff, 4);    /* never expires: two machines' clocks need not agree */
    hmac_sha256((const uint8_t *)PC_LAN_TICKET_KEY, sizeof(PC_LAN_TICKET_KEY) - 1, out, PC_TICKET_PAYLOAD_LEN, mac);
    memcpy(out + PC_TICKET_PAYLOAD_LEN, mac, PC_TICKET_MAC_LEN);
}
#endif
