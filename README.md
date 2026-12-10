# Vigil: a patient-monitor alarm engine for QNX 8.0

Vigil is a synthetic patient-monitor alarm engine for QNX 8.0. It follows eight beds, distinguishes expired input from a live reading, and gives alarm consumers a numbered history they can resume. If a reader falls behind the history capacity, Vigil exposes the gap.

**QNX Global Hackathon · Robotics & Medical.** Engineering prototype for synthetic data, without clinical validation or medical-device certification.

[Five-minute judge quickstart](docs/submission-final/JUDGE_QUICKSTART.md) · [Judging evidence](docs/submission-final/JUDGING_EVIDENCE.md) · [QNX clock codelab](docs/CODELAB.md)

## Reproduce the alarm integrity demo

```sh
python3 -m pip install -r requirements-dev.txt
make test integrity-lab
python3 -m http.server 8765 --bind 127.0.0.1 --directory out/alarm-lab
```

Open <http://127.0.0.1:8765/> and select **Disconnected reader and history rollover**. Choose **Reconnect at end** and move the slider to the end. The replay's expected and observed records, retained suffix and explicit gap are all available as JSON. This view runs on a host using the compiled C core and portable history readers. See [the fault report](docs/submission-final/FAULT_INJECTION_REPORT.md) for the separation between portable observations and guest verification.

## What it does

* Reads frames of vital signs per bed (heart rate, SpO2, respiration, blood pressure, temperature,
  consciousness, oxygen) over UDP, with checksums, in a small NMEA-style protocol.
* Raises **alarms by priority** (HIGH, MEDIUM, LOW), after the concepts of IEC 60601-1-8: a condition
  must persist before the alarm is raised (so one noisy sample never wakes a nurse), and must stay
  clear before it is lowered, with value hysteresis so a reading hovering on a limit cannot flicker.
* **Rides out noise and counts it.** A value that crosses a limit and goes back before the confirmation delay runs
  out is a *noisy reading ridden out*: an alarm a monitor without the delay would have sounded. The count is in
  `/dev/vigil/stats` (`noisy_alarms_ridden_out`), the JSON and the dashboard. In the synthetic `ward` scenario: 77
  ridden out, 11 alarms raised.
* Writes the **shift handover** (`tools/handover.py`): a bed-by-bed note made from the alarm log, optionally
  reworded by a language model (`--ai`, host only, `ANTHROPIC_API_KEY`). Code extracts the facts and checks
  the model's text: a number or bed that is not in the log, or any advice, and the AI wording is discarded.
  `python3 sim/vigil_sim.py generate ward | out/host/vg-replay 2>&1 | python3 tools/handover.py --events -`
* Computes the **NEWS2** early warning score (Royal College of Physicians, 2017) using **SpO2 scale 1**
  (the scale for patients without hypercapnic respiratory failure; scale 2 is not implemented). If a needed value
  (including consciousness or oxygen) is missing or older than the freshness limit, NEWS2 is shown as
  *not calculable*, never as a number. In the bundled `deterioration` scenario the first NEWS2 alarm comes 206 s
  (3 min 26 s, simulated time) before the first single-value alarm: 531.1 s against 737.1 s.
* Treats **technical faults separately**: a probe that falls off, or a bed that goes silent, raises a
  technical alarm and the affected value stops being judged. Each value expires on its own clock (default 5 s),
  and the dashboard marks its own readings *historic* if vigild stops answering or stops advancing.
* **Audible state and pause.** Vigil does not produce sound. It exposes whether an alarm is *audible* and lets
  an operator pause that state for a fixed time; the visual indication never pauses. A real speaker or
  nurse-call output is left to the integrator.

## Why QNX 8.0

A QNX timer pulse drives the alarm owner independently of incoming samples. Native synchronous IPC delivers parsed frames and controls to that owner. Secure events wake consumers independently, while retrieval by sequence reconciles the actual records. Resource managers expose queryable device paths, the snapshot mutex requests priority inheritance, and the daemon locks a set of process-manager abilities after setup. See the [architecture and evidence table](docs/submission-final/JUDGING_EVIDENCE.md) for source locations and verification status.

