/* QNX 8.0 resource manager and secure-event publisher. SPDX-License-Identifier: MIT */
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include "clock_ipc.h"

#define TICK_PULSE (_PULSE_CODE_MINAVAIL + 2)
#define STOP_PULSE (_PULSE_CODE_MINAVAIL + 3)

static atomic_uint tick;
static atomic_bool stopping;
static volatile sig_atomic_t signal_channel;
static iofunc_attr_t clock_attr;

static int io_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK) return status;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) return ENOSYS;
    if (msg->i.nbytes == 0 || ocb->offset > 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }
    char text[32];
    size_t len = (size_t)snprintf(text, sizeof(text), "tick %u\n", atomic_load(&tick));
    /* One complete record per open. The copy completes before the stack buffer is released. */
    if (msg->i.nbytes < len) return EMSGSIZE;
    if (resmgr_msgwrite(ctp, text, len, 0) != (ssize_t)len) return EIO;
    ocb->offset += (off_t)len;
    _IO_SET_READ_NBYTES(ctp, len);
    return _RESMGR_NPARTS(0);
}

static void *serve_reads(void *arg)
{
    dispatch_context_t *ctp = arg;
    while (!atomic_load(&stopping)) {
        uint64_t timeout_ns = 1000000000ull;
        if (TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_RECEIVE, NULL, &timeout_ns, NULL) == -1) {
            perror("dispatch timeout");
            return NULL;
        }
        dispatch_context_t *ready = dispatch_block(ctp);
        if (ready != NULL) {
            if (ready->message_context.rcvid != -1) dispatch_handler(ready);
        } else if (errno != EINTR && errno != ETIMEDOUT) {
            perror("dispatch_block");
            return NULL;
        }
    }
    return NULL;
}

static void request_stop(int sig)
{
    (void)sig;
    int saved = errno;
    MsgSendPulse(-signal_channel, -1, STOP_PULSE, 0);
    errno = saved;
}

static int serve_events(int chid)
{
    rcvid_t subscriber = 0;
    int scoid = -1;
    struct sigevent event;
    for (;;) {
        union { uint16_t type; struct _pulse pulse; clock_subscribe_t sub; } msg;
        struct _msg_info info;
        rcvid_t rcvid = MsgReceive(chid, &msg, sizeof(msg), &info);
        if (rcvid == -1) {
            if (errno == EINTR) continue;
            perror("MsgReceive");
            return 1;
        }
        if (rcvid == 0) {
            if (msg.pulse.code == STOP_PULSE) return 0;
            if (msg.pulse.code == TICK_PULSE) {
                atomic_fetch_add(&tick, 1);
                if (subscriber && MsgDeliverEvent(subscriber, &event) == -1 && errno != EAGAIN) {
                    perror("MsgDeliverEvent");
                    subscriber = 0;
                }
            } else if (msg.pulse.code == _PULSE_CODE_DISCONNECT) {
                if (msg.pulse.scoid == scoid) subscriber = 0;
                ConnectDetach(msg.pulse.scoid);
            }
        } else if (info.msglen < (int)sizeof(msg.type)) {
            MsgError(rcvid, EBADMSG);
        } else if (msg.type == _IO_CONNECT) {
            MsgReply(rcvid, EOK, NULL, 0);
        } else if (msg.type != CLOCK_MSG_SUBSCRIBE) {
            MsgError(rcvid, ENOSYS);
        } else if ((size_t)info.msglen != sizeof(msg.sub) || (size_t)info.srcmsglen != sizeof(msg.sub)) {
            MsgError(rcvid, EBADMSG);
        } else if (subscriber && scoid != info.scoid) {
            MsgError(rcvid, EBUSY);
        } else if (MsgReply(rcvid, EOK, NULL, 0) == 0) {
            subscriber = rcvid;
            scoid = info.scoid;
            event = msg.sub.ev;
        }
    }
}

int main(void)
{
    int status = 1, self = -1, device = -1;
    bool timer_created = false;
    timer_t timer;
    dispatch_context_t *ctp = NULL;
    name_attach_t *at = name_attach(NULL, CLOCK_NAME, 0);
    if (!at) { perror("name_attach"); return 1; }
    dispatch_t *dpp = dispatch_create();
    if (!dpp) { perror("dispatch_create"); goto done; }
    resmgr_attr_t opts = { .nparts_max = 1, .msg_max_size = 2048 };
    resmgr_connect_funcs_t connect;
    resmgr_io_funcs_t io;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect, _RESMGR_IO_NFUNCS, &io);
    io.read = io_read;
    iofunc_attr_init(&clock_attr, S_IFCHR | 0444, NULL, NULL);
    device = resmgr_attach(dpp, &opts, "/dev/clock/now", _FTYPE_ANY, 0, &connect, &io, &clock_attr);
    if (device == -1) { perror("resmgr_attach"); goto done; }
    ctp = dispatch_context_alloc(dpp);
    if (!ctp) { perror("dispatch_context_alloc"); goto done; }

    self = ConnectAttach(0, 0, at->chid, _NTO_SIDE_CHANNEL, 0);
    if (self == -1) { perror("ConnectAttach"); goto done; }
    struct sigevent pulse;
    SIGEV_PULSE_INIT(&pulse, self, SIGEV_PULSE_PRIO_INHERIT, TICK_PULSE, 0);
    if (timer_create(CLOCK_MONOTONIC, &pulse, &timer) == -1) { perror("timer_create"); goto done; }
    timer_created = true;
    const struct itimerspec every_second = { .it_value = {1, 0}, .it_interval = {1, 0} };
    if (timer_settime(timer, 0, &every_second, NULL) == -1) { perror("timer_settime"); goto done; }
    signal_channel = at->chid;
    struct sigaction action = { .sa_handler = request_stop };
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) == -1 || sigaction(SIGTERM, &action, NULL) == -1) {
        perror("sigaction");
        goto done;
    }
    pthread_t thread;
    int error = pthread_create(&thread, NULL, serve_reads, ctp);
    if (error != 0) { errno = error; perror("pthread_create"); goto done; }
    fputs("clock-rm: serving /dev/clock/now\n", stderr);
    status = serve_events(at->chid);
    atomic_store(&stopping, true);
    pthread_join(thread, NULL);

done:
    if (timer_created) timer_delete(timer);
    if (self != -1) ConnectDetach(self);
    if (ctp) dispatch_context_free(ctp);
    if (device != -1) resmgr_detach(dpp, device, _RESMGR_DETACH_ALL);
    if (dpp) dispatch_destroy(dpp);
    name_detach(at, 0);
    return status;
}
