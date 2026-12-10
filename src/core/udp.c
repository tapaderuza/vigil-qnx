/* SPDX-License-Identifier: MIT */
#include "udp.h"

#include <sys/socket.h>

ssize_t vg_udp_receive(int fd, void (*sample)(void *, const vg_sample_t *), void *context)
{
    char buf[VG_UDP_MAX + 1];
    /* Read one byte past the accepted limit; reject the whole datagram, even if its prefix parses. */
    ssize_t n = recvfrom(fd, buf, sizeof(buf), 0, NULL, NULL);
    if (n < 0) return n;
    if (n == 0 || (size_t)n == sizeof(buf)) {
        sample(context, NULL);
        return n;
    }

    size_t start = 0;
    for (size_t end = 0; end <= (size_t)n; end++) {
        if (end < (size_t)n && buf[end] != '\r' && buf[end] != '\n') continue;
        if (end > start) {
            vg_nmea_t frame;
            vg_sample_t decoded;
            int ok = vg_nmea_parse(buf + start, end - start, &frame) == VG_NMEA_OK &&
                     vg_sample_parse(&frame, &decoded);
            sample(context, ok ? &decoded : NULL);
        }
        start = end + 1;
    }
    return n;
}
