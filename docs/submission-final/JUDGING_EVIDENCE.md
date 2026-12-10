# Judging evidence

## QNX application architecture

```mermaid
flowchart LR
    UDP["Synthetic UDP sources"] --> R["Ingest · configured FIFO 20<br/>datagram validation"]
    R -->|"MsgSend / MsgReply"| E["Engine · configured FIFO 40<br/>bed state, freshness, NEWS2, alarm decisions"]
    T["CLOCK_MONOTONIC timer"] -->|"SIGEV_PULSE"| E
    E --> A["128-record event ring"]
    E -->|"copy under PI mutex"| S["Published snapshot"]
    S --> M["Resource manager · configured FIFO 25"]
    S --> I["HTTP · configured FIFO 10"]
    M --> D["/dev/vigil/*"]
    M -->|"configuration MsgSend"| E
    I --> B["Live bedside dashboard"]
    C["vigil-watch"] -->|"register, subscribe and fetch by sequence"| E
    E -->|"MsgDeliverEvent → pulse"| C
    E --> G["slog2"]
```

The timing-critical state has one owner. QNX's kernel couples receive, reply and pulse semantics at the service boundary. The portable core lets a reviewer reproduce the decision path on a host. The live boundary depends on QNX-specific primitives for the submitted implementation. No OS comparison was run. The isolated Lab replays application data using the C engine and its event ring.

| QNX mechanism | Application requirement | Inspect and reproduce |
|---|---|---|
| `timer_create`, `SIGEV_PULSE`, `MsgReceive` | Keep freshness and confirmation processing active when UDP is quiet | [Engine loop](../../src/qnx/vigild.c) and [sensor-to-offline scenario](FAULT_INJECTION_REPORT.md). Host reproduces decisions. Exercise live on guest |
| `SCHED_FIFO`, PI mutex | Keep priority intent explicit and allow priority inheritance during the snapshot copy | [Start-up and snapshot code](../../src/qnx/vigild.c). Observe effective priorities on guest under load. This branch has syntax evidence |
| `MsgSend`, `MsgReceive`, `MsgReply` | Serialize state changes through one owner and validate fixed-size client requests | [Protocol](../../src/qnx/vigil_ipc.h) · [Receiver](../../src/qnx/vigild.c). Current guest error-path execution pending |
| `MsgRegisterEvent`, `MsgDeliverEvent` | Notify sleeping readers without requiring a synchronous acknowledgement. Drain records by sequence | [Client](../../tools/vigil_watch.c) · [Guest smoke runner](../../tools/qnx_watch_smoke.py) · [portable history test](FAULT_INJECTION_REPORT.md) |
| `resmgr_attach`, `iofunc_*` | Make inspection and operator writes available through normal device operations | [Resource manager](../../src/qnx/resmgr.c) · [tutorial](../CODELAB.md) · [previous guest log](../QNX_RUN.md) |
| `procmgr_ability` | Deny and lock selected daemon privileges after component setup, then require a spawn-denial self-test | [Ability list](../../src/qnx/privs.c) · [previous guest log](../QNX_RUN.md). Candidate denial test pending |
| `slog2`, `mlockall` | Track production of alarm transitions and request memory locking | [Daemon setup and event logging](../../src/qnx/vigild.c). Verify capability result and capture application events privately first |

## Claim-to-evidence bridge

| Claim | Evidence |
|---|---|
| Bad/old input cannot renew freshness in sequenced mode | [Unit tests](../../tests/unit/test_core.c), [real Linux loopback](../../tests/integration/udp.c), [source-epoch rule](../../src/core/alarms.c) |
| The demo catches high-volume transitions across eight beds and a known recovery gap | [Case definitions and oracle](../../tools/integrity_lab.py), `out/alarm-lab/results.json`, [fault report](FAULT_INJECTION_REPORT.md) |
| The actual project has run on QNX 8.0 historically | [Existing guest record](../QNX_RUN.md) and [delivery notes](../DELIVERY.md). Updated guest build remains a gate |
| Project is reproducible and helps new QNX developers | [Five-minute quickstart](JUDGE_QUICKSTART.md) and [step-by-step clock tutorial](../CODELAB.md) |
