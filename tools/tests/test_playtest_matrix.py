"""tools/playtest_matrix.py: the runs, a playtest report's checks, the table."""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import playtest_matrix as pm  # noqa: E402

REPORT = """\
== Checks (osa:operator at 12:00:00, 12:00:00 played)
  [PASS] M1 each launcher leaves with the battery
  [FAIL] F1 the player's Osa refuelled at the battery's next stop
         asked for fuel at 10:18:00; the battery stood from 10:18:00 and it was not refuelled an hour on
  [PASS] W1 no wait runs through the power cut
exit 1
"""


def test_every_seat_in_every_war_by_default():
    runs = pm.default_runs("12")
    assert len(runs) == 40
    assert ("nato_osa_driver", ["new:nato", "osa:driver", "12"]) in runs


def test_a_runs_file_takes_the_hours_when_none_is_given(tmp_path):
    f = tmp_path / "runs.txt"
    f.write_text("# a comment\nday2 C:/saves/campaign.json osa:commander --resave\nbc new:rebels battery_commander 30 --relief 2\n",
                 encoding="utf-8")
    assert pm.read_runs(f, "12") == [("day2", ["C:/saves/campaign.json", "osa:commander", "12", "--resave"]),
                                     ("bc", ["new:rebels", "battery_commander", "30", "--relief", "2"])]


def test_a_report_is_read_as_its_checks_with_the_reasons():
    checks = pm.parse_report(REPORT)
    assert list(checks) == ["M1", "F1", "W1"]
    assert checks["M1"] == (True, [])
    assert checks["F1"][0] is False and "not refuelled an hour on" in checks["F1"][1][0]


def test_the_table_has_a_row_a_run_and_the_failures_under_it():
    text = pm.table([("pact_op", 1, pm.parse_report(REPORT)), ("broken", 2, {})])
    lines = text.splitlines()
    assert lines[0].split() == ["run", "M1", "F1", "W1", "exit"]
    assert lines[1].split() == ["pact_op", "ok", "FAIL", "ok", "1"]
    assert lines[2].split() == ["broken", "-", "-", "-", "2"]
    assert any(l.startswith("pact_op F1: asked for fuel at 10:18:00") for l in lines)
    assert any(l.startswith("broken: no checks") for l in lines)
