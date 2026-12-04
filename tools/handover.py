#!/usr/bin/env python3
"""Shift handover note from Vigil's alarm log, optionally worded by a language model.

At the end of a night shift the nurse handing over has to say, bed by bed, what happened. Vigil already
knows: every alarm transition is in its event log. This tool turns that log into a short handover note.

The AI part is deliberately small and fenced in:

* The facts (which bed, which parameter, which level, which value, how many minutes into the shift) are
  extracted by plain code from the engine's own log. The model never sees vital-sign streams and never
  decides anything about alarms.
* The model may only reword those facts into a readable note. Its answer is then checked: every number
  and every bed it mentions must be in the facts, and it must not give clinical advice. If any check
  fails, the model's text is thrown away and the deterministic note is used, with the reason printed.
* The safety footer is added by code, never by the model.

Usage:
    python3 tools/handover.py --url http://<qnx-host>:8080            # deterministic note
    python3 tools/handover.py --url http://<qnx-host>:8080 --ai       # reworded by a model
    python3 sim/vigil_sim.py generate ward | out/host/vg-replay | python3 tools/handover.py --events -

The --ai option calls the Anthropic Messages API with the key in ANTHROPIC_API_KEY and the model in
VIGIL_LLM_MODEL (default claude-haiku-5-5). It runs on the host, never on the QNX target, and only the
extracted facts (bed numbers, parameter names, levels, values, minutes) are sent, no names or IDs.
Synthetic data only: Vigil is not a medical device.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
import urllib.request
from dataclasses import dataclass, field
from typing import Callable, Dict, List, Optional

LEVELS = ["NONE", "LOW", "MEDIUM", "HIGH"]
FOOTER = "Synthetic data. Vigil is not a medical device: check every patient yourself."

# Two formats: the daemon's /dev/vigil/events and /api/events ("#12 t=503.1s bed 2 SpO2  NONE -> HIGH  value 83")
# and vg-replay's output ("T+00503.1s bed 2 SpO2    NONE   -> HIGH    SpO2=83").
_EVENT = re.compile(
    r"(?:#\d+\s+t=(?P<t1>\d+(?:\.\d+)?)s|T\+(?P<t2>\d+(?:\.\d+)?)s)\s+bed\s+(?P<bed>\d+)\s+(?P<src>\S+)\s+"
    r"(?P<frm>NONE|LOW|MEDIUM|HIGH)\s+->\s+(?P<to>NONE|LOW|MEDIUM|HIGH)"
    r"(?:\s+(?:value\s+|\S+=)(?P<val>-?\d+(?:\.\d+)?))?"
)


@dataclass
class Event:
    t_s: float
    bed: int
    src: str
    frm: str
    to: str
    value: Optional[float]


@dataclass
class BedFacts:
    bed: int
    alarms: int = 0                      # escalations raised (from a lower level to a higher one)
    worst: str = "NONE"                  # highest level reached during the shift
    worst_src: str = ""
    worst_value: Optional[float] = None
    first_min: Optional[int] = None      # minutes into the log of the first alarm
    active: Dict[str, str] = field(default_factory=dict)   # source -> level still active at the end
    sources: List[str] = field(default_factory=list)


def parse_events(text: str) -> List[Event]:
    out: List[Event] = []
    for line in text.splitlines():
        m = _EVENT.search(line)
        if not m:
            continue
        t = float(m.group("t1") or m.group("t2"))
        val = m.group("val")
        out.append(Event(t, int(m.group("bed")), m.group("src"), m.group("frm"), m.group("to"),
                         float(val) if val is not None else None))
    return out


def extract_facts(events: List[Event]) -> List[BedFacts]:
    """Per-bed facts, worst first. Only beds that alarmed at least once are listed."""
    beds: Dict[int, BedFacts] = {}
    for e in events:
        f = beds.setdefault(e.bed, BedFacts(e.bed))
        if LEVELS.index(e.to) > LEVELS.index(e.frm):
            f.alarms += 1
            if f.first_min is None:
                f.first_min = int(e.t_s // 60)
            if e.src not in f.sources:
                f.sources.append(e.src)
            if LEVELS.index(e.to) > LEVELS.index(f.worst):
                f.worst, f.worst_src, f.worst_value = e.to, e.src, e.value
        if e.to == "NONE":
            f.active.pop(e.src, None)
        else:
            f.active[e.src] = e.to
    facts = [f for f in beds.values() if f.alarms > 0]
    facts.sort(key=lambda f: (-LEVELS.index(f.worst), -len(f.active), f.bed))
    return facts


def _fmt(v: Optional[float]) -> str:
    if v is None:
        return ""
    return str(int(v)) if float(v).is_integer() else f"{v:.1f}"


def deterministic_note(facts: List[BedFacts], ridden_out: Optional[int] = None) -> str:
    if not facts:
        lines = ["Quiet shift: no alarms."]
    else:
        lines = []
        for f in facts:
            worst = f"{f.worst_src} {f.worst}" + (f" (value {_fmt(f.worst_value)})" if f.worst_value is not None else "")
            still = ("still active: " + ", ".join(f"{s} {lvl}" for s, lvl in sorted(f.active.items()))) \
                if f.active else "all alarms cleared"
            lines.append(f"Bed {f.bed}: {f.alarms} alarm{'s' if f.alarms != 1 else ''} from minute {f.first_min}, "
                         f"worst {worst}; {still}.")
    if ridden_out is not None:
        lines.append(f"{ridden_out} noisy readings were ridden out without an alarm.")
    return "\n".join(lines)


def facts_json(facts: List[BedFacts], ridden_out: Optional[int]) -> str:
    return json.dumps({
        "beds": [{
            "bed": f.bed, "alarms": f.alarms, "first_alarm_minute": f.first_min, "worst_level": f.worst,
            "worst_parameter": f.worst_src, "worst_value": f.worst_value, "parameters_that_alarmed": f.sources,
            "still_active": f.active,
        } for f in facts],
        "noisy_readings_ridden_out": ridden_out,
    }, indent=1)


def _numbers(text: str) -> List[str]:
    """Every number in the text, written canonically so that 83, 83.0 and 83.00 compare equal."""
    out = []
    for n in re.findall(r"\d+(?:\.\d+)?", text):
        f = float(n)
        out.append(str(int(f)) if f.is_integer() else f"{f:g}")
    return out


_ADVICE = re.compile(r"\b(administer|give|dose|dosage|mg\b|medicat|prescri|diagnos|treat|start (?:oxygen|o2)|call (?:a|the) "
                     r"(?:doctor|rapid response)|should|must|recommend|consider)\w*", re.I)


def validate(note: str, facts: List[BedFacts], ridden_out: Optional[int]) -> Optional[str]:
    """None when the note only uses the facts; otherwise the reason it was rejected."""
    allowed = set(_numbers(facts_json(facts, ridden_out)))
    # Parameter names that contain digits are vocabulary, not facts.
    for n in _numbers(re.sub(r"SpO2|NEWS2", "", note)):
        if n not in allowed:
            return f"the model wrote the number {n}, which is not in the alarm log"
    beds = {str(f.bed) for f in facts}
    for b in re.findall(r"\bbed\s+(\d+)", note, re.I):
        if b not in beds:
            return f"the model mentioned bed {b}, which did not alarm"
    m = _ADVICE.search(note)
    if m:
        return f"the model gave advice ('{m.group(0)}'); the note may only report what happened"
    if not note.strip():
        return "the model returned nothing"
    return None


PROMPT = """You write the alarm part of a nurse's end-of-shift handover on a hospital ward.
Rewrite the facts below as a short, plain note, one line per bed, worst bed first.
Rules: use only the facts given; do not add numbers, beds, times or causes that are not in the facts;
do not give advice or instructions; do not add a disclaimer. Plain text, no markdown.

