# Pannonian MiG-21s and radar visibility

The 1985 campaign fields 96 MiG-21s. The 1st fighter regiment keeps 36 MFs. The 2nd at Bory converts eight airframes and retains 28 MFs. The 3rd has 24 bis-Ls and 12 MiG-23MLs. The order of battle and campaign roster agree. The internal airframe key stays `mig21bis` for supply, art and saved references.

## Equipment

* Pannonian MFs use voice control, including aircraft with the alternate radar and R-3R fit. That is a scenario equipment choice. Only the bis-L among Pannonian MiG-21s has Lazur. MiG-23MLs retain their own receiver. A compatible aircraft with an automated controller can copy command guidance without a voice readback. Manual control still uses voice. The receiver carries commands and gives the pilot no access to the full map.
* The [Rothenburg museum](https://luftfahrtmuseum-rothenburg.de/flugzeuge/mig-21/mig-21-bis/) describes the 75A Lasur variant, R-25-300, low-altitude special power and RP-22 search display. The game allows up to 180 seconds of extra power per sortie during low-altitude intercepts and evasion between 300 and 4,000 m. A boosted transit uses 1.4 times cruise speed and the fuel model charges 35% extra flow. These are campaign estimates. Emergency power changes are recorded separately.
* Both fits using RP-22 share an estimated 25 km reference search range, 30 km cued range and 15 km clutter range. The 30 km display scale is a historical reference. Detection still depends on geometry and conditions. The reduced look-down range represents a game assumption about ground clutter.
* The bis-L carries two R-3Rs and four R-60Ms plus its gun. Twin outboard launchers give six missile positions on four wing pylons. A [Yugoslav bis photograph and caption](https://info.eduard.com/en/05-2025-1/strana-14) document this combination. The extra positions apply to these missiles. They are not universal stores stations. No changes to the Unreal mesh or cockpit are included.

## Radar in Campaign Review

Under Objective with sortie events enabled, select an airborne aircraft. The radar button jumps to the last change of transmitter state during this sortie. Search can trigger a warning without a corresponding target return. Target-specific lock indications remain on the receiving aircraft. Guidance covers support for a semi-active missile. The record starts when the airborne sensor simulation first samples the equipped aircraft. Older recordings show the last recorded radar order when available. They cannot recover unrecorded emissions.

A controller change preserves standby on a fresh, sufficiently accurate cue for the same flight, even when a newer fix identifies another member. The recording names both controllers. A different flight, stale or uncertain fix, local acquisition, threat warning or missile support can still end standby. The receiver fit is independent of this handoff rule.

The campaign save field `fishbed_upgrade` preserves prior roster, equipment, loads and handoff behaviour for older saves. Run `tools/review/emissions.py` against both tactical logs to compare standby windows, transmitter evidence, RWR records and MF control. The browser checks in `tools/review/radar.cjs` cover rewinding, status persistence and faction visibility.
