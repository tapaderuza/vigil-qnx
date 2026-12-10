/* POSIX datagram boundary, shared by QNX ingest and the host integration test. SPDX-License-Identifier: MIT */
#ifndef VG_UDP_H
#define VG_UDP_H

#include <sys/types.h>
#include "vitals.h"

#define VG_UDP_MAX 2047
/* One callback per nonempty line. NULL denotes a rejected frame or oversized/empty datagram. */
ssize_t vg_udp_receive(int fd, void (*sample)(void *, const vg_sample_t *), void *context);

#endif
