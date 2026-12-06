"""Shift handover note: the facts come from the alarm log, and the model may only reword them."""
from __future__ import annotations

import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import handover as ho  # noqa: E402
import vigil_sim as sim  # noqa: E402

REPLAY = ROOT / "out" / "host" / "vg-replay"


def ward_log() -> str:
    cp = subprocess.run([str(REPLAY)], input=sim.scenario_text("ward"), capture_output=True, text=True, check=True)
    return cp.stdout + cp.stderr


def test_both_event_formats_parse():
    daemon = "#7 t=503.1s bed 2 SpO2    NONE    -> HIGH  value 83\n"
    replay = "T+00503.1s bed 2 SpO2    NONE   -> HIGH    SpO2=83\n"
    for text in (daemon, replay):
        (e,) = ho.parse_events(text)
        assert (e.t_s, e.bed, e.src, e.frm, e.to, e.value) == (503.1, 2, "SpO2", "NONE", "HIGH", 83.0)


def test_ward_note_names_the_beds_that_alarmed_worst_first():
    res = ho.handover(ward_log(), ridden_out=77)
    assert res["source"] == "rules"
    lines = res["note"].splitlines()
    assert lines[0].startswith("Bed ") and "HIGH" in lines[0]
    assert "77 noisy readings were ridden out" in res["note"]
    assert res["note"].endswith(ho.FOOTER)
    # Stable beds never alarmed, so they are not in the note.
    beds = {int(b) for b in __import__("re").findall(r"^Bed (\d+)", res["note"], __import__("re").M)}
    assert beds and beds <= {1, 2, 3, 4, 5, 6}


def test_quiet_shift():
    assert ho.handover("", ridden_out=0)["note"].startswith("Quiet shift: no alarms.")


def _facts():
    log = "T+00100.0s bed 2 SpO2 NONE -> HIGH SpO2=83\nT+00160.0s bed 2 SpO2 HIGH -> NONE SpO2=96\n"
    return log, ho.extract_facts(ho.parse_events(log))


def test_model_wording_is_used_when_it_sticks_to_the_facts():
    log, _ = _facts()
    res = ho.handover(log, 4, llm=lambda p: "Bed 2: one SpO2 HIGH alarm at minute 1, value 83, now cleared. 4 noisy readings ridden out.")
    assert res["source"] == "ai" and res["rejected"] is None
    assert res["note"].endswith(ho.FOOTER)


def test_model_wording_with_an_invented_number_is_thrown_away():
    log, _ = _facts()
    res = ho.handover(log, 4, llm=lambda p: "Bed 2 dropped to SpO2 79 for ten minutes.")
    assert res["source"] == "rules" and "79" in res["rejected"]


def test_model_wording_with_an_invented_bed_is_thrown_away():
    log, _ = _facts()
    res = ho.handover(log, 4, llm=lambda p: "Bed 2 had a HIGH SpO2 alarm. Bed 4 was quiet.")
    assert res["source"] == "rules" and "bed 4" in res["rejected"]


def test_model_advice_is_thrown_away():
    log, _ = _facts()
    res = ho.handover(log, 4, llm=lambda p: "Bed 2: SpO2 83, HIGH. Consider oxygen.")
    assert res["source"] == "rules" and "advice" in res["rejected"]


def test_model_failure_falls_back_to_the_rules():
    log, _ = _facts()

    def down(prompt: str) -> str:
        raise OSError("no network")

    res = ho.handover(log, 4, llm=down)
    assert res["source"] == "rules" and "no network" in res["rejected"]
    assert res["note"].startswith("Bed 2: 1 alarm from minute 1, worst SpO2 HIGH (value 83); all alarms cleared.")


def test_prompt_contains_only_the_extracted_facts():
    log, facts = _facts()
    seen = {}
    ho.handover(log, 4, llm=lambda p: seen.setdefault("p", p) and "Bed 2: SpO2 HIGH, value 83.")
    assert ho.facts_json(facts, 4) in seen["p"]
    assert "T+00100.0s" not in seen["p"]   # the raw log never goes to the model
