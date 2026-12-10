# QNX Global Hackathon 2026 · Competitive analysis

Sources checked December 10, 2026. Competitor features below come from public pages and linked repositories. Linked video embeds were located. Their footage and runtime results were not independently reproduced. The [official project gallery](https://qnx.devpost.com/project-gallery) was unpublished at review time. None of the counts in this document represent submissions, votes, or standings.

## Stage gates and judging criteria

The submission period runs from November 2, 2026 at 11:00 a.m. ET to **December 15, 2026 at 2:00 p.m. EST (19:00 UTC)**. Judging runs January 15–29, 2027. Stage one screens for viability, fit and meaningful use of QNX 8.0. Stage two weights the following equally. [Official rules §§2, 4, 6](https://qnx.devpost.com/rules).

| Criterion | What the entry should let a judge inspect |
|---|---|
| Technological Implementation | A QNX 8.0 guest, actual secure-event subscriber, resource-manager output, and a replayable event-count oracle |
| Design | A nurse-station view that explains expired inputs, raises and clears technical events, and makes retained-history gaps visible |
| Potential Impact | A specific alarm-delivery integrity problem and consequences of stale input or an inattentive consumer in a synthetic ward |
| Innovation & AI Creativity | Deterministic decisions and explicit recovery trade-offs. The optional host-side handover text generator is outside the alarm path and can be omitted from the demo. |

Requirements from the rules and organizer checklist:

- Submit the actual entry through Devpost before the deadline. Complete every required form field, select a single category, and provide an English project description and testing instructions. Existing projects need significant changes during the submission window and an explanation of those changes. [Official rules](https://qnx.devpost.com/rules) · [Organizer updates and checklist](https://qnx.devpost.com/updates).
- Provide a public GitHub, GitLab or Bitbucket repository with a detectable open-source licence, all sources/assets, and build and run steps identifying QNX version, target and toolchain. The working project must be freely available for judging through the judging period, and the description must identify tangible evidence of QNX 8.0 use. [Official rules](https://qnx.devpost.com/rules) · [Organizer resources](https://qnx.devpost.com/resources).
- Provide a publicly visible YouTube demo under three minutes showing the project functioning on its intended device. Secure permission for any third-party materials or marks in the footage. The organizer confirms Vimeo and self-hosted videos are ineligible. [Official rules](https://qnx.devpost.com/rules) · [Video FAQ in Discussions](https://qnx.devpost.com/forum_topics/45971-demo-video-is-a-vimeo-link-accepted).
- Confirm age of majority, geography and conflict rules for each entrant, authority of the representative if applicable, ownership and permission to use third-party components. Section 3 includes country-specific exclusions. Account-specific submission fields and individual eligibility require owner verification. [Official rules](https://qnx.devpost.com/rules).
- The codelab must teach a task on or for QNX 8.0, be authored during the submission period, and be entered via the designated URL field. The organizer permits an open-source repository and receipt of a cash prize under QNX Everywhere. The organizer also permits presenting test counts about the entrant's own application, while excluding evaluations of QNX-provided software. [Official rules §§6, 8](https://qnx.devpost.com/rules) · [Prize FAQ](https://qnx.devpost.com/forum_topics/45845-is-the-qnx-everywhere-non-commercial-license-compatible-with-receiving-a-hackathon-cash-prize) · [Publication clarification](https://qnx.devpost.com/forum_topics/45882-can-hackathon-entries-publish-latency-measurements-made-on-qnx-8-0).

## Prize eligibility

| Award | USD | What must be established |
|---|---:|---|
| Grand Prize | 10,000 | Eligible working submission meeting §§3–4 |
| Best of Robotics & Medical | 4,000 | Same gates and Robotics & Medical selected |
| Best use of QNX-specific Technologies | 3,500 | Eligible submission with persuasive native-QNX evidence. Capture the secure-event and resource-manager workflow on the submitted commit |
| Best Codelab / Tutorial | 3,500 | Eligible submission, in-window authored walkthrough and tutorial URL. Run from a clean guest to check installation and exercises |

A project may win **one Overall + one Bonus + one Community Choice**. Grand and Robotics & Medical are both Overall. The two $3,500 awards are both Bonus. The maximum cash combination from the four listed awards is **$13,500**. Community Choice has noncash awards. [Official rules §8](https://qnx.devpost.com/rules).

## Public competitor evidence

| Project | Observable engineering and demonstration material | What Vigil still needs to show |
|---|---|---|
| PulseGuard | Three QNX processes on QEMU x86-64. `/dev/vitals`, devctl, generated samples, timer-driven dropout watchdog, three-sample confirmation and held-reply notifications. Repo documents deployment and SSH recovery. Devpost links a video and identifies exact source files. | A short, one-take native workflow with setup, a visible missed-input failure and a separate consumer receiving or recovering event IDs. [Entry](https://devpost.com/software/pulseguard-qx4iml) · [Repo](https://github.com/zynthlabsio/pulseguard-qnx) · [Video](https://www.youtube.com/watch?v=iAJ34wXKq-E) |
| VitalsGuard-RT | Waveforms, sliding QRS detector, scheduled analyzer, priority pulses and a separate watchdog for analyzer heartbeat. Repository describes acknowledgement, escalation, demo and codelab. | Vigil detects a frozen dashboard feed and sensor silence. A daemon/process supervisor and waveform validation are separate capabilities absent from this release. Demonstrate retained-history recovery instead of claiming watchdog equivalence. [Entry](https://devpost.com/software/vitalsguard-rt) · [Repo](https://github.com/Pritahi/vitalsguard-rt) · [Video](https://www.youtube.com/watch?v=2y7aooyxrtA) |
| Phila bedside monitor | Four synthetic beds, NEWS2 including both scales per project materials, QNX control endpoints, SHA-256 chained record, sporadic recorder and reproducibility scripts. Entry links a demo, report and codelab. Their published timing claims were excluded from this comparison. | Vigil has finite volatile history, lacks tamper evidence and implements SpO₂ Scale 1 only. Its positive case is broadcast fan-out and detectable gaps during replay. Capture that behavior in the native client. [Entry](https://devpost.com/software/phila-health-ecosystem-bedside-monitor-prototype-on-qnx-8-0) · [Repo](https://github.com/ebenworks-systems/phila-bedside-monitor-qnx) · [Video](https://www.youtube.com/watch?v=4VBClZ0G-6Y) |
| Vital Monitor | Two threads, native channel, FIFO receiving thread and a scripted dropout/return visible on the guest console. Repo includes boot-image instructions and sample sequence data. | Keep the cold open equally direct. Show one injected failure and a clearly visible recovery before describing the architecture. [Entry](https://devpost.com/software/vital-monitor-first-real-time-app-on-qnx-8-0) · [Repo](https://github.com/jekisihabudin/qnx-vital-monitor) · [Video](https://www.youtube.com/watch?v=qYI3UTVULng) |
| QNX TraceGuard | Diagnostic tool with process inspection, IPC wait graphs and export to JUnit/JSON. Repo includes a scripted illustration of priority inversion. Competes across Overall/Bonus even in a different category. | The lab JSON helps check alarm integrity. Capture effective guest priorities and the application-specific behavior separately. [Entry](https://devpost.com/software/qnx-traceguard-ipc-wait-graph-priority-inversion-auditor) · [Repo](https://github.com/Luando-tester/qnx-traceguard) · [Video](https://www.youtube.com/watch?v=XkmxCWciiho) |
| Lifeline | Public entry describes a rescue arbiter with a working-target demonstration. The linked public repo's root README could not be retrieved via the HEAD URL, so this is page-level evidence only. | Make the public commit and gate commands copy/paste reproducible. [Entry](https://devpost.com/software/lifeline-real-time-rescue-arbiter-on-qnx-os-8-0) · [Linked repo](https://github.com/RobertoVetere/lifeline-kairo) · [Video](https://www.youtube.com/watch?v=2fJn1bg7SzI) |

## Verified differentiators and remaining risks

- A portable C11 engine plus a QNX target boundary. Freshness is independent across measurements and observations. Eight-bed synchronized bursts and mixed-priority closures are reproducible. Host replay verified 96 transitions for the burst and 192 for the double burst, with an explicit 64-event loss for the disconnected history reader. [Fault injection evidence](../submission-final/FAULT_INJECTION_REPORT.md).
- Optional source epoch and sequence distinguish duplicates/old data from fresh arrivals. Legacy input remains supported, with ordering evidence available only on the extended protocol. [Source handling](../../src/core/vitals.c) · [Unit case](../../tests/unit/test_core.c).
- The existing public project page and previous guest runs provide context. Guest behavior of the revised release and a public YouTube video remain release gates. A draft portfolio page does not establish a submitted entry. [Vigil on Devpost](https://devpost.com/software/lookout-40tlk2) · [Historical QNX log](../QNX_RUN.md).

Priorities before submission:

1. Qualify the exact candidate revision on QNX. Run two subscribers during a fault, interrupt one, reconnect from a saved ID and compare the retained range. Record application counts and expose any discontinuity.
2. Run the codelab from a clean guest. Capture the current build, `cat`, bounded subscriber, disconnect cleanup and failure feedback.
3. Record the opening failure and native recovery, then fill the gated public links and confirm category, eligibility and acceptance of the submitted form.
4. Keep independent watchdogs, persistent journalling, device-level multi-source identity and broader NEWS2 support outside the claims for this release.
