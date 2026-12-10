# Devpost submission text and video script (QNX Global Hackathon)

> Earlier draft. See the [candidate materials](submission-final/DEVPOST_FINAL.md) for the current text and release gates.

Category to select: **Robotics & Medical**. Also tick the bonus prizes that apply: *Best use of
QNX-specific technologies* and *Best Codelab/Tutorial* (URL of the codelab: docs/CODELAB.md published).

Do not publish latency numbers as QNX benchmark claims until the organisers answer the licence question in
the forum thread "Can hackathon entries publish latency measurements made on QNX 8.0?". The text below
contains no measured timing figures.

## Project name

Vigil: a patient-monitor alarm engine for QNX

## Tagline

A ward alarm engine on QNX 8.0 that stays quiet through the noise and speaks up minutes earlier when a patient is really getting worse.

## Description (paste into the story box)

### Inspiration

Picture a night shift: one nurse, a corridor of beds, and monitors that beep every time a patient coughs or a
finger moves on a probe. After enough false alarms, people stop running. Alarm fatigue is a well-documented hazard
on hospital wards for exactly that reason, and it means the one alarm that matters (the patient in bed 1 who has
been quietly getting worse for an hour) can arrive late or be ignored.

So the job is three things at once. Stay quiet through noise. Speak up early, and loudly, when a patient is really
declining. And never lie: a monitor that keeps showing the last reading after a probe has fallen off looks calm
while nobody is being watched. That combination of timing, restraint and honesty is exactly what a real-time
operating system is for, so we built a ward alarm engine on QNX 8.0.

### What it does

Vigil reads vital-sign frames for every bed (heart rate, SpO2, respiration, blood pressure, temperature,
consciousness, oxygen) over UDP, checks them, and raises alarms with the concepts a safety-critical system uses.

* **Priorities and delays.** HIGH, MEDIUM and LOW alarms after the concepts of IEC 60601-1-8. A limit must stay
  violated for a few seconds before an alarm is raised, so one noisy sample never wakes a nurse, and the value must
  stay back in range before it is lowered, with hysteresis so a reading hovering on a limit cannot flicker.
* **Quiet through noise, and it shows its work.** Every time a value crosses a limit but goes back before the
  confirmation delay runs out, Vigil counts a noisy reading ridden out: an alarm a monitor without the delay would
  have sounded. In the bundled synthetic `ward` scenario (six beds, about 19 minutes of simulated time) the engine
  rode out 77 noisy readings and raised 11 alarms, every one of them for a real decline, desaturation, fault or
  silent bed. The count is in `/dev/vigil/stats`, in the JSON and on the dashboard.
* **Shift handover, worded by AI and checked by code.** At the end of a shift `tools/handover.py` turns the
  engine's alarm log into a bed-by-bed handover note. Plain code extracts the facts (bed, parameter, level,
  value, minute); a language model may only reword them. Its answer is checked before anyone sees it: every
  number and bed must be in the log and it may not give advice. Anything else is thrown away and the
  rule-based note is used instead. The model runs on the host, never on the QNX target, and never decides an
  alarm. Tested with a stand-in model that tries to invent a value, a bed and advice: all three are caught.
* **NEWS2 early warning score (SpO2 scale 1).** In the bundled simulated `deterioration` scenario the first NEWS2 alarm
  comes 3 min 26 s (206 s of simulated time) before the first single-value alarm. If a needed value is missing or
  expired, NEWS2 is shown as not calculable instead of a number.
* **Honest about faults.** A probe that falls off, or a bed that goes silent, raises a technical alarm and the
  affected value stops being judged. Each value expires on its own clock (5 s by default); the dashboard marks its readings historic when the daemon stops answering.
* **Audible state and pause.** Vigil does not play sound; it exposes whether an alarm is audible and lets an operator pause
  that state for a fixed time. The visual alarm stays.

It is shown three ways: a quiet bedside dashboard, plain files under /dev/vigil, and a live feed driven by
kernel pulses.

### How it uses QNX 8.0 (where to look)

* **Timer pulse and a SCHED_FIFO engine** (`src/qnx/vigild.c`, `on_tick`, `main`): the alarm engine wakes on a kernel
  timer pulse and measures its own wake latency and cycle time on every cycle.
* **Message passing as the only synchronisation** (`vigild.c`, `ipc.c`, `vigil_ipc.h`): the engine owns the decision state and
  is fed by messages (one priority-inheriting mutex guards the published snapshot that readers copy). The ingest thread, at a lower priority, decodes the network feed and MsgSends one message per valid
  frame, so a flood of garbage costs the engine almost nothing and is preempted by every timer pulse.
* **Secure events** (`tools/vigil_watch.c`, `handle_subscribe`): a nurse-station client registers a pulse with
  MsgRegisterEvent and the engine fires it with MsgDeliverEvent when an alarm changes. No polling, and only the
  daemon can trigger it.
* **Resource manager** (`src/qnx/resmgr.c`): `cat /dev/vigil/alarms`, and
  `echo "hr_high_med 110" > /dev/vigil/config` changes a limit live; an invalid limit is rejected.
* **Priority-inheriting mutex, slog2, mlockall** for bounded readers, an audit trail of every alarm, and no page faults.

### How we built it

The decision logic (frame decoding, NEWS2, the alarm engine) is portable C11 with no allocation and no QNX
dependency, so the same sources run in 156 unit checks on a PC and on QNX. A simulator generates synthetic
patients (a gradual decline, an acute desaturation, a probe fault, a silent bed, a busy ward) and 45 regression
tests, plus 11 tests for the dashboard's freshness logic assert what a clinician would expect. The QNX layer is a thin set of threads around that core.

### Challenges and what running on the target taught us

Running the host tests on the target exposed a real platform difference: on QNX 8.0, strtod("36.8") returns a value
one ulp above the compiler literal, so an exact comparison that passes on a PC failed on the device. We now
normalise every vital sign to one decimal, so decisions are identical everywhere, and kept the test as a guard.
Other lessons: alarms need hysteresis in value and in time or they flicker; and technical alarms must end the
moment their cause does, while physiological alarms should wait.

### What is next

Serial and HL7 input, a nurse-call integration through the secure-event channel, QNX security policies for the
daemon, and a Raspberry Pi 5 build with a real SpO2 sensor.

### Built with

C11, QNX SDP 8.0 (qcc), QNX Neutrino message passing, resource managers, slog2, Python 3, pytest, HTML.

### Safety note

Illustrative software with synthetic patients. It is not a medical device and must not be used for patient care.

## Fields to fill on the form

* Public repository URL: (the new repository; MIT licence in the root).
* Build and run instructions: README, section Build and run (QNX SDP 8.0, target QEMU x86_64, qcc gcc_ntox86_64).
* Evidence of QNX use: `src/qnx/vigild.c`, `resmgr.c`, `ipc.c`, `tools/vigil_watch.c`, the Makefile target `qnx`,
  `docs/QNX_RUN.md`, and the demo in the video.
* Video: YouTube, public, under 3 minutes, no third-party trademarks or copyrighted music.
* Codelab URL: the published `docs/CODELAB.md`.

## Video script

See `docs/DEMO.md`: the 2-minute script with each scene labelled HOST, REPLAY or QNX, the capture steps and the four gallery captions. The video is not recorded yet.
