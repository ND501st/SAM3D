# Aircraft jamming in Pannonia

A transmitter being on, an interference mark on a scope and a missed detection are three
different events. Range below means distance from the transmitting aircraft to the affected
receiver, including height. Distance to the strike objective can be quite different.

## Campaign inventory

Checked against all four faction files. These are the game's assignments.

| Aircraft | Fit and effect | Range in this build |
|---|---|---|
| EF-111A Raven | Stand-off or escort, `nato_alq99_band8` | Power tapers over 128–160 km. Zero effect at 160 km and beyond. Low confidence. |
| Yak-28PP | Stand-off or escort, `generic_soj_barrage_c` | Power tapers over 80–100 km. Zero effect at 100 km and beyond. Game estimate. |
| F-4G, F-4E, F-16A, F-111F, Tornado IDS, MiG-27, Su-24 | Self-protection, `generic_selfscreen_noise_ku` | Depends on the tracking receiver and echo. No fixed support radius. Only the carrier gets a tracking benefit on an abstract pass. |
| EH-1H / EH-60A Quick Fix | Separate abstract helicopter asset for voice interference | 60 km outer limit, subject to net frequency, signal strength and year. Unchanged. See [voice jamming](VOICE_JAMMING_2026-10.md). |
| All other faction entries | No fitted radar noise jammer | No contribution. A warning receiver, reconnaissance role, chaff or flares alone confer no radar jamming. |

The remaining NATO entries are A-10A, F-15C, RF-4C, AH-1S, E-3A, KC-135, RC-135, BQM-74,
BGM-109C and AGM-86C. The remaining Pact entries are MiG-23ML, MiG-23MLD, Su-25,
Su-17M3, MiG-25RB, MiG-25BM, Mi-24, A-50, Il-20M and Kh-22M. Neither the neutral
nor the rebel roster has radar noise jammers. This inventory includes the game's drone
and missile rows. Scripted training scenarios can fit other generic devices explicitly.

## Evidence and assumptions

* [USAF museum](https://www.nationalmuseum.af.mil/Visit/Museum-Exhibits/Fact-Sheets/Display/Article/195968/general-dynamics-ef-111a-raven/)
  confirms service and role. The range in the aircraft specification describes flight.
  [Rhodes, 1989](https://www.airandspaceforces.com/article/0689slam/) distinguishes
  stand-off, close support and escort.
* [Cordesman, 1994, table 5.3, p. 313](https://csis-website-prod.s3.amazonaws.com/s3fs-public/legacy_files/files/media/csis/pubs/941015lessonsgulfiv-chap05.pdf#page=13)
  reports stand-off use up to 100 miles. This later Gulf War account is a proxy for a
  scenario set in the 1980s. The table separately identifies nautical miles elsewhere.
  Reading these as statute miles gives 160.9 km, rounded to 160 km for play. There is
  no evidence here for a universal technical cutoff, equal effectiveness throughout
  that range or the strength of a specific 1985 installation.
* [Yak-28PP historical account](https://wofmd.com/2019/01/03/yakovlev-yak-28pp/)
  draws on 1980s crew recollections and describes orbits 30–50 km from an objective.
  That distance cannot establish a maximum against a particular receiver. The 100 km
  gameplay ceiling allows for separation of the objective and receiver and keeps the
  existing generic 82 km exercise in range. Confidence is low.
* Both envelopes use a smooth taper in the last fifth, a design choice to avoid a
  sudden step in power. The library's transmitter powers, antenna patterns and generic
  pods remain estimates. Other ALQ-99 library bands are separate examples with no
  current campaign assignment. No additional aircraft or equipment was introduced.

## Strength and burn-through

The live radar already compares each echo with receiver noise, clutter and the sum
of in-band interference. The signal reaching the receiver depends on transmitter
power, bandwidth, antenna directions, terrain and propagation. The new envelope
weights each source before summing. Strobes use the source on that bearing, so a
second transmitter cannot generate a mark for a distant or out-of-band aircraft.
Passive detection of radiation stays independent of its effectiveness.

The campaign uses generic search and tracking receivers because its sites generally
lack individual receiver parameters. It interpolates each surviving support flight
at encounter time, checks the radio horizon and equipment, and sums in-band power
from eligible transmitters. The planner uses the believed site and planned closest
approach. Resolution uses the actual site and pass time. Silent and optical engagements
receive no radar bonus. Nearby abstract defences during play use present aircraft
and their transmission state when the EM simulation is active.

Burn-through occurs as the echo recovers. With geometry held fixed, halving target
range multiplies echo strength by 16. Halving transmitter range multiplies received
noise by four before taper. A self-protection pod closes with its carrier. The
campaign compares detection probability with and without noise at that instant.
The larger of search loss and the carrier's tracking loss scales the existing 25%
maximum reduction in radar engagement probability. A strong return can reduce the
benefit to almost zero. There is no universal recovery timer.

An abstract pass still represents one encounter. It assumes the jammer points at
the site, uses AGL above a common ground plane and omits the live terrain profile.
The abstract fighter controller uses the encounter sector and a generic reference
contact because there is no individual controller radar in that fight. This leaves
uncertainty in the size of the effect, especially for sites very different from the
two generic receivers. The live console remains the more detailed simulation.

Old saves replay their recorded actions with the previous campaign calculation.
Subsequent play uses the new model. The next save stores the number of old actions
so that later reloads retain that boundary. Existing exported recordings remain
historical snapshots. Regenerate them to see the new results.

Checks are in `simcore/tests/test_aircraft_jamming.cpp`, `test_em_scenarios.cpp`
and `test_air_war.cpp`.
