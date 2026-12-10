/*
 * Vigil - bed state, alarm engine, event ring and renderers.
 *
 * Alarm model, after the concepts of IEC 60601-1-8 (alarm systems in medical electrical equipment):
 *  - three priorities: HIGH (immediate response), MEDIUM (prompt response), LOW (awareness);
 *  - a *condition delay*: a limit must stay violated for `onset` before the alarm is raised, so a
 *    single noisy sample never wakes a nurse, and a *release delay* before it is lowered;
 *  - *technical* alarms are separate from physiological ones: when a sensor stops delivering (or a
 *    whole bed goes silent) the monitor says so and stops judging that value, because showing the
 *    last known number as if it were current is the dangerous failure;
 *  - an audio *pause* silences the sound for a fixed time but never the visual indication.
 *
 * Portable, allocation-free C11. Vigil is a software exercise, not a medical device.
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef VG_ALARMS_H
#define VG_ALARMS_H

#include <stddef.h>
#include <stdint.h>

#include "vitals.h"

typedef enum { VG_LVL_NONE = 0, VG_LVL_LOW = 1, VG_LVL_MEDIUM = 2, VG_LVL_HIGH = 3 } vg_level_t;
const char *vg_level_name(vg_level_t l);

enum { VG_SRC_NEWS2 = VG_PARAM_COUNT, VG_SRC_SENSOR, VG_SRC_OFFLINE, VG_SRC_COUNT };
const char *vg_src_name(int src);

/*
 * The two observations NEWS2 needs besides the five vital signs. They are tracked like parameters
 * (their own delivery time, their own expiry) and share the bit positions of stale_mask after them.
 */
enum { VG_OBS_ACVPU = VG_PARAM_COUNT, VG_OBS_O2, VG_OBS_COUNT };
const char *vg_obs_name(int i);   /* names for stale_mask bits 0..VG_OBS_COUNT-1: HR SpO2 RR SBP TEMP ACVPU O2 */

/* ------------------------------------------------------------------- configuration */

typedef struct {
    double low_med, low_high;   /* value below low_med -> MEDIUM, below low_high -> HIGH */
    double high_med, high_high; /* value above high_med -> MEDIUM, above high_high -> HIGH */
} vg_limits_t;

typedef struct {
    vg_limits_t lim[VG_PARAM_COUNT];
    uint64_t    onset_ms;   /* a violation must persist this long before the alarm is raised */
    uint64_t    clear_ms;   /* and the value must stay back in range this long before it is lowered */
    uint64_t    sensor_ms;  /* a parameter older than this is a sensor problem, not a value */
    uint64_t    offline_ms; /* a bed with no frame for this long is offline */
    uint64_t    pause_ms;   /* duration of an audio pause */
    uint64_t    news2_clear_ms; /* an aggregate score is only lowered after this long (it is not a per-second value) */
} vg_alarm_cfg_t;

void vg_alarm_cfg_default(vg_alarm_cfg_t *c);
/* "hr_high_med 120", "spo2_low_high 88", "onset_s 3", "clear_s 5", "sensor_s 5", "offline_s 10", "pause_s 120". */
int  vg_alarm_cfg_apply(vg_alarm_cfg_t *c, const char *line, char *err, size_t errlen);

/* -------------------------------------------------------------------------- beds */

typedef struct {
    uint8_t  seen;
    uint64_t t_frame_ms;         /* last frame of any kind */
    double   v[VG_PARAM_COUNT];
    uint8_t  known[VG_PARAM_COUNT]; /* delivered at least once: only these can raise a sensor alarm */
    uint8_t  has[VG_PARAM_COUNT];
    uint64_t t_v[VG_PARAM_COUNT];
    char     acvpu;
    int8_t   o2;
    uint64_t t_acvpu_ms;         /* when consciousness was last delivered; its own clock */
    uint64_t t_o2_ms;            /* when the oxygen flag was last delivered; its own clock */
    uint32_t epoch, sequence;
    uint8_t awaiting; /* known observations still awaiting a value in this epoch */
    uint32_t frames;
} vg_bed_t;

typedef struct {
    vg_bed_t bed[VG_MAX_BEDS];
    uint64_t duplicate_frames, old_frames, skipped_sequences, source_restarts;
} vg_beds_t;

void vg_beds_init(vg_beds_t *b);
void vg_beds_apply(vg_beds_t *b, const vg_sample_t *s, uint64_t now_ms);

/* ------------------------------------------------------------------------ engine */

typedef struct { vg_level_t level, cand; uint64_t cand_since, ok_since; uint8_t ok_active; } vg_src_state_t;

typedef struct {
    vg_alarm_cfg_t cfg;
    vg_src_state_t st[VG_MAX_BEDS][VG_SRC_COUNT];
    uint32_t       epoch[VG_MAX_BEDS];
    uint64_t       seq;
    uint64_t       pause_until_ms;
    /*
     * Noisy episodes: a physiological violation that went back in range before its onset delay ran
     * out (counted once per bed and engine cycle, even when it touched several sources). Each one is an
     * alarm a monitor without a confirmation delay would have sounded.
     */
    uint64_t       ridden_out;
} vg_engine_t;

