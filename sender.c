#include <arpa/inet.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

#define PL 160
#define K  2

int main(void) {
    int ifd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a = {0};
    a.sin_family      = AF_INET;
    a.sin_port        = htons(47010);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(ifd, (struct sockaddr *)&a, sizeof a);

    int ofd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in rv = {0};
    rv.sin_family      = AF_INET;
    rv.sin_port        = htons(47001);
    rv.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    uint8_t xb[PL];
    memset(xb, 0, PL);
    int cnt = 0;
    uint32_t gbase = 0;
    uint8_t in[300], out[5 + PL];

    for (;;) {
        ssize_t n = recvfrom(ifd, in, sizeof in, 0, NULL, NULL);
        if (n < 4 + PL) continue;

        uint32_t seq;
        memcpy(&seq, in, 4);
        seq = ntohl(seq);

        out[0] = 0;
        uint32_t sw = htonl(seq);
        memcpy(out + 1, &sw, 4);
        memcpy(out + 5, in + 4, PL);
        sendto(ofd, out, 5 + PL, 0, (struct sockaddr *)&rv, sizeof rv);

        if (cnt == 0) gbase = seq;
        for (int j = 0; j < PL; j++) xb[j] ^= in[4 + j];
        cnt++;

        if (cnt == K) {
            out[0] = 1;
            uint32_t gw = htonl(gbase);
            memcpy(out + 1, &gw, 4);
            memcpy(out + 5, xb, PL);
            sendto(ofd, out, 5 + PL, 0, (struct sockaddr *)&rv, sizeof rv);
            memset(xb, 0, PL);
            cnt = 0;
        }
    }
    return 0;
}