## No AI in the alarm path, on purpose

Alarms that wake a nurse must be explainable and repeatable, so Vigil decides with published rules (IEC 60601-1-8 alarm concepts and the NEWS2 score), never with a model. Every alarm traces back to the value, the limit and the delay that caused it, and the same input always gives the same alarms.

## Repository map

* `src/core/`: portable C11, no allocation, no QNX dependency (frame decoding, NEWS2, alarm engine,
  event ring, renderers). Built with gcc for tests and with `qcc` for QNX.
* `src/qnx/`: the QNX-only part (daemon, resource manager, ingest, HTTP) and the message protocol.
* `tools/`: `vigil-ctl` and `vigil-watch` (native QNX clients), `vg-replay` (run the engine over a recorded stream).
* `sim/`: synthetic patient simulator and the pytest scenario suite.
* `web/index.html`: the bedside dashboard, compiled into the daemon.
* `docs/CODELAB.md`: tutorial, *Your first QNX resource manager and secure events*.

## Build and run

```bash
sudo bash scripts/setup-wsl.sh     # Ubuntu 24.04 / WSL2: gcc, QEMU, pytest
make test                           # C, loopback UDP, Python scenarios and dashboard freshness
source ~/qnx800/qnxsdp-env.sh       # QNX SDP 8.0 (free, QNX Everywhere)
make qnx                            # qcc -Vgcc_ntox86_64 ; QNX_ARCH=aarch64le for the Pi
bash scripts/qnx-demo.sh ward       # boots QNX in QEMU, runs the tests ON QNX, streams a ward
```

On the target:

```sh
vigild -f &                         # engine + resource manager + ingest (UDP 10120) + HTTP 8080
cat /dev/vigil/alarms               # active alarms by priority
vigil-watch                         # live alarm feed driven by kernel pulses
vigil-ctl pause                     # audio pause (visual alarms stay)
slog2info -b vigil                  # audit trail
```

Feed it with `python3 sim/vigil_sim.py send ward --host <vm-ip> --speed 20`.

## Historical QNX 8.0 verification

Earlier revisions are recorded in [the guest run log](docs/QNX_RUN.md): built with `qcc` (`-Werror`), all 149 core checks executed on QNX, the `ward`
scenario streamed over UDP, a flood with corrupt frames, live configuration through the resource manager.
Running the host tests on the target also exposed a real platform difference: `strtod("36.8")` on
QNX 8.0 is one ulp above the compiler's literal. Vigil normalises vital signs to one decimal, so
decisions are identical on every platform.

## Delivery measurement

`docs/DELIVERY.md` describes how to measure the time from a decided alarm transition to its reception by
`vigil-watch` (`scripts/qnx-delivery.sh`). Mixed QNX timing traces stay private. The [organizer clarification](https://qnx.devpost.com/forum_topics/45882-can-hackathon-entries-publish-latency-measurements-made-on-qnx-8-0) allows results about the entrant's own software.

## Input and recovery contract

Legacy frames are `$VGVIT,bed,hr,spo2,rr,sbp,temp,acvpu,o2*HH`. For a sequenced source append `,epoch,sequence` before the checksum. Use positive 32-bit integers, a single producer per bed and an increasing epoch when a producer restarts. After accepting a sequenced frame for a bed, the daemon rejects older epochs and legacy frames for that bed. `/dev/vigil/stats` exposes duplicate, old and skipped-ID counts. The checksum does not authenticate a source.

Use `vigil-watch -s LAST_SEQ` to resume within the current daemon lifetime. It reports overwritten events and outputs the remaining records with their IDs. Rebuild and deploy the daemon and CLI clients together because the native reply layout changed. See [known limitations](docs/submission-final/KNOWN_LIMITATIONS.md).

## Licence

MIT (see `LICENSE`). QNX and related marks belong to BlackBerry Limited; this project is independent
and not affiliated with or endorsed by BlackBerry or QNX. NEWS2 is published by the Royal College of
Physicians; IEC 60601-1-8 is referenced only for its published concepts.