void vg_engine_init(vg_engine_t *e, const vg_alarm_cfg_t *cfg);
void vg_engine_pause_audio(vg_engine_t *e, uint64_t now_ms);   /* start an audio pause */
void vg_engine_resume_audio(vg_engine_t *e);

typedef struct {
    uint8_t    seen, online;
    uint32_t   age_ms;
    uint8_t    valid[VG_PARAM_COUNT];
    double     v[VG_PARAM_COUNT];
    char       acvpu;       /* last delivered value; use acvpu_valid before trusting it */
    int8_t     o2;          /* last delivered value; use o2_valid before trusting it */
    uint8_t    acvpu_valid, o2_valid;   /* delivered, and not older than sensor_ms */
    vg_news2_t news2;       /* news2.valid is 0 unless all five vitals, ACVPU and O2 are valid */
    vg_level_t src_level[VG_SRC_COUNT];
    uint8_t    stale_mask;  /* parameters and observations (bit VG_OBS_*) that were known but are no longer delivered */
    vg_level_t level;       /* highest of the sources */
    uint8_t    audible;     /* level > 0 and audio not paused */
} vg_bed_view_t;

typedef struct {
    uint64_t      seq, t_ms;
    vg_bed_view_t bed[VG_MAX_BEDS];
    uint32_t      n_high, n_medium, n_low; /* beds by highest level */
    uint64_t      ridden_out;  /* copy of vg_engine_t.ridden_out: noisy violations that never became alarms */
    vg_level_t    highest;
    uint8_t       audio_paused;
    uint32_t      pause_remaining_s;
    /* Health counters, filled by the daemon. */
    uint64_t cycles, overruns, samples, bad_frames, notification_failures;
    uint64_t duplicate_frames, old_frames, skipped_sequences, source_restarts;
    uint32_t period_us, last_cycle_us, max_cycle_us, last_latency_us, max_latency_us, subscribers;
} vg_picture_t;

/*
 * One change of an alarm level. since_ms is when the condition behind it first appeared (the start of
 * the onset or release delay), so decided-time minus since_ms is the intentional confirmation delay
 * of IEC 60601-1-8 style alarms, which is a different thing from how long the already decided
 * transition then takes to reach a consumer.
 */
typedef struct { uint8_t bed, src, from, to; uint64_t since_ms; } vg_transition_t;

/* Every bed and source can change level in the same cycle, so this is the largest number one vg_engine_step() can
 * report. Callers size their buffer with it; a smaller one silently drops the excess transitions. */
#define VG_MAX_TRANSITIONS (VG_MAX_BEDS * VG_SRC_COUNT)

uint32_t vg_engine_step(vg_engine_t *e, const vg_beds_t *beds, uint64_t now_ms, vg_picture_t *pic,
                        vg_transition_t *trans, uint32_t max_trans);

/* ------------------------------------------------------------------------ events */

#define VG_EVENT_RING 128
#define VG_EVENTS_FROM_NOW UINT64_MAX

typedef struct {
    uint64_t seq, t_ms;
    uint8_t  bed, src, from, to;
    float    value;   /* the triggering value (NEWS2: the score) */
    uint8_t  value_ok;
    /*
     * Delivery trace. cond_ms comes from the engine (see vg_transition_t.since_ms). The two *_ns stamps
     * are written by the daemon with its monotonic clock, so a consumer on the same machine can
     * subtract its own receive time: t_decided_ns right after the engine decided the transition,
     * t_notified_ns right after the subscribers were notified. Zero when no daemon stamped them.
     * Events decided in the same engine cycle share t_decided_ns: that is how a batch is recognised.
     */
    uint64_t cond_ms;
    uint64_t t_decided_ns, t_notified_ns;
} vg_event_t;

typedef struct { vg_event_t ev[VG_EVENT_RING]; uint64_t next_seq; } vg_events_t;

void     vg_events_init(vg_events_t *r);
void     vg_events_push(vg_events_t *r, uint64_t t_ms, const vg_transition_t *tr, uint32_t n,
                        const vg_picture_t *pic);
/* Stamp the n events starting at first_seq (as returned by r->next_seq before the push). A zero stamp leaves that field alone. */
void     vg_events_stamp(vg_events_t *r, uint64_t first_seq, uint32_t n, uint64_t t_decided_ns, uint64_t t_notified_ns);
uint32_t vg_events_since(const vg_events_t *r, uint64_t since_seq, vg_event_t *out, uint32_t max,
                         uint64_t *lost);

/* ---------------------------------------------------------------------- renderers */

size_t vg_render_beds(const vg_picture_t *p, char *buf, size_t len);
size_t vg_render_alarms(const vg_picture_t *p, const vg_alarm_cfg_t *c, char *buf, size_t len);
size_t vg_render_stats(const vg_picture_t *p, char *buf, size_t len);
size_t vg_render_config(const vg_alarm_cfg_t *c, char *buf, size_t len);
size_t vg_render_events(const vg_event_t *ev, uint32_t n, char *buf, size_t len);
size_t vg_render_json(const vg_picture_t *p, const vg_alarm_cfg_t *c, char *buf, size_t len);

#endif /* VG_ALARMS_H */
