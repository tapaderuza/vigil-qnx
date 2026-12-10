/* Subscribe to secure timer updates on QNX 8.0. SPDX-License-Identifier: MIT */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/dispatch.h>
#include "clock_ipc.h"

int main(int argc, char **argv)
{
    unsigned long limit = 0;
    if (argc != 1) {
        char *end;
        if (argc != 3 || strcmp(argv[1], "-n") != 0) return 2;
        errno = 0;
        limit = strtoul(argv[2], &end, 10);
        if (errno || *argv[2] < '0' || *argv[2] > '9' || *end != '\0' || limit == 0) return 2;
    }
    int result = 1;
    int server = name_open(CLOCK_NAME, 0);
    if (server == -1) { perror("name_open (start clock-rm first)"); return 1; }
    int chid = ChannelCreate(0);
    int self = -1;
    if (chid == -1) { perror("ChannelCreate"); goto done; }
    self = ConnectAttach(0, 0, chid, _NTO_SIDE_CHANNEL, 0);
    if (self == -1) { perror("ConnectAttach"); goto done; }

    clock_subscribe_t sub = { .type = CLOCK_MSG_SUBSCRIBE };
    SIGEV_PULSE_INIT(&sub.ev, self, SIGEV_PULSE_PRIO_INHERIT, CLOCK_PULSE_CODE, 0);
    if (MsgRegisterEvent(&sub.ev, server) == -1) { perror("MsgRegisterEvent"); goto done; }
    if (MsgSend(server, &sub, sizeof(sub), NULL, 0) == -1) { perror("subscribe"); goto done; }
    for (unsigned long got = 0; limit == 0 || got < limit;) {
        if (limit != 0) {
            uint64_t timeout_ns = 5000000000ull;
            if (TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_RECEIVE, NULL, &timeout_ns, NULL) == -1) {
                perror("receive timeout");
                goto done;
            }
        }
        struct _pulse pulse;
        rcvid_t rcvid = MsgReceive(chid, &pulse, sizeof(pulse), NULL);
        if (rcvid == -1) {
            if (errno == EINTR) continue;
            perror("receive");
            goto done;
        }
        if (rcvid > 0) { MsgError(rcvid, ENOSYS); continue; }
        if (pulse.code != CLOCK_PULSE_CODE) continue;
        int fd = open("/dev/clock/now", O_RDONLY);
        if (fd == -1) { perror("open /dev/clock/now"); goto done; }
        char text[32];
        ssize_t size = read(fd, text, sizeof(text) - 1);
        int error = errno;
        close(fd);
        if (size <= 0) { errno = size == 0 ? EIO : error; perror("read clock"); goto done; }
        text[size] = '\0';
        printf("woken by pulse: %s", text);
        fflush(stdout);
        got++;
    }
    result = 0;

done:
    name_close(server);
    if (self != -1) ConnectDetach(self);
    if (chid != -1) ChannelDestroy(chid);
    return result;
}
