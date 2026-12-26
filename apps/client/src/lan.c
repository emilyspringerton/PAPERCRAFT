/* lan.c -- games on this network: finding them, hosting one, and being someone without an account. */
#include "../../../packages/common/pc_net.h"
#ifndef _WIN32
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "client.h"
#include "../../../packages/common/papercraft_world.h"
#include "../../server/src/embed.h"

/* PARENA: stdlib/papercraft/lan_mod.prn */
int on_papercraft_lan_address_allowed(int a, int b);
int on_papercraft_lan_port(int try_nr);
int on_papercraft_lan_port_count(void);
int on_papercraft_lan_scan_every_ms(void);
int on_papercraft_lan_forget_after_ms(void);

/* ---- our own addresses -------------------------------------------------------------------------------------------------------- */
#define ADDRS_MAX 8
static int my_addresses(struct in_addr out[ADDRS_MAX]) {
    int n = 0;
#ifdef _WIN32
    char host[256]; struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof hints); hints.ai_family = AF_INET;
    if (gethostname(host, sizeof host) != 0 || getaddrinfo(host, NULL, &hints, &res) != 0) return 0;
    for (struct addrinfo *a = res; a && n < ADDRS_MAX; a = a->ai_next) out[n++] = ((struct sockaddr_in *)a->ai_addr)->sin_addr;
    freeaddrinfo(res);
#else
    struct ifaddrs *all = NULL;
    if (getifaddrs(&all) != 0) return 0;
    for (struct ifaddrs *i = all; i && n < ADDRS_MAX; i = i->ifa_next)
        if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_UP)) out[n++] = ((struct sockaddr_in *)(void *)i->ifa_addr)->sin_addr;
    freeifaddrs(all);
#endif
    int k = 0;   /* only a network a LAN game could be on, and not ourselves */
    for (int i = 0; i < n; i++) {
        const unsigned char *b = (const unsigned char *)&out[i];
        if (b[0] != 127 && on_papercraft_lan_address_allowed(b[0], b[1])) out[k++] = out[i];
    }
    return k;
}
void pc_lan_my_address(char out[16]) {
    struct in_addr a[ADDRS_MAX];
    out[0] = 0;
    if (my_addresses(a) > 0) snprintf(out, 16, "%s", inet_ntoa(a[0]));
}

/* ---- the scan ----------------------------------------------------------------------------------------------------------------- */
static int g_sock = -1;
static unsigned int g_asked_ms; static int g_asked;
static PcLanGame g_games[PC_LAN_GAMES_MAX]; static int g_games_n;

void pc_lan_scan_open(void) {
    pc_lan_scan_close();
    g_sock = (int)socket(AF_INET, SOCK_DGRAM, 0);
    if (g_sock < 0) return;
    int on = 1; setsockopt(g_sock, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof on);
    pc_net_nonblock(g_sock);
    g_asked = 0; g_games_n = 0;
}
void pc_lan_scan_close(void) { if (g_sock >= 0) pc_net_close(g_sock); g_sock = -1; }

static void ask(struct in_addr ip, int ports) {
    PcHeader q; memset(&q, 0, sizeof q); q.type = PC_PACKET_LAN_QUERY; q.sequence = PC_LAN_VERSION;
    struct sockaddr_in to; memset(&to, 0, sizeof to); to.sin_family = AF_INET; to.sin_addr = ip;
    for (int t = 0; t < ports; t++) {
        to.sin_port = htons((unsigned short)on_papercraft_lan_port(t));
        pc_sendto(g_sock, &q, sizeof q, &to, sizeof to);
    }
}
/* Broadcast is one packet and mostly enough. Some phones and access points drop it, so the 254 neighbours are also asked one by one
 * (every third time, and only at the first port: a second game on one machine is a developer's). */
static void ask_everyone(void) {
    static unsigned int times; int all = on_papercraft_lan_port_count();
    struct in_addr a[ADDRS_MAX], ip; int n = my_addresses(a);
    ip.s_addr = htonl(0x7f000001u); ask(ip, all);
    ip.s_addr = htonl(0xffffffffu); ask(ip, all);
    for (int i = 0; i < n; i++) {
        unsigned int net = ntohl(a[i].s_addr) & 0xffffff00u;
        ip.s_addr = htonl(net | 255u); ask(ip, all);
        if (times % 3 == 0) for (unsigned int h = 1; h < 255; h++) { ip.s_addr = htonl(net | h); ask(ip, 1); }
    }
    times++;
}
void pc_lan_scan_step(void) {
    if (g_sock < 0) return;
    unsigned int now = pc_clock_ms();
    if (!g_asked || now - g_asked_ms >= (unsigned int)on_papercraft_lan_scan_every_ms()) { ask_everyone(); g_asked = 1; g_asked_ms = now; }
    PcLanInfoPacket in; struct sockaddr_in from; socklen_t fl = sizeof from; long n;
    while ((n = (long)pc_recvfrom(g_sock, &in, sizeof in, &from, &fl)) > 0) {
        fl = sizeof from;
        if ((size_t)n < sizeof in || in.hdr.type != PC_PACKET_LAN_INFO || in.version != PC_LAN_VERSION) continue;
        in.name[PC_LAN_NAME_MAX - 1] = 0;
        int k = 0;
        while (k < g_games_n && g_games[k].info.game_id != in.game_id) k++;
        if (k == PC_LAN_GAMES_MAX) continue;
        if (k == g_games_n) { g_games_n++; g_games[k].port = ntohs(from.sin_port); snprintf(g_games[k].ip, sizeof g_games[k].ip, "%s", inet_ntoa(from.sin_addr)); }
        g_games[k].info = in; g_games[k].seen_ms = now;
    }
    for (int k = 0; k < g_games_n; )
        if (now - g_games[k].seen_ms > (unsigned int)on_papercraft_lan_forget_after_ms()) { memmove(&g_games[k], &g_games[k + 1], sizeof g_games[0] * (size_t)(g_games_n - k - 1)); g_games_n--; }
        else k++;
}
int pc_lan_scan_games(PcLanGame out[PC_LAN_GAMES_MAX]) { memcpy(out, g_games, sizeof g_games); return g_games_n; }

