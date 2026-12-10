# Vigil · A patient-monitor alarm engine for QNX 8.0

- **Category** Robotics & Medical
- **Repository** https://github.com/tapaderuza/vigil-qnx/tree/hackathon/alarm-integrity
- **Codelab** https://github.com/tapaderuza/vigil-qnx/blob/hackathon/alarm-integrity/docs/CODELAB.md
- **Demo video** Pending public YouTube URL after recording on the candidate guest and owner approval.

## Inspiration

A patient monitor is only as trustworthy as its alarm delivery. Vigil demonstrates how QNX can preserve alarm integrity when sensors fail, traffic increases and multiple synthetic patients deteriorate simultaneously.

On a busy ward, the operator needs to distinguish a stable reading from a broken feed and a quiet alarm from a missing delivery. We built Vigil to make those distinctions visible.

## What it does

Vigil tracks eight synthetic beds. It checks incoming UDP frames, applies timed confirmation and hysteresis, and raises distinct physiological and technical alarms. An expired observation is removed from the live display. If a NEWS2 input is unavailable, the score is unavailable. The sequenced input format rejects duplicate and old measurements without renewing their freshness.

Every decided transition enters a numbered history. A subscriber woken by a QNX secure event can fetch records after its last cursor. When a subscriber comes back too late, Vigil returns the retained suffix and reports the gap explicitly. The Alarm Integrity Lab lets reviewers reproduce this with the real C core and portable history readers. In its double-burst scenario, the engine produces 192 expected transitions. The reconnecting reader recovers 128 and reports that 64 were overwritten.

## How we use QNX 8.0

On the target, a kernel timer pulse drives the engine even when the UDP feed goes silent. Synchronous QNX IPC funnels updates through one decision owner. A subscriber registers its own pulse event. When an alarm changes, the daemon delivers that event and the subscriber fetches the transition list. A resource manager exposes current alarms, events and configuration under `/dev/vigil`. Fixed-priority scheduling is configured for the daemon roles, snapshot readers use a priority-inheriting mutex, and the daemon drops and locks selected process-manager abilities after setup.

Review `src/qnx/vigild.c`, `src/qnx/ipc.c`, `src/qnx/resmgr.c`, `src/qnx/privs.c` and `tools/vigil_watch.c`. The repository records earlier QNX 8.0 x86-64 guest runs in `docs/QNX_RUN.md`. The revised host scenarios, exact expectations, and native qualification commands are in `docs/submission-final/`.

## What we learned

Treating a pulse as a wakeup instead of the alarm record lets a reader catch up after delays. A finite history still has a boundary, and a useful alarm interface has to show where it is. Separating ingest from decisions also lets us reason about stale, skipped and overwritten data independently.

## Try it

Run `make test integrity-lab` on a Linux host with the repository's test requirements installed, then serve `out/alarm-lab`. The Lab labels its synthetic inputs and host-executed evidence. The five-minute judge quickstart includes the QNX 8.0 SDP x86-64 toolchain path, native resource-manager checks and subscriber scenario. The standalone clock codelab takes newcomers through a POSIX-style device, timer pulses and secure events.

Vigil uses synthetic data only. It is an engineering prototype without clinical validation or medical-device certification. History is volatile, NEWS2 uses SpO₂ Scale 1, and the demo has no audible hardware output.

## Before pasting

Pin the codelab URL to the qualified commit before editing the entry. Add the public YouTube video and verified guest evidence for that revision. Confirm the category, account fields and application ownership with the entrant.
