/*
 * vigil-watch - live alarm feed driven by kernel pulses, not polling.
 *
 * Subscribes to vigild with a *secure event*: it creates its own channel,
 * builds a SIGEV_PULSE event aimed at it, registers that event with
 * MsgRegisterEvent() against the daemon's connection (so only the daemon can
 * fire it), and sends the daemon the event. Then it simply blocks in
 * MsgReceive() at zero CPU until the daemon calls MsgDeliverEvent() because an
 * alarm changed level, fetches the new events and prints them.
 *
 *   vigil-watch            run until Ctrl-C
 *   vigil-watch -n 3       exit after printing 3 events (handy in scripts)
 *   vigil-watch -t 60      exit after 60 s without an event
 *   vigil-watch -a         also print the events already in the history
 *   vigil-watch -m         measurement mode: one tab-separated line per event with the receive times
 *                          read from CLOCK_MONOTONIC (same clock the daemon stamps with), see docs/DELIVERY.md
 *
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <time.h>
#include <unistd.h>

#include "../src/qnx/vigil_ipc.h"

#define VG_WATCH_PULSE_CODE (_PULSE_CODE_MINAVAIL + 7)

static const char *colour(vg_level_t l)
{
    if (!isatty(STDOUT_FILENO)) {
        return "";
    }
    switch (l) {
    case VG_LVL_HIGH: return "\x1b[1;31m";
    case VG_LVL_MEDIUM: return "\x1b[1;33m";
    case VG_LVL_LOW: return "\x1b[36m";
    default: return "\x1b[32m";
    }
}

static const char *reset(void)
{
    return isatty(STDOUT_FILENO) ? "\x1b[0m" : "";
}

static int g_measure;

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

/*
 * Measurement lines (tab separated), all times in ns of CLOCK_MONOTONIC unless named _ms:
 *   M seq bed src from to cond_ms decided_ms t_decided t_notified t_pulse t_event batch drained
 *   P t_pulse t_event drained            one per pulse, also those that found nothing new (coalesced)
 *   L missed                             events the ring overwrote before this reader got them
 * t_decided / t_notified come from the daemon (points D and N); t_pulse is read right after MsgReceive()
 * returned the pulse (R1); t_event right after the reply carrying the events returned (R2). batch is the
 * number of events decided in the same engine cycle, drained the number fetched by this drain.
 */
static void measure_lines(const vg_events_reply_t *rep, uint64_t t_pulse, uint64_t t_event)
{
    if (rep->lost > 0) {
        printf("L\t%llu\n", (unsigned long long)rep->lost);
    }
    for (uint32_t i = 0; i < rep->n; i++) {
        const vg_event_t *e = &rep->ev[i];
        unsigned batch = 0;
        for (uint32_t j = 0; j < rep->n; j++) {
            batch += rep->ev[j].t_decided_ns == e->t_decided_ns;
        }
        printf("M\t%llu\t%u\t%s\t%s\t%s\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\t%u\n", (unsigned long long)e->seq,
               e->bed, vg_src_name(e->src), vg_level_name((vg_level_t)e->from), vg_level_name((vg_level_t)e->to),
               (unsigned long long)e->cond_ms, (unsigned long long)e->t_ms, (unsigned long long)e->t_decided_ns,
               (unsigned long long)e->t_notified_ns, (unsigned long long)t_pulse, (unsigned long long)t_event, batch,
               rep->n);
    }
    printf("P\t%llu\t%llu\t%u\n", (unsigned long long)t_pulse, (unsigned long long)t_event, rep->n);
}

/* Fetch and print everything after *since. Returns the number of events printed. t_pulse is 0 for the first drain. */
static int drain(int srv, uint64_t *since, uint64_t t_pulse)
{
    static vg_events_reply_t rep;
    int printed = 0;
    for (;;) {
        vg_msg_get_events_t m;
        memset(&m, 0, sizeof(m));
        m.h.type = VG_MSG_GET_EVENTS;
        m.since_seq = *since;
        memset(&rep, 0, sizeof(rep));
        if (MsgSend(srv, &m, sizeof(m), &rep, sizeof(rep)) == -1) {
            perror("vigil-watch: MsgSend");
            return -1;
        }
        if (rep.n > VG_EVENTS_MAX || rep.next_seq < *since) {
            fputs("vigil-watch: inconsistent event reply\n", stderr);
            return -1;
        }
        const uint64_t t_event = now_ns();
        if (g_measure) {
            measure_lines(&rep, t_pulse, t_event);
            printed += rep.n;
            fflush(stdout);
            *since = rep.next_seq;
            if (rep.n < VG_EVENTS_MAX) {
                return printed;
            }
            continue;
        }
        if (rep.lost > 0) {
            printf("(missed %llu events; history overwritten)\n", (unsigned long long)rep.lost);
        }
        for (uint32_t i = 0; i < rep.n; i++) {
            const vg_event_t *e = &rep.ev[i];
            printf("#%llu %s%-7s%s bed %u  %-7s %s -> %s", (unsigned long long)e->seq, colour((vg_level_t)e->to),
                   e->to == VG_LVL_NONE ? "CLEARED" : vg_level_name((vg_level_t)e->to), reset(), e->bed,
                   vg_src_name(e->src), vg_level_name((vg_level_t)e->from), vg_level_name((vg_level_t)e->to));
            if (e->value_ok) {
                printf("  value %.*f", e->src == VG_TEMP ? 1 : 0, e->value);
            }
            printf("\n");
            printed++;
        }
        fflush(stdout);
        *since = rep.next_seq;
        if (rep.n < VG_EVENTS_MAX) {
            return printed;
        }
    }
}