Facts (JSON):
{facts}
"""


def anthropic_llm(prompt: str) -> str:
    key = os.environ.get("ANTHROPIC_API_KEY")
    if not key:
        raise RuntimeError("ANTHROPIC_API_KEY is not set")
    body = json.dumps({
        "model": os.environ.get("VIGIL_LLM_MODEL", "claude-haiku-5-5"),
        "max_tokens": 400,
        "messages": [{"role": "user", "content": prompt}],
    }).encode()
    req = urllib.request.Request("https://api.anthropic.com/v1/messages", data=body, headers={
        "x-api-key": key, "anthropic-version": "2023-06-01", "content-type": "application/json"})
    with urllib.request.urlopen(req, timeout=30) as r:
        data = json.load(r)
    return "".join(part.get("text", "") for part in data.get("content", []))


def handover(events_text: str, ridden_out: Optional[int] = None,
             llm: Optional[Callable[[str], str]] = None) -> Dict[str, Optional[str]]:
    """Returns {"note": final text with footer, "source": "ai" | "rules", "rejected": reason or None}."""
    facts = extract_facts(parse_events(events_text))
    plain = deterministic_note(facts, ridden_out)
    if llm is None:
        return {"note": f"{plain}\n\n{FOOTER}", "source": "rules", "rejected": None}
    try:
        worded = llm(PROMPT.format(facts=facts_json(facts, ridden_out))).strip()
    except Exception as exc:  # network, quota, anything: the deterministic note is always there
        return {"note": f"{plain}\n\n{FOOTER}", "source": "rules", "rejected": f"model unavailable: {exc}"}
    reason = validate(worded, facts, ridden_out)
    if reason:
        return {"note": f"{plain}\n\n{FOOTER}", "source": "rules", "rejected": reason}
    return {"note": f"{worded}\n\n{FOOTER}", "source": "ai", "rejected": None}


def _get(url: str) -> str:
    with urllib.request.urlopen(url, timeout=5) as r:
        return r.read().decode()


def main(argv: Optional[List[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument("--url", help="Vigil's dashboard, e.g. http://192.168.122.50:8080")
    src.add_argument("--events", help="event log file, or - for stdin")
    ap.add_argument("--ai", action="store_true", help="word the note with a language model (host only)")
    a = ap.parse_args(argv)

    ridden: Optional[int] = None
    if a.url:
        base = a.url.rstrip("/")
        text = _get(base + "/api/events")
        try:
            ridden = json.loads(_get(base + "/api/picture")).get("ridden_out")
        except Exception:
            ridden = None
    else:
        text = sys.stdin.read() if a.events == "-" else open(a.events, encoding="utf-8").read()
        m = re.search(r"(\d+) noisy readings ridden out", text)
        ridden = int(m.group(1)) if m else None

    res = handover(text, ridden, anthropic_llm if a.ai else None)
    print(res["note"])
    if res["rejected"]:
        print(f"\n(AI wording not used: {res['rejected']}.)", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
