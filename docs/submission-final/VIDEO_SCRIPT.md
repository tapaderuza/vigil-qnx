# Video script and storyboard · 2:30 target

Record the native segments only after qualifying the exact public candidate commit. The YouTube video must be public, under three minutes and show the app functioning on the intended QNX target. Use English captions and only permitted audio and third-party material. Keep timing traces and benchmark figures out of the capture. [Official rules](https://qnx.devpost.com/rules).

| Time | Picture, overlay and action | Narration |
|---|---|---|
| 0:00–0:17 | **QNX 8.0 · synthetic patients.** Cold open on a probe feed being stopped. Show SpO₂ disappear, NEWS2 become unavailable and the technical alarm arrive in `vigil-watch`. Show the guest and candidate revision in a lower third. | “The probe just stopped sending. Its old reading disappears, the score becomes unavailable, and the subscriber gets a technical alarm. A patient monitor is only as trustworthy as its alarm delivery.” |
| 0:17–0:39 | Same native take. Restore the source. Show the technical alarm clear and the subscriber's sequence move forward. | “When the feed returns, Vigil can judge the reading again. The event record shows both changes, so the operator can tell what happened.” |
| 0:39–1:10 | **Host · synthetic replay.** Alarm Integrity Lab, rollover scenario. Two bursts, reader disconnected. Jump to the reconnect and point to 128 retained and 64 overwritten. | “In this repeatable replay, eight beds produce two bursts. A disconnected reader returns after 192 transitions. It gets the last 128 records and an explicit gap of 64. Here the actual C engine runs with synthetic inputs on a host.” |
| 1:10–1:40 | **QNX 8.0 · synthetic patients.** Show `cat /dev/vigil/events` and two native subscribers during a live fault or verified native recovery. Add three simple arrows for timer, engine and reader. | “QNX supplies the timer pulse, the message boundary and the secure wakeup. The daemon owns the alarm decisions. Each subscriber uses the same numbered history and can ask for what it has missed.” |
| 1:40–2:08 | **QNX 8.0 · codelab.** Show `cat /dev/clock/now`, then `clock-watch -n 3` receiving three updates on the guest. | “The codelab starts with a clean guest and teaches the same pattern in a small clock service. Open the device, subscribe to an event, then follow the callback through the code.” |
| 2:08–2:30 | Candidate repo, quickstart and tutorial. Caption synthetic demo, in-memory history and prototype. | “The repository includes the scenarios, expected transitions and qualification commands. Vigil is a prototype for synthetic data. You can run the replay and inspect the evidence yourself.” |

## Capture list

1. Guest console with `uname -a`, revision and confirmed build route for the candidate.
2. Live probe-off, stale field, unavailable NEWS2, new technical sequence ID and recovery from the same run.
3. Two functioning native consumers and a cursor replay with its visible gap, once confirmed.
4. Isolated host Lab at rollover with the provenance label and both counts. Capture is available from the validated host UI.
5. Clean-guest codelab build and three delivered updates followed by clean exit.
6. Final public repository and codelab URL. Check captions and YouTube public visibility unauthenticated after approval.

If a shot is unavailable, adjust the narration and keep the evidence label. Guest footage is a submission requirement.