int main(int argc, char **argv)
{
    unsigned max_events = 0, timeout_s = 0, shown = 0;
    uint64_t since = VG_EVENTS_FROM_NOW;
    int opt;
    while ((opt = getopt(argc, argv, "n:t:s:amh")) != -1) {
        switch (opt) {
        case 'n': max_events = (unsigned)atoi(optarg); break;
        case 't': timeout_s = (unsigned)atoi(optarg); break;
        case 'a': since = 0; break;
        case 's': {
            char *end;
            errno = 0;
            since = strtoull(optarg, &end, 10);
            if (*optarg < '0' || *optarg > '9' || *end != '\0' || errno || since == VG_EVENTS_FROM_NOW) {
                fputs("vigil-watch: invalid event cursor\n", stderr);
                return 2;
            }
            break;
        }
        case 'm': g_measure = 1; break;
        default:
            fprintf(stderr, "usage: vigil-watch [-n events] [-t seconds] [-a | -s last-seq] [-m]\n");
            return opt == 'h' ? 0 : 2;
        }
    }

    int srv = name_open(VG_SERVICE_NAME, 0);
    if (srv == -1) {
        fprintf(stderr, "vigil-watch: cannot find \"%s\" (%s). Is vigild running?\n",
                VG_SERVICE_NAME, strerror(errno));
        return 1;
    }
    int chid = ChannelCreate(0);
    int self = chid == -1 ? -1 : ConnectAttach(0, 0, chid, _NTO_SIDE_CHANNEL, 0);
    if (self == -1) {
        perror("vigil-watch: cannot create a channel");
        return 1;
    }

    /* Capture the live-only baseline before subscribing. The first drain closes the gap. */
    if (since == VG_EVENTS_FROM_NOW) {
        vg_msg_get_events_t req = { { VG_MSG_GET_EVENTS, 0 }, VG_EVENTS_FROM_NOW };
        vg_events_reply_t rep = {0};
        if (MsgSend(srv, &req, sizeof(req), &rep, sizeof(rep)) == -1) {
            perror("vigil-watch: read initial cursor");
            return 1;
        }
        since = rep.next_seq;
    }

    /* The secure event: a pulse on *our* channel that only the daemon may send. */
    vg_msg_subscribe_t sub;
    memset(&sub, 0, sizeof(sub));
    sub.h.type = VG_MSG_SUBSCRIBE;
    SIGEV_PULSE_INIT(&sub.ev, self, SIGEV_PULSE_PRIO_INHERIT, VG_WATCH_PULSE_CODE, 0);
    if (MsgRegisterEvent(&sub.ev, srv) == -1) {
        perror("vigil-watch: MsgRegisterEvent");
        return 1;
    }
    if (MsgSend(srv, &sub, sizeof(sub), NULL, 0) == -1) {
        perror("vigil-watch: subscribe");
        return 1;
    }

    if (g_measure) {
        struct timespec res;
        clock_getres(CLOCK_MONOTONIC, &res);
        printf("# vigil-watch measurement, CLOCK_MONOTONIC resolution %ld ns, started at %llu ns\n",
               res.tv_nsec, (unsigned long long)now_ns());
    }
    int first = drain(srv, &since, 0);
    if (first < 0) return 1;
    shown += (unsigned)first;
    fprintf(stderr, "vigil-watch: subscribed, waiting for alarm changes...\n");

    while (max_events == 0 || shown < max_events) {
        if (timeout_s > 0) {
            uint64_t ns = (uint64_t)timeout_s * 1000000000ull;
            TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_RECEIVE, NULL, &ns, NULL);
        }
        struct _pulse pulse;
        rcvid_t rcvid = MsgReceive(chid, &pulse, sizeof(pulse), NULL);
        if (rcvid == -1) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == ETIMEDOUT) {
                fprintf(stderr, "vigil-watch: no alarm change for %u s\n", timeout_s);
                break;
            }
            perror("vigil-watch: MsgReceive");
            return 1;
        }
        if (rcvid > 0) MsgError(rcvid, ENOSYS);
        if (rcvid == 0 && pulse.code == VG_WATCH_PULSE_CODE) {
            const uint64_t t_pulse = now_ns(); /* point R1: the first thing done after MsgReceive() returned the pulse */
            int received = drain(srv, &since, t_pulse);
            if (received < 0) return 1;
            shown += (unsigned)received;
        }
    }

    vg_msg_hdr_t bye = { VG_MSG_UNSUBSCRIBE, 0 };
    MsgSend(srv, &bye, sizeof(bye), NULL, 0);
    return max_events != 0 && shown < max_events ? 3 : 0;
}
