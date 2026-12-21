# Pilot identification and authority to engage

## Scope

New campaigns using continuous live pilots use `dynamic_identity`. It is saved with the campaign. Saves without the field retain their original rules. This is the recurrent air-to-air simulation in SimCore. Legacy pass resolution, ground fire, SAMs, CAS and Unreal cockpit procedures are separate. The old `roe` values in the data still apply to legacy combat. No aircraft gains an electronic enemy recognition system from this change.

## Period evidence

* The [1978 Army Science Board report](https://asb.army.mil/Portals/105/Reports/1970s/1978%20Tactical%20Battlefield%20Systems%20%281%20of%202%29.pdf?ver=byPyOOg2rZA1aYUXh88LYA%3D%3D#page=149) discusses Allied European peacetime identification and command responsibilities. This is useful context with a different political setting from the campaign.
* [Air Force Magazine, June 1989, page 74](https://www.airandspaceforces.com/app/uploads/1989/06/June1989.pdf#page=74) discusses the difficulty of distinguishing friendly from hostile aircraft in a possible Central European conflict. It also cautions about visual errors. This is contemporary discussion of a dilemma, not a release order for the fictional war.
* [Air University history of US fighter operations, page 93](https://www.airuniversity.af.mil/Portals/10/AUPress/Papers/DP_0012_FINO_ALL_MISSILES_WORK.PDF#page=93) describes visual identification restrictions in Vietnam and their consequences. The [Naval War College account of US rules in 1981](https://www.govinfo.gov/content/pkg/GOVPUB-D208_200-PURL-gpo3918/pdf/GOVPUB-D208_200-PURL-gpo3918.pdf#page=146) distinguishes hostile intent and self-defence. Neither establishes a uniform NATO policy.
* The [1985 US account of Soviet air defence](https://www.cia.gov/readingroom/docs/CIA-RDP88B00745R000100140025-7.pdf#page=88) describes reliance on GCI and subsequent pilot takeover. The [historical CIA study of the 1983 crisis](https://www.cia.gov/resources/csi/static/Cold-War-Conundrum.pdf#page=37) discusses the uncertainty of reconstructing Soviet compliance and command decisions. See also [pilot handoff](27_PILOT_HANDOFF.md).

Confidence is moderate for the importance of controller involvement, varying identification requirements, self-defence and fratricide concerns. The following authorisation choices, time limits and probability values are fictional game design estimates. No exact 1985 theatre engagement order is asserted.

## How the game decides

Each pilot retains a separate assessment per contact. Unknown means expired or absent. A first unclassified detection is a bogey. Additional evidence can make it suspect. A bandit is assessed as an opponent with a restriction still in force. Hostile permits the normal weapon checks. A recognised friendly is protected. These are common English labels for the review.

| Faction | Additional path to a hostile assessment before visual identification |
| --- | --- |
| NATO | Stable onboard radar plus an independently copied matching report with motion or confirmed identity, or accepted controller correlation |
| Warsaw Pact | Stable onboard radar plus correlated controller information |
| Pannonia | As for the Pact, including a current accepted sector estimate matching that individual |
| Neutral forces | No routine radar-only permission |
| Rebels | Same conservative rule, with no extra weapons granted to unarmed aircraft |

All sides can use positive visual evidence or a witnessed air launch associated with a unique recent local contact. An RWR bearing alone is insufficient. An ambiguous plume supplies no identity. An apparent friendly reply or friendly visual assessment vetoes the permission. Nearby conflicting traffic holds a correlated radar engagement for identification. The doctrine assumes wartime hostilities for each campaign. There is no peacetime escalation simulator.

The recognition draw persists through an encounter. An observation gap over 30 seconds starts a fresh assessment. The pilot's skill and local confusion or warning state influence errors. A separate friendly recognition draw is less reliable without an IFF fit. This is an aggregate model of recognition, without interrogation waveforms or transponder codes. Missing recognition by itself never permits firing. The small probability of false recognition works in both directions. Nearby aircraft outside the pilot's own element can enter the same decision and projectile pipeline during tactical control. Own-element aircraft are protected. The campaign does not roll a flat friendly casualty chance.

A local picture uses three radar returns, no more than 12 seconds apart, with a recent return. A copied report retains its observation time, flight address and subject. Controller confirmations are kept separately from navigation priorities. Routine guidance does not gain control of an engaged pilot. A weapon still needs a fresh local solution, a usable weapon and its normal release conditions. Losing a lock can still interrupt support after launch.

## Review and testing

Use Objective, select the individual member, and expand **Pilot ID**. The panel shows the most recent recorded assessment per contact in the last 18 seconds. Click a row to examine it. Clearance here is the identity check only. See Hold fire and the weapon log for other constraints. Older recordings have no reconstructed labels. The Friendly fire filter includes actual launches and losses. A loss links to the assessment through the incident. These objective annotations are excluded from the staff view.

The cases in `simcore/tests/test_review.cpp` exercise all five policies, errors, the friendly veto, expiry and independent receipts. Run `python tools/review/identity.py recording.samlog` to compare each air weapon release with the recorded assessment and check friendly loss attribution. `tools/review/radar.cjs` checks playback, reverse seeking and perspective changes.

## Verification cases

Seed 6, 24 hours, with recordings for NATO and Warsaw Pact. Neutral and rebel runs also completed headlessly. The first two entries in the viewer are final. The last two are historical comparisons.

| Recording fingerprint | Example |
| --- | --- |
| 482416bd | Wolf 51-2 fired AIM-7M at 38.72 km at 07:27:42 and 51-1 fired AIM-7F at 32.98 km at 07:27:58. 50 of 84 Sparrows were released beyond 10 km. |
| 9538352a | At 08:40:54 a Pact MiG-23MLD assessed a friendly as hostile. R-60 shots at 08:40:56 and 08:41:02 caused no loss. |
| 57400476 | The original NATO recording preserves the 07:28:03.085 SON-9 bookmark. Wolf 51-1 first fired at 5.53 km. |
| e6ccae46 | Earlier development run before separate controller receipts and fit weighting. At 12:51:44 a Pact MiG-27 fired R-60 round 149 and destroyed a friendly MiG-27 two seconds later. |

All 522 recorded air-to-air launches and gun releases in the final pair had a current hostile assessment. Controller-based release was uncommon. In the Pact run no release used controller confirmation as the last recorded basis. This remains a calibration question. Single-seed runs establish examples and event consistency only.
