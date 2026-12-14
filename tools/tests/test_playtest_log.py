"""Tests for tools/playtest_log.py: a game's log read as a play test reads it (docs/PLAYTEST_PLAN.md section 6)."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import playtest_log  # noqa: E402

LOG = """\
[2026.12.11-04.17.40:901][994]LogSAM3D: Campaign begun: against the warsaw pact, 19:00, as senior_operator (the war's hour 15.00)
[2026.12.11-04.20.28:066][833]LogSAM3D:   3473.2 s  Commander        event      says  К маршу! (Prepare to march!)
[2026.12.11-04.20.37:063][307]LogSAM3D:   3480.8 s  Commander        event      says  10, я 21: к маршу готов. Приём. (10, this is 21: ready to march. Over.)
[2026.12.11-04.21.31:571][943]LogSAM3D: Campaign: waiting at 19:59
[2026.12.11-04.21.32:216][953]LogSAM3D:   3675.9 s  Driver           event      says  Стою! (Halted!)
[2026.12.11-04.21.32:216][953]LogSAM3D:   3685.9 s  Driver           event      says  Стою! (Halted!)
[2026.12.11-04.21.52:687][275]LogSAM3D:   8143.8 s  Driver           event      fuel  power cut: 99 l left, kept for driving
[2026.12.11-04.22.15:806][669]LogMaterial: Warning:      The material instance will recompile every editor launch until resaved.
"""


def summarise(tmp_path, text):
    p = tmp_path / "SAM3D.log"
    p.write_text(text, encoding="utf-8")
    return playtest_log.summary(playtest_log.read(p))


def test_the_campaign_its_orders_wait_and_fuel_in_order(tmp_path):
    out = summarise(tmp_path, LOG)
    joined = "\n".join(out)
    assert "Campaign begun" in out[0]
    assert joined.index("К маршу!") < joined.index("к маршу готов") < joined.index("Campaign: waiting") < joined.index("power cut")


def test_halts_are_counted_per_ten_game_minutes(tmp_path):
    out = summarise(tmp_path, LOG)
    assert any("«Стою!» said 2 times; at most 2 in the 10 game minutes from 3600 s" in line for line in out)


def test_a_log_without_an_exit_is_cut_off(tmp_path):
    assert "THE LOG IS CUT OFF" in summarise(tmp_path, LOG)[-1]
    clean = LOG + "[2026.12.11-04.30.00:000][  1]LogExit: Preparing to exit.\n"
    assert summarise(tmp_path, clean)[-1] == "the game exited cleanly"
