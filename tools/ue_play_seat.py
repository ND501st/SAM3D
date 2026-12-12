"""Play the player's seat in the running game window as `playtest` plays it headless (docs/PLAYTEST_PLAN.md section 6).

The helper's move (N) about each second of real time; when it has none for a few seconds, the pause menu's wait (Esc,
W) until the director wakes the seat; until the session's clock reaches a game hour. Then screenshots from the views
asked for. Prints what it did, and the woken lines, as it goes. The game must be running with Python remote execution
on (tools/ue_remote.py); start it with tools/play.ps1 or by hand, a campaign at the seat.

    python tools/ue_play_seat.py <seat> [--until-h 2] [--scale 16] [--idle 3] [--shots F10,F7] [--unlit] [--out out/ue_play]

<seat> is the helper's station: a post seat (battery_commander, squad_leader, operator, radio_operator, driver) or an
Osa seat without its vehicle (commander, deputy_commander, senior_operator, operator, driver).
"""

import argparse
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_remote import Editor  # noqa: E402

SIM = """
import json
w = unreal.UnrealEditorSubsystem().get_game_world()
s = [x for x in unreal.ObjectIterator(unreal.SimWorldSubsystem) if x.get_world() == w][0]
"""


def tick_code(seat, move):
    """One look at the session, and the helper's move when asked."""
    act = ""
    if move:
        act = f"""
    # Unreal's Python gives a bool return with out-parameters as a success flag: None when false, else the out string.
    r = s.do_help_move({seat!r})
    out['moved'] = r is not None
    out['why'] = str(r) if r is not None else ''"""
    return SIM + f"""
out = {{'t': s.get_sim_time_seconds(), 'status': s.get_campaign_status(), 'waiting': s.is_campaign_waiting()}}
if not out['waiting']:{act or chr(10) + '    pass'}
print('TICK ' + json.dumps(out, ensure_ascii=True))
"""


def run(ue, code):
    ok, output = ue.run(code)
    if not ok:
        raise RuntimeError(output)
    for line in str(output).splitlines():
        if line.startswith("TICK "):
            return json.loads(line[5:])
    return None


def hms(t):
    t = int(t)
    return f"{t // 3600}:{t % 3600 // 60:02d}:{t % 60:02d}"


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("seat")
    ap.add_argument("--until-h", type=float, default=2.0, help="stop at this hour of the session's clock")
    ap.add_argument("--scale", type=float, default=16.0, help="time compression while not waiting (0.25-32)")
    ap.add_argument("--idle", type=int, default=3, help="ticks with no move before the wait")
    ap.add_argument("--shots", default="", help="views to shoot at the end, e.g. F10,F7")
    ap.add_argument("--out", default="out/ue_play")
    ap.add_argument("--unlit", action="store_true", help="shoot in the unlit view mode (at night)")
    a = ap.parse_args(argv)

    moves = waits = woken = 0
    idle = 0
    last_status = ""
    with Editor(timeout_s=10.0) as ue:
        run(ue, SIM + f"s.set_time_scale({a.scale})\nprint('TICK {{}}')")
        while True:
            st = run(ue, tick_code(a.seat, move=True))
            if st is None:
                print("no session in the game", flush=True)
                return 2
            if st["t"] >= a.until_h * 3600.0:
                break
            if st["waiting"]:
                idle = 0
            elif st.get("moved"):
                moves += 1
                idle = 0
                print(f"{hms(st['t'])}  N: {st.get('why', '')}", flush=True)
            else:
                idle += 1
                if idle >= a.idle:
                    run(ue, SIM + "s.set_campaign_waiting(True)\nprint('TICK {}')")
                    waits += 1
                    idle = 0
                    print(f"{hms(st['t'])}  wait", flush=True)
            status = st["status"]
            if status != last_status and "waiting" not in status and "Esc, W" not in status and status:
                woken += 1
                print(f"{hms(st['t'])}  {status}", flush=True)
            last_status = status
            time.sleep(1.0)
        print(f"at {hms(st['t'])}: {moves} moves, {waits} waits, {woken} status lines", flush=True)
        if a.shots:
            if a.unlit:
                run(ue, SIM + "unreal.SystemLibrary.execute_console_command(w, 'viewmode unlit')\nprint('TICK {}')")
            os.makedirs(a.out, exist_ok=True)
            out_dir = os.path.abspath(a.out).replace("\\", "/")
            for view in a.shots.split(","):
                code = SIM + f"""
v = [c for c in unreal.ObjectIterator(unreal.SimViewComponent) if c.get_world() == w]
if v:
    v[0].set_view_by_key({view!r})
print('TICK {{}}')
"""
                run(ue, code)
                time.sleep(3.0)
                name = f"{out_dir}/{a.seat}_{view}_{int(st['t'])}.png"
                run(ue, SIM + f"unreal.SystemLibrary.execute_console_command(w, 'HighResShot 1280x720 filename={name}')\nprint('TICK {{}}')")
                time.sleep(4.0)
                print(f"shot {name}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
