/* pc_net.h -- the few places where Windows and POSIX sockets (and clocks, and naps) differ, for the server and the client's LAN code. */
#ifndef PC_NET_H
#define PC_NET_H
#ifdef _WIN32
    #include <winsock2.h>
    #include <windows.h>
    #include <ws2tcpip.h>
    /* Winsock wants char pointers; our packets are structs */
    #define pc_sendto(s, buf, len, to, tolen) sendto((SOCKET)(s), (const char *)(buf), (int)(len), 0, (const struct sockaddr *)(to), (int)(tolen))
    #define pc_recvfrom(s, buf, len, from, fromlen) recvfrom((SOCKET)(s), (char *)(buf), (int)(len), 0, (struct sockaddr *)(from), (fromlen))
    static inline void pc_net_close(int s) { closesocket((SOCKET)s); }
    static inline void pc_net_nonblock(int s) {
        u_long on = 1; ioctlsocket((SOCKET)s, FIONBIO, &on);
        /* a UDP send to a player who has left must not make the next recvfrom fail (SIO_UDP_CONNRESET off) */
        BOOL off = FALSE; DWORD got = 0;
        WSAIoctl((SOCKET)s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, NULL, 0, &got, NULL, NULL);
    }
    static inline void pc_nap_ms(int ms) { Sleep((DWORD)ms); }
    static inline unsigned int pc_clock_ms(void) { return (unsigned int)GetTickCount64(); }
#else
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <time.h>
    #define pc_sendto(s, buf, len, to, tolen) sendto((s), (buf), (len), 0, (const struct sockaddr *)(to), (tolen))
    #define pc_recvfrom(s, buf, len, from, fromlen) recvfrom((s), (buf), (len), 0, (struct sockaddr *)(from), (fromlen))
    static inline void pc_net_close(int s) { close(s); }
    static inline void pc_net_nonblock(int s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
    static inline void pc_nap_ms(int ms) { usleep((useconds_t)ms * 1000u); }
    static inline unsigned int pc_clock_ms(void) {
        struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
        return (unsigned int)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
    }
#endif
/* the first two numbers of an address, which is what lan_mod wants to know */
static inline int pc_addr_octet(const struct sockaddr_in *a, int i) { return (int)((const unsigned char *)&a->sin_addr)[i]; }
#endif