int pc_lan_ask(PcCfg *cfg) {
    struct addrinfo hints, *res = NULL; memset(&hints, 0, sizeof hints); hints.ai_family = AF_INET;
    if (getaddrinfo(cfg->server_host, NULL, &hints, &res) != 0) return 0;
    struct sockaddr_in to = *(struct sockaddr_in *)(void *)res->ai_addr; freeaddrinfo(res); to.sin_port = htons((unsigned short)cfg->server_port);
    const int s = (int)socket(AF_INET, SOCK_DGRAM, 0); int found = 0;
    if (s < 0) return 0;
    pc_net_nonblock(s);
    for (int i = 0; i < 150 && !found; i++) {   /* a second and a half, asking five times */
        PcHeader q; memset(&q, 0, sizeof q); q.type = PC_PACKET_LAN_QUERY;
        if (i % 30 == 0) pc_sendto(s, &q, sizeof q, &to, sizeof to);
        PcLanInfoPacket in; struct sockaddr_in from; socklen_t fl = sizeof from;
        if ((long)pc_recvfrom(s, &in, sizeof in, &from, &fl) >= (long)sizeof in && in.hdr.type == PC_PACKET_LAN_INFO) { cfg->start_level = in.level_id; found = 1; }
        SDL_Delay(10);
    }
    pc_net_close(s);
    return found;
}

/* ---- hosting ------------------------------------------------------------------------------------------------------------------ */
static SDL_Thread *g_server;
static char g_args[8][32]; static char *g_argv[9]; static int g_argc;
static int server_thread(void *unused) { (void)unused; return papercraft_server_main(g_argc, g_argv); }

int pc_lan_host_start(PcCfg *cfg) {
    pc_lan_host_stop();
    g_argc = 0;
    const char *args[] = { "server", "--lan", "--lan-name", cfg->name, "--level", cfg->start_level == PC_LEVEL_ARCADE ? "arcade" : cfg->start_level == PC_LEVEL_CONSTRUCT ? "construct" : "city" };
    for (size_t i = 0; i < sizeof args / sizeof *args; i++) { snprintf(g_args[g_argc], sizeof g_args[0], "%s", args[i]); g_argv[g_argc] = g_args[g_argc]; g_argc++; }
    g_argv[g_argc] = NULL;
    papercraft_server_expect();
    g_server = SDL_CreateThread(server_thread, "server", NULL);
    if (!g_server) return 0;
    for (int i = 0; i < 500 && papercraft_server_state() == PC_SERVER_STARTING; i++) SDL_Delay(10);
    if (papercraft_server_state() != PC_SERVER_UP) { pc_lan_host_stop(); return 0; }
    snprintf(cfg->server_host, sizeof cfg->server_host, "127.0.0.1"); cfg->server_port = papercraft_server_port(); cfg->lan = 1;
    return 1;
}
void pc_lan_host_stop(void) {
    if (!g_server) return;
    papercraft_server_stop();
    SDL_WaitThread(g_server, NULL); g_server = NULL;
}

/* ---- who we are --------------------------------------------------------------------------------------------------------------- */
static void random_bytes(unsigned char *out, int n) {
    Uint64 h = 1469598103934665603ull ^ SDL_GetPerformanceCounter() ^ ((Uint64)(size_t)&h << 17);
    char addr[16]; pc_lan_my_address(addr);
    for (const char *c = addr; *c; c++) h = (h ^ (Uint64)(unsigned char)*c) * 1099511628211ull;
    h ^= (Uint64)time(NULL) << 20;
    for (int i = 0; i < n; i++) { h ^= SDL_GetPerformanceCounter(); h ^= h >> 33; h *= 0xff51afd7ed558ccdull; h ^= h >> 29; out[i] = (unsigned char)(h >> 11); }
}
void pc_guest_load(PcCfg *cfg) {
    unsigned char rec[16 + PC_NAME_MAX]; size_t n = 0;
    FILE *f = fopen("guest.dat", "rb");
    if (f) { n = fread(rec, 1, sizeof rec, f); fclose(f); }
    if (n != sizeof rec) {
        memset(rec, 0, sizeof rec); random_bytes(rec, 16);
        snprintf((char *)rec + 16, PC_NAME_MAX, "PAPER%03d", (rec[0] | rec[1] << 8) % 1000);
        f = fopen("guest.dat", "wb");
        if (f) { fwrite(rec, 1, sizeof rec, f); fclose(f); }
    }
    memcpy(cfg->guest_id, rec, 16);
    rec[sizeof rec - 1] = 0;
    if (!cfg->name[0]) snprintf(cfg->name, sizeof cfg->name, "%s", (char *)rec + 16);
    /* --guest N: another person from the same folder, for two clients on one machine */
    for (int i = 1; i + 1 < cfg->argc; i++) if (strcmp(cfg->argv[i], "--guest") == 0) { cfg->guest_id[15] ^= (unsigned char)atoi(cfg->argv[i + 1]); cfg->guest_id[14] ^= 0x5a; }
}
