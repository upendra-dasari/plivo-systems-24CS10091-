#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>

#define PL       160
#define K        2
#define N        4096
#define EARLY_US 8000
#define POLL_US  4000

typedef struct { int ok; uint8_t d[PL]; } Sl;
typedef struct { uint32_t base; int mask, hp; uint8_t x[PL], p[PL]; } Gr;

static Sl sb[N];
static Gr gb[N];

static double clk(void) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (double)ts.tv_sec + ts.tv_nsec * 1e-9;
}

static void fec(uint32_t b) {
    int gi = (int)((b / K) % N);
    Gr *g = &gb[gi];
    if (g->base != b || !g->hp) return;
    int full = (1 << K) - 1;
    if (!g->mask || g->mask == full) return;
    int m = 0;
    while (m < K && (g->mask & (1 << m))) m++;
    int si = (int)((b + (uint32_t)m) % N);
    if (sb[si].ok) return;
    for (int j = 0; j < PL; j++) sb[si].d[j] = g->x[j] ^ g->p[j];
    sb[si].ok = 1;
}

static void rx(uint8_t *r, int n) {
    if (n < 5 + PL) return;
    uint8_t tp = r[0];
    uint32_t seq;
    memcpy(&seq, r + 1, 4);
    seq = ntohl(seq);
    if (tp == 0) {
        uint32_t b = (seq / K) * K;
        int gi = (int)((b / K) % N);
        int si = (int)(seq % N);
        Gr *g = &gb[gi];
        if (g->base != b) {
            g->base = b; g->mask = 0; g->hp = 0;
            memset(g->x, 0, PL);
        }
        if (!sb[si].ok) {
            memcpy(sb[si].d, r + 5, PL);
            sb[si].ok = 1;
        }
        int bit = (int)(seq - b);
        if (!(g->mask & (1 << bit))) {
            g->mask |= (1 << bit);
            for (int j = 0; j < PL; j++) g->x[j] ^= r[5 + j];
            fec(b);
        }
    } else {
        uint32_t b = seq;
        int gi = (int)((b / K) % N);
        Gr *g = &gb[gi];
        if (g->base != b) {
            g->base = b; g->mask = 0; g->hp = 0;
            memset(g->x, 0, PL);
        }
        if (!g->hp) {
            g->hp = 1;
            memcpy(g->p, r + 5, PL);
            fec(b);
        }
    }
}

static void drain(int fd, uint8_t *buf) {
    for (;;) {
        ssize_t n = recvfrom(fd, buf, 300, MSG_DONTWAIT, NULL, NULL);
        if (n <= 0) break;
        rx(buf, (int)n);
    }
}

int main(void) {
    char *e;
    double t0  = (e = getenv("T0"))         ? atof(e) : 0.0;
    double dms = (e = getenv("DELAY_MS"))   ? atof(e) : 100.0;
    double dur = (e = getenv("DURATION_S")) ? atof(e) : 30.0;
    int tot = (int)(dur * 1000.0 / 20.0) + 4;

    int ifd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a = {0};
    a.sin_family      = AF_INET;
    a.sin_port        = htons(47002);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(ifd, (struct sockaddr *)&a, sizeof a);

    int ofd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in oa = {0};
    oa.sin_family      = AF_INET;
    oa.sin_port        = htons(47020);
    oa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    uint8_t raw[300], pkt[4 + PL];
    int pi = 0;

    while (pi < tot) {
        double pt = t0 + dms / 1000.0 + pi * 0.020 - EARLY_US * 1e-6;
        double w  = pt - clk();

        if (w <= 0.0) {
            drain(ifd, raw);
            int si = pi % N;
            if (sb[si].ok) {
                uint32_t s = htonl((uint32_t)pi);
                memcpy(pkt, &s, 4);
                memcpy(pkt + 4, sb[si].d, PL);
                sendto(ofd, pkt, 4 + PL, 0,
                       (struct sockaddr *)&oa, sizeof oa);
            }
            pi++;
            continue;
        }

        long us = (long)(w * 1e6);
        if (us > POLL_US) us = POLL_US;
        struct timeval tv = { 0, us };
        fd_set fds; FD_ZERO(&fds); FD_SET(ifd, &fds);
        int r = select(ifd + 1, &fds, NULL, NULL, &tv);
        if (r > 0) {
            drain(ifd, raw); // Drain all instead of just 1
        }
    }
    return 0;
}
