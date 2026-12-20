# Campaign surveillance and height finding

In Radar Network Review, open radar-nato at D01 06:08:49.029. Inspect Hradec's P-18, P-14 and PRV-11 in turn. Use View from here on a set to isolate its evidence, or on the company to combine its receivers. Inspect an aircraft in objective view to trace its reporting sources. Rewind before the first observation to check the contact disappears. The navigation recordings preserve the old behaviour.

## Hradec regression

The old warning loop filtered by mission role and chose a single nearby company. Reconnaissance and escort flights could fly through coverage without entering that loop. The new seed 6 recording shows both RF-4Cs in raid 19 and both escort F-15Cs on the P-14 at 06:08:36 and P-18 at 06:08:46. The separate PRV-11 measured RF-4C 2 at 4,960 m at 06:08:32 and RF-4C 1 at 5,240 m at 06:08:42. These are recent observations, not continuous locks. The first board report for the raid came from another company at 05:56:30.

## Simulation boundary

CampaignFlights::Sweep in campaign_warning.inl considers each living airborne package member, excluding missiles, and each active airborne friendly tail. Search probability is independent of task. Each search set uses its own slot, rotation phase and seeded draw per aircraft. Movement, overrun, station function, power and equipment damage gate the set. Scans use two-second steps, terrain visibility where available, a horizon fallback for search, height above ground, target radar cross section and the campaign interference model. Friendly signatures use 3 or 12 square metres and friendly identity is assumed known. Friendly logging is throttled to 30 seconds.

| Set | Instrument cap, km | Reference range, km | Reference altitude, m | Reference area, square metres | Sweep or service time, s |
|---|---:|---:|---:|---:|---:|
| P-14 | 600 | 370 | 12000 | 1 | 20 |
| P-18 | 360 | 180 | 10000 | 3 | 10 |
| P-15 | 160 | 150 | 6000 | 3 | 6 |
| PRV-11 | 230 | 230 | 10000 | 3 | 6 |

Search reports have unknown altitude. Each PRV-11 takes one local non-friendly search cue at a time, preferring the least recently served aircraft. It can miss or return a noisy height. The sector board consolidates reports per raid each 30-second cycle, preferring a height fix, then recency and accuracy. Local observations can precede or outnumber command reports. This layer covers the listed campaign warning equipment, including attached sets. Tactical SAM acquisition, fire control and Unreal remain separate.

## Calibration

The table describes game settings. [NATO Tall King sheet, page 25](https://archives.nato.int/uploads/r/nato-archives-online/a/0/c/a0c31a57242d4400722ef4a7fd197a6eda9f37cb5f053d98899ad3c2a7b47104/MC_0262_C_68_DRAFT_ENG_PDP.pdf#page=25) informs the P-14 reference point. [Reptar Szolnok](https://www.reptar.hu/en/repulogepeink/p-18-surveillance-radar.html) informs P-18 scale, scan speed and error. The fighter ranges and P-15 limit draw on data/command/regiment_radars.json. For PRV-11 the model uses the altitude-dependent figures from [PVO](https://pvo.guns.ru/rtv/prv11.htm). [ODIN](https://odin.t2com.army.mil/WEG/Asset/61139386894df50e2081327b0597ca66) gives a conflicting 28 km figure. The probability curve, interpolation, missing reference values, errors and cue timing are estimates. See warning_radar.hpp for the exact model.

## Verification

Run python tools/review/radar.py with the new samlog paths and node tools/review/radar.cjs with the combined HTML path. The browser check expects the Hradec start state. Eight 24-hour recordings passed the audit. Seed 6 covers all four opponents with detailed motion. Seeds 7 and 9 cover NATO and Warsaw Pact with coarse motion. Repeating both primary seed 6 runs with coarse motion reproduced identical CSVs and all non-motion log rows. The route and review suite passed 52 tests.
