# Pilot identification in continuous air combat

This describes the original implementation and comparison runs. See [Track association and territorial intent](34_TRACK_ASSOCIATION.md) for the current continuity, radio timing and airspace rules.

The campaign uses a fictional wartime identification policy. An aircraft being visible, an observer deciding who it is, and a weapon being ready are three separate events. A pilot can track a bogey while the weapon is held. A hostile assessment still requires a fresh observation and a valid firing solution at release.

## Recognition and continuity

Each observer keeps one record per aircraft. A missed scan is different from an implausible jump. The pilot retains the evidence timestamp during continuous tracking, with a 180-second ceiling. A gap of more than ten seconds and up to eighteen seconds suspends the old assessment until the pilot rebuilds a consistent local track. Longer gaps, contradictory friendly traffic or implausible motion invalidate that association. The friendly recognition reply takes priority. Visual mistakes remain possible when that reply is absent.

A visual sighting must first pass the existing visibility, field of regard, random detection and line-of-sight checks. Resolving the aircraft then depends on range relative to visibility, viewing aspect, pilot skill, focus, optical aid and distraction. Repeated good glimpses accumulate evidence against a single difficulty draw. Weak glimpses fade. A speck or contrail cannot identify an aircraft by itself. A one-hour transition centred on the scenario's existing light boundaries replaces abrupt changes for these visual checks. Weather still limits the effective range.

A closing track under a sustained aligned warning prompts a request for corroboration. A search indication, unanswered IFF, closing course or prolonged observation alone cannot clear a weapon. A witnessed launch must be associated with a unique recent track. An unresolved pursuit can switch to monitoring after 90 seconds for up to 60 seconds. Warnings, threatening approaches and resolved identities take priority. The timer applies to the individual contact and can restart after an interruption.

## Information available to the pilot

A bare report can be matched for 24 seconds. A reported course and speed allow projection for up to 45 seconds so a 30-second radio cycle can actually deliver useful evidence. The pilot compares the prediction with local observations of the same member. A surveillance radar with unknown height can support a motion match without treating the aircraft as being on the ground. A formation label never authorises a shot at every member.

A pilot can ask for an identification check without leaving tactical control. Pannonian controllers consult received sector radar or battery reports, then the paired sector desk and national radar record where communications permit. Foreign controllers use their own measured ground or airborne surveillance history. Callers cannot certify their own report by hearing it repeated. Controller replies use the existing voice readability and terrain checks. The request and response occur in the same simulation step. National reporting already incurs transfer delays.

Pannonian and Warsaw Pact pilots can use a correlated declaration or independent controller track, or a confirmed first-hand flight report reinforced by threatening behaviour. NATO can also corroborate with an identified flight report and local tracking. Factions requiring visual identification keep that restriction outside self-defence. These policy differences and all numerical thresholds are game settings.

## Evidence and limitations

The [FAA pilot vision guide](https://www.faa.gov/pilots/safety/pilotsafetybrochures/Pilot_Vision_brochure_english.pdf) discusses scanning and visual limitations. The [US Air Force E-3 overview](https://www.af.mil/About-Us/Fact-Sheets/Display/Article/104504/e-3-sentry-awacs/) describes the surveillance and control role. The [GAO review of the 1994 Black Hawk fratricide](https://www.gao.gov/assets/osi-98-4.pdf) documents how an incomplete controller picture and mistaken visual identification can coincide. These later sources inform the design. They do not establish the 1980s rules, optics or performance of individual aircraft.

Contact association uses the simulator's individual track keys plus positional checks. It does not simulate a full sensor track-swap model. Positive recognition and visual error remain stochastic. Decision evidence in Campaign Review is available in Objective truth under Pilot ID. Expand Earlier assessments for up to four preceding changes over three minutes. An item is the last logged assessment, not continuous weapons permission.

## Verification

Run the identity, pilot warnings, pilot cover, pilot handoff, pilot calls and pilot intent test groups. Use tools/review/identity.py to audit shots against the last logged hostile assessment and friendly-fire records. Use tools/review/identification.py to compare episodes and explicit pursuit decisions. The diagnostic groups notices at most 26 seconds apart. It counts a pilot's Investigate interval until the first hostile assessment or a change of task. It excludes investigations that begin with a recent hostile assessment. These are simulation diagnostics, not a measure of combat effectiveness. Campaign outcomes can diverge as soon as the first decision changes.

## Matched two-hour game runs

Both sides were tested on the supply theatre with seeds 6 and 19. Each row compares the original and revised SimCore logic from 04:00 to 06:00 on day one. The recorder diagnostic uses objective events for both factions. The review titles use the opposing faction name.

| Scenario | Active investigations | Unresolved for 60 s or longer | Longest unresolved investigation | Long observation episodes without a hostile label | Air-to-air releases |
| --- | ---: | ---: | ---: | ---: | ---: |
| NATO 6 | 13 → 13 | 5 → 4 | 122 → 90 s | 3/8 → 3/10 | 6 → 7 |
| NATO 19 | 11 → 11 | 0 → 0 | 38 → 34 s | 3/3 → 4/5 | 0 → 3 |
| Warsaw Pact 6 | 17 → 13 | 4 → 1 | 122 → 64 s | 36/39 → 17/31 | 7 → 16 |
| Warsaw Pact 19 | 65 → 76 | 10 → 2 | 190 → 100 s | 80/103 → 104/130 | 22 → 29 |

The longest unresolved investigation fell from 190 to 100 seconds. The share lasting a minute fell from 19 of 106 to 7 of 113. Total time spent in unresolved investigations fell from 2,904 to 2,156 pilot-seconds. Observing a contact without a hostile declaration remained common, including 104 of 130 long episodes in Warsaw Pact 19. The revised runs recorded 53 missile launches and two gun releases. Each had a logged hostile assessment. Neither version had a recorded friendly shot. These few runs cannot establish a friendly-fire rate.

In NATO 19, pilot 65 received a match over the sector relay and declared member 1 of flight 38/1 hostile at 05:50:32. The pilot had six local fixes, the radar observation was 16 seconds old and separation was 6,229 m. In Warsaw Pact 6, member 1 of flight 13/4 correlated tail 43 at 05:23:40 using a 40-second-old controller observation and three local fixes. At 05:24:54 member 2 still held fire on tail 42 despite 22 fixes and a controller match. Nearby friendly traffic made the association ambiguous.
