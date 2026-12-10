#!/usr/bin/env python3
"""Functional alarm-history evidence against a clean dedicated QNX guest. No timing results."""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re
import socket
import subprocess
import time

from integrity_lab import burst

EVENT = re.compile(r"^#(\d+)\s+\S+\s+bed (\d+)\s+(\S+)\s+(\w+) -> (\w+)", re.M)
GAP = re.compile(r"\(missed (\d+) events; history overwritten\)")


def by_bed(keys):
    grouped = defaultdict(list)
    for bed, source, previous, current in keys:
        grouped[bed].append((source, previous, current))
    return dict(grouped)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", required=True, help="SSH host alias or user@host with key authentication")
    parser.add_argument("--ssh-port", default=2222, type=int)
    parser.add_argument("--udp-port", default=10120, type=int)
    parser.add_argument("--out", default="out/qnx-watch-smoke", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    conn = ["ssh", "-T", "-oBatchMode=yes", "-oConnectTimeout=5", "-p", str(args.ssh_port), "--", args.target]

    def remote(command):
        return subprocess.check_output([*conn, command], text=True, timeout=15)

    def subscribers():
        match = re.search(r"^subscribers (\d+)$", remote("/tmp/vigil-ctl stats"), re.M)
        if match is None:
            raise RuntimeError("guest statistics did not expose subscriber count")
        return int(match.group(1))

    if "next_seq 0\n" not in remote("/tmp/vigil-ctl events") or subscribers() != 0:
        raise RuntimeError("requires a fresh, empty vigild on an isolated guest")
    rows, oracle, _ = burst(True)
    outputs = [args.out / f"watch-{i}.txt" for i in (1, 2)]
    watchers = []
    try:
        for output in outputs:
            with output.open("w") as stream:
                watchers.append(subprocess.Popen(
                    [*conn, "/tmp/vigil-watch -s 0 -n 192 -t 65"], stdout=stream, stderr=stream))
        deadline = time.monotonic() + 15
        while subscribers() != 2:
            if time.monotonic() > deadline or any(w.poll() is not None for w in watchers):
                raise RuntimeError("both secure-event subscriptions must be ready before starting the stream")
            time.sleep(0.25)

        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sender:
            start = time.monotonic()
            for t_ms, line in rows:
                time.sleep(max(0, start + t_ms / 1000 - time.monotonic()))
                sender.sendto(line.encode("ascii"), ("127.0.0.1", args.udp_port))

        for reader in watchers:
            if reader.wait(timeout=10) != 0:
                raise RuntimeError("native reader exited with an error")
        replayed = remote("/tmp/vigil-watch -s 0 -n 128 -t 3")
        (args.out / "reconnected.txt").write_text(replayed)
    finally:
        for reader in watchers:
            if reader.poll() is None:
                reader.terminate()
                reader.wait(timeout=10)

    expected_per_bed = by_bed(oracle)
    for output in outputs:
        log = output.read_text()
        records = EVENT.findall(log)
        if GAP.search(log) or [int(row[0]) for row in records] != list(range(1, 193)):
            raise RuntimeError(f"gap, duplicate or reordered sequence in {output}")
        if by_bed((int(b), src, prev, new) for _, b, src, prev, new in records) != expected_per_bed:
            raise RuntimeError(f"unexpected per-bed transitions in {output}")
    ids = [int(row[0]) for row in EVENT.findall(replayed)]
    if GAP.findall(replayed) != ["64"] or ids != list(range(65, 193)):
        raise RuntimeError("reconnected reader did not recover exactly the retained suffix")
    observed_tail = EVENT.findall(outputs[0].read_text())[64:]
    if EVENT.findall(replayed) != observed_tail:
        raise RuntimeError("reconnected alarm identities differ from the live reader")
    result = {"guest": remote("uname -a").strip(), "scenario": "synthetic history rollover",
              "expected": 192, "each_live_reader": 192, "reconnected": 128, "overwritten": 64,
              "host_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()}
    (args.out / "report.json").write_text(json.dumps(result, indent=2) + "\n")
    print("QNX application delivery: two complete consumers, reconnect recovered 128 records and reported 64 overwritten")


if __name__ == "__main__":
    main()
