/* embed.h -- the game server inside another program: apps/client compiles apps/server/src/main.c with -DPC_SERVER_EMBED and runs it on
 * a thread, so hosting a game needs no second program on Linux, Windows or a phone. The same server, one per process at a time. */
#ifndef PC_SERVER_EMBED_H
#define PC_SERVER_EMBED_H
enum { PC_SERVER_DOWN = 0, PC_SERVER_STARTING = 1, PC_SERVER_UP = 2, PC_SERVER_FAILED = 3 };
int  papercraft_server_main(int argc, char **argv);   /* returns when it was stopped, or could not start */
void papercraft_server_stop(void);                    /* any thread; it saves and returns within a tick */
int  papercraft_server_state(void);
int  papercraft_server_port(void);                    /* the port it got, once PC_SERVER_UP */
void papercraft_server_expect(void);                  /* before the thread starts: DOWN -> STARTING */
#endif
