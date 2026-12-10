#!/usr/bin/env python3
"""Build a self-contained synthetic lab from executing the actual Vigil C core."""
from collections import Counter
import json
from pathlib import Path
import random
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "sim"))
import vigil_sim as sim

SEED = 4242
SOURCES = ("HR", "SpO2", "RR", "SBP", "TEMP", "NEWS2")
BURST_LEVELS = ("HIGH", "HIGH", "HIGH", "HIGH", "MEDIUM", "HIGH")


def link_fault():
    rnd = random.Random(SEED)

    def wire(seq, epoch=1, spo2=98):
        body = sim.frame(1, 72, spo2, 14, 122, 36.8, "A", 0)[1:].split("*")[0]
        body += f",{epoch},{seq}"
        return f"${body}*{sim.checksum(body)}"

    rows = [(0 if seq == 1 else 1000, wire(seq)) for seq in (1, 2)]
    rows += [(2000, wire(2)), (2000, wire(1))]
    for _ in range(250):
        line = wire(3)
        digit = str((int(line[-1], 16) + rnd.randint(1, 9)) % 10)
        if digit == line[-1]:
            digit = "A" if digit != "A" else "0"
        rows.append((2000, line[:-1] + digit))
    rows += [(2100, wire(3)[:-1]), (13000, wire(5, spo2=None)), (14000, wire(6)),
             (15000, wire(1, epoch=2, spo2=None)), (16000, wire(2, epoch=2))]
    expected = [(1, "SENSOR", "NONE", "MEDIUM"), (1, "SENSOR", "MEDIUM", "NONE"),
                (1, "OFFLINE", "NONE", "MEDIUM"), (1, "SENSOR", "NONE", "MEDIUM"),
                (1, "OFFLINE", "MEDIUM", "NONE"), (1, "SENSOR", "MEDIUM", "NONE"),
                (1, "SENSOR", "NONE", "MEDIUM"), (1, "SENSOR", "MEDIUM", "NONE")]
    phases = [(0, "Source online"), (2000, "Duplicate, reordered and corrupt frames injected"),
              (6100, "Readings expired"), (11100, "Bed offline"), (13000, "Source returns with SpO₂ missing"),
              (14000, "SpO₂ restored"), (15000, "New source epoch, SpO₂ missing"),
              (16000, "All observations restored")]
    return rows, expected, phases


def burst(saturate):
    rows = list(sim.events(sim.SCENARIOS["burst8"](), SEED))
    expected = [(bed, src, "NONE", level) for bed in range(1, 9) for src, level in zip(SOURCES, BURST_LEVELS)]
    expected += [(bed, src, level, "NONE") for bed in range(1, 9) for src, level in zip(SOURCES[:-1], BURST_LEVELS[:-1])]
    expected += [(bed, "NEWS2", "HIGH", "NONE") for bed in range(1, 9)]
    phases = [(0, "Reconnect reader starts offline"), (8000, "All eight beds cross limits"),
              (19000, "Vitals restore")]
    if saturate:
        rows += [(t + 70000, line) for t, line in rows]
        expected *= 2
        phases += [(78000, "Second eight-bed burst"), (89000, "Second recovery")]
    phases.append((rows[-1][0] + 100, "Reconnect reader drains retained history"))
    return rows, expected, phases


def run_case(name, specimen):
    rows, oracle, phases = specimen
    trace = subprocess.run([str(ROOT / sys.argv[1]) if len(sys.argv) > 1 else str(ROOT / "out/host/vg-replay"), "-l", "-f", "1", "-t", "0.1", "-j"],
                           input="".join(f"{t} {line}\n" for t, line in rows),
                           capture_output=True, text=True, check=True, timeout=15).stdout
    pictures, events, pages = [], [], []
    for line in trace.splitlines():
        if line.startswith("{"):
            pictures.append(json.loads(line))
        if line.startswith("E "):
            _, seq, t, bed, src, previous, new = line.split()
            events.append({"seq": int(seq), "t_ms": int(t), "key": [int(bed), src, previous, new]})
        if line.startswith("C "):
            _, reader, t, lost, *ids = line.split()
            pages.append({"reader": reader, "t_ms": int(t), "lost": int(lost), "ids": list(map(int, ids))})
    assert [tuple(event["key"]) for event in events] == oracle, (name, events)
    assert [e["seq"] for e in events] == list(range(1, len(oracle) + 1))
    for reader in ("live", "slow", "reconnect"):
        drained = [entry for entry in pages if entry["reader"] == reader]
        ids = [seq for entry in drained for seq in entry["ids"]]
        lost = max(0, len(oracle) - 128) if reader == "reconnect" else 0
        assert ids == list(range(lost + 1, len(oracle) + 1)), (name, reader, ids)
        assert sum(entry["lost"] for entry in drained) == lost
    health = pictures[-1]["health"]
    if name == "link-fault":
        assert tuple(health[k] for k in ("bad_frames", "duplicate_frames", "old_frames",
                                        "skipped_sequences", "source_restarts")) == (251, 1, 1, 2, 1)
        assert pictures[-1]["beds"][0]["news2"] is not None
    else:
        assert max(Counter(e["t_ms"] for e in events).values()) == 48
    return {"name": name, "phases": phases, "expected": oracle, "pictures": pictures,
            "events": events, "pages": pages}


def main():
    out = ROOT / "out/alarm-lab"
    out.mkdir(parents=True, exist_ok=True)
    data = {"source": "Synthetic inputs · executable C core · portable history readers · no QNX runtime",
            "seed": SEED, "cases": [run_case("link-fault", link_fault()), run_case("eight-bed", burst(False)),
                                   run_case("history-rollover", burst(True))]}
    (out / "results.json").write_text(json.dumps(data, separators=(",", ":")) + "\n")
    shutil.copyfile(ROOT / "web/alarm-lab.html", out / "index.html")
    for case in data["cases"]:
        lost = sum(page["lost"] for page in case["pages"] if page["reader"] == "reconnect")
        print(f"{case['name']}: {len(case['events'])}/{len(case['expected'])} transitions, "
              f"reconnect gap {lost}, portable readers verified")


if __name__ == "__main__":
    main()
