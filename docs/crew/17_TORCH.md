# 17. The crew's hand torches at night (roadmap R8)

Written 2 December 2026. Code: `simcore/crew_torch.hpp` (the torch, its rules and its range),
`simcore/air_war/perception_feed.hpp` (`PerceptionFeed::Torch`, what a pilot could see of it), Unreal's
`USimCrewTorchComponent` (the lights). Data: `data/crew/torch.json`. Tests: `simcore/tests/test_night.cpp`.

## 1. The torch

Every man of the crew carries a hand torch. The one modelled is the army's flat signal torch **КСФ-1** («армейский
карманный сигнальный фонарь»): a black metal case on the flat 4.5 V battery 3336, sliding coloured filters, a strap at
the back for a tunic button or the belt, a button for Morse and a slider for steady light (`kapterka_ksf1`). The same
pattern was the Red Army's signal torch and was later carried by the militia, the traffic police and the railways
(`culture_ru_tyumen_torch`).

| What | Value | Source and confidence |
|---|---|---|
| Battery | 3336Л (3R12), 4.5 V, 62 x 67 x 22 mm, about 0.5 A h | `ru_wiki_3r12`, medium |
| Bulb | МН 3,5-0,26: 3.5 V, 0.26 A, 7.6 lm | `chipdip_mn35`, medium (the usual bulb for the 3336's torches; the КСФ-1's own not recorded) |
| Run time | about 2 h of steady light | derived: 0.5 A h / 0.26 A |
| Axial intensity | 200 cd | estimate (sam3d): 7.6 lm into a stamped reflector about 35 mm across gives 100 to 500 cd |
| Beam | 14 degree half angle, spill to 45 | estimate (sam3d) |
| Held | 35 degrees down, at the ground a few steps ahead | estimate (sam3d), under the discipline below |

**The filters.** The sources disagree. Sellers' pages give white, red and green (`kapterka_ksf1`); the Tyumen museum's
text gives red and green but also "a standard model with blue, red and green sliders" (`culture_ru_tyumen_torch`). The
museum's three are used, with white (no filter).

| Filter | Transmittance | Source |
|---|---|---|
| white | 1.0 | the bulb's own light |
| blue | 0.06 | estimate (sam3d): 3 to 10 % of an incandescent lamp's light; no sourced value found |
| red | 0.20 | estimate (sam3d): 15 to 25 %; no sourced value found |
| green | 0.20 | `nbs_4449` table II: aviation green on a 2854 K lamp, about 20 % |

## 2. Light discipline

Soviet light discipline (светомаскировка) gave hand torches and vehicle lights a masking light "usually blue"
(`ru_wiki_svetomaskirovka`, citing the 1988 manual on light discipline); the ВДВ's field manual of 1983 limits the
use of electric torches at an assembly and masks their light (`voenizdat_vdv_1983`, read from a forum copy). So the
torch is lit blue by default (`discipline_filter`), held low and pointed at the ground. A page quoting a manual that
torches are allowed only with red, blue or green glass and that signals to one's own side are given only in blue was
found but names no source and is not used.

No exact 1980s Soviet manual text on hand torches at an SAM battery was found. That the Osa's crew light theirs only
out of the vehicle, in the dark, through the blue filter, is SAM3D's reading of the above.

## 3. Who lights it, and when

`CrewTorches::Update(bodies, light)` decides every tick from the crew's bodies (`crew_mobility.hpp`) and the scenario's
light (`light.hpp`):

- **An NPC** lights his torch when it is dark (`SunLight::dark`) and he is out of the vehicle: on the ground or on the
  hull. Seated, inside or in a hatch he does not (the cabin's own lamps serve). Through the discipline's filter.
  The crew chief's compass survey at night (his walk to the aiming circle and back, `orientation.hpp`) is lit this way.
  His torch is held 0.25 m ahead of his feet and 0.2 m to the right, 0.9 m up, pointed down along his heading.
- **The player** switches his own: L toggles whether he wants it lit, Shift+L cycles its filter (white, blue, red,
  green; blue first). It lights only when he is out of the vehicle in the dark, and points where he looks.
- By day no torch is lit.

The torch's state is kept in the Unreal component (`USimCrewTorchComponent`) from simcore's `CrewTorches`; the runner
does not hold it yet (see section 6).

## 4. How far it is seen

The Soviet books give how far lights are seen at night: headlights 4 to 8 km, fires 6 to 8 km, **pocket torches 1.5
to 2 km**, a match 1.5 km, a cigarette 0.5 to 0.8 km (`voenizdat_night_1970` p. 6, `voenizdat_night_1984` p. 6).

A point light is seen by Allard's law: the illuminance at the eye is `E = I exp(-sigma R) / R^2`, seen while it is above
the eye's threshold, `8e-7 lx` at night (`icao_9328`, table 6-4), with `sigma = 3.912 / V` for a visibility `V`
(Koschmieder). `AllardRangeM` solves it by bisection.

The watcher is off the beam (the torch points at the ground, the pilot is above and away), so what he sees is not the
200 cd axial intensity but the spill and the lit ground. That intensity, `seen_white_cd`, is derived from the books'
figure: a white torch seen at 2 km through 20 km visibility needs

    I = 8e-7 lx x (2000 m)^2 / exp(-3.912 x 2 / 20) = 4.7 cd

and each filter scales it by its transmittance. At 20 km visibility the white torch is seen at about 2,000 m, the red
and green at about 1,000 m, the blue at about 560 m; in haze less (`test_night.cpp` checks these).

## 5. The enemy pilot

`PerceptionFeed::Torch(key, pos, now, seen_range_m)` records a lit torch as a `VisibleEvent` of the new kind
`SightKind::Light`: once a second per torch, living 1.5 s, the size of a tracer, no contrast by day, `shows_at_night`,
and seen at night only out to `night_range_m`, the torch's Allard range. The pilot's eye (`perception.hpp`, B3) then
decides whether he sees it like any other night sight. In the test a white torch is seen from 1,500 m back and 300 m
up; a blue one is not, but is from 350 m back and 250 m up.

## 6. Left

- **The runner does not feed the torches to the pilots yet.** `PerceptionFeed::Torch` is built and tested, but
  `ScenarioRunner::UpdatePerception` does not call it: `scenario_runner.hpp` was being changed by the track-O merge
  (PR #90) when this was written. Once that is in: hold a `CrewTorches` in the runner, update it from `CrewBodies()`
  and `LightNow()`, and for each lit torch call `Percep().Torch(station, hand_enu, now, TorchSeenRangeM(...))`. The
  player's switch would then go to the runner too (a new input), and the Unreal component read the runner's state.
- The blue and red filters' transmittances, the axial intensity and the beam are estimates.
- The torch does not run down (2 h of the 3336's light); no battery is carried or changed.
- No signals are given with it (the Morse button, the coloured signals to one's own side).
- The PU-12M's crew get the same rule through the same bodies; only the Osa's pawn draws the lights in Unreal.
