/* Real IPv4 loopback, production datagram reader, deterministic send/receive order. SPDX-License-Identifier: MIT */
#include <arpa/inet.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "../../src/core/alarms.h"
#include "../../src/core/udp.h"

static vg_beds_t beds;
static unsigned bad, parsed;
static uint64_t now_ms;

static void ingest(void *unused, const vg_sample_t *sample)
{
    (void)unused;
    if (sample) {
        parsed++;
        vg_beds_apply(&beds, sample, now_ms);
    } else {
        bad++;
    }
}

static void exchange(int tx, int rx, const char *packet, size_t size)
{
    assert(send(tx, packet, size, 0) == (ssize_t)size);
    assert(vg_udp_receive(rx, ingest, NULL) >= 0);
}

static size_t frame(char *buf, size_t capacity, unsigned seq)
{
    char body[96];
    int len = snprintf(body, sizeof(body), "VGVIT,1,72,98,14,120,36.8,A,0,1,%u", seq);
    return (size_t)snprintf(buf, capacity, "$%s*%02X", body, vg_nmea_xor(body, (size_t)len));
}

int main(void)
{
    int rx = socket(AF_INET, SOCK_DGRAM, 0), tx = socket(AF_INET, SOCK_DGRAM, 0);
    assert(rx >= 0 && tx >= 0);
    struct timeval limit = {2, 0};
    assert(setsockopt(rx, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit)) == 0);
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    assert(bind(rx, (struct sockaddr *)&addr, sizeof(addr)) == 0);
    socklen_t len = sizeof(addr);
    assert(getsockname(rx, (struct sockaddr *)&addr, &len) == 0);
    assert(connect(tx, (struct sockaddr *)&addr, len) == 0);
    vg_beds_init(&beds);

    char buf[VG_UDP_MAX + 500];
    size_t n = frame(buf, sizeof(buf), 1);
    exchange(tx, rx, buf, n);
    now_ms = 4900;
    exchange(tx, rx, buf, n);
    exchange(tx, rx, buf, n - 1);
    buf[n - 1] = buf[n - 1] == '0' ? '1' : '0';
    exchange(tx, rx, buf, n);
    n = frame(buf, sizeof(buf), 2);
    buf[n] = '\n';
    memset(buf + n + 1, 'x', sizeof(buf) - n - 1);
    exchange(tx, rx, buf, sizeof(buf));
    assert(parsed == 2 && bad == 3 && beds.duplicate_frames == 1 && beds.bed[0].t_frame_ms == 0);

    now_ms = 11000;
    vg_engine_t engine;
    vg_picture_t picture = {0};
    vg_engine_init(&engine, NULL);
    vg_engine_step(&engine, &beds, now_ms, &picture, NULL, 0);
    assert(!picture.bed[0].online && !picture.bed[0].news2.valid);

    /* Demand test passes every datagram through the parser; it does not estimate kernel queue loss. */
    for (unsigned seq = 3; seq <= 2002; seq++) {
        n = frame(buf, sizeof(buf), seq);
        exchange(tx, rx, buf, n);
    }
    n = frame(buf, sizeof(buf), 2);
    exchange(tx, rx, buf, n);
    assert(parsed == 2003 && bad == 3 && beds.old_frames == 1 && beds.skipped_sequences == 1);
    vg_engine_step(&engine, &beds, now_ms + 100, &picture, NULL, 0);
    assert(picture.bed[0].online && picture.bed[0].news2.valid);
    close(rx);
    close(tx);
    puts("UDP loopback: malformed, duplicate, reordered, offline and recovered; 2006 datagrams checked");
}
