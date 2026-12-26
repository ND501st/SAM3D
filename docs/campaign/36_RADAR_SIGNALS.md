# Ground radar signals and Wild Weasel loads

## What the pilot knows

A transmitting radar, a warning in the cockpit, a name on the display and a missile launch are four different events.

1. The campaign checks the individual equipment roster, serviceability, movement and emission schedule. A PRV-11 needs a search cue. A disabled set stops transmitting. One surviving search radar can keep a company on the air if power is available.
2. An aircraft warning needs a working receiver whose coverage includes the signal. The separate Shrike -7 cue described below does not broaden that receiver. The campaign then checks received power, visibility through terrain, an opportunity to hear it and display capacity. The played electromagnetic simulation samples the live emitters. These two clocks can give different time histories.
3. The campaign compares a ground contact against the receiver's threat library. It can display a family, an ambiguous match or an unidentified signal. Simpler displays retain their generic warning. A reported bearing and strength do not determine distance. The recorder keeps the emitter key for the objective view.
4. With an anti-radar missile aboard and a display that supports names, the RWR entry in a fresh campaign recording also states whether the signal falls inside the carried seeker's band. That entry only reports compatibility. A valid launch still requires a recent indication, a matching live channel, suitable distance, an available store and permission under the pilot's current task. The held warning can outlast launch eligibility. A missile already in flight keeps its original tuning as the ground equipment switches modes or goes silent.

For example, an F-4G may receive a surveillance warning near a radar company. The P-14 and P-18 signals lie outside the currently modelled seekers. A separate, active PRV-11 can produce a compatible signal for a different weapon opportunity. Conventional attacks and collateral effects can still damage any component. See [site impacts](35_SITE_IMPACTS.md).

## Scope and assumptions

The [radar watch model](20_RADAR.md) handles search performance. The shared ground signal registry covers P-14, P-18, P-15, PRV-11, S-75, S-125, Kub, Shilka, SON-9 and SON-30. Osa uses its existing electromagnetic definitions. The played post's P-19 keeps its existing library. A silent or unknown equipment type gets no default Osa channel. The played mission bridge also registers active radar companies inside its scene even when the company has no weapons.

The channels, powers, antenna shapes and confidence threshold are **synthetic game values**. They distinguish equipment in the existing broad threat libraries. Their overlaps can cause ambiguous and mistaken identifications. The low-band extension of the APR-38 class is a scenario assumption for the specialist role. No precise receiver sensitivity, tuning, emitter library, seeker subvariant or fielded frequency coverage is claimed. Standard aircraft receivers retain their previous game limits. The seeker assumptions are listed below. The [USAF museum](https://www.nationalmuseum.af.mil/Visit/Museum-Exhibits/Fact-Sheets/Display/Article/196736/mcdonnell-douglas-f-4g-wild-weasel/) describes the aircraft's role. The [NATO historical survey](https://archives.nato.int/uploads/r/nato-archives-online/a/0/c/a0c31a57242d4400722ef4a7fd197a6eda9f37cb5f053d98899ad3c2a7b47104/MC_0262_C_68_DRAFT_ENG_PDP.pdf#page=25) and [US Army equipment guide](https://odin.t2com.army.mil/WEG/Asset/61139386894df50e2081327b0597ca66) give background on the different surveillance and height-finding functions.

A recurrent campaign missile uses a local, single-emitter scene. Played electromagnetic missions can contain other emitters and decoys. Legacy missions without detailed rosters or a warning library use simpler rules. The bridge's non-EM fallback checks known receiver and seeker bands and minimum range but retains aggregate flight timing and a probability roll.

## Interpreting a shared signal

Campaign eligibility and played missions compare the signal against the aircraft's own library. The campaign uses the nominal channel. Played receivers measure it with error. A frequency overlap alone could previously turn a simulated S-125 or Kub radar indication into an Osa guidance warning, depending on list order. The NATO library now has low-confidence timing cues for the game’s Osa search and command signals. They describe the simulated waveforms only.

When two fits score equally, the classifier prefers one supported by more measured features. Equally plausible radars of the same side get a generic radar label. If the radar roles differ, the indication is downgraded to search. A conflict about ownership or whether a signal is radar is unresolved. A contradictory identification cannot authorize a release through the unknown-signal fallback. The classifier never looks up the hidden identity of the emitter.

## Scenario seeker choices

The [Navy training plan](https://man.fas.org/dod-101/sys/smart/docs/ntsp-Agm-88-harm.pdf#page=9) describes broadband capability for the HARM family. It gives no exact early-model exclusions for this scenario. The game retains the Standard ARM baseline independently of the aircraft receiver. Early HARM includes the UHF surveillance group by default on the evidence below. To compare with the earlier conservative model, use `agm88a_class_legacy` in place of `agm88a_class_harm` in the scenario's F-4G default and final dated entry. The limited-issue rule uses that same final entry.

[Air Power Australia's historical survey](https://www.ausairpower.net/APA-Rus-ASM.html) distinguishes the original Kh-58 from later seeker developments. Precise 1985 fits and issue shares remain uncertain. SAM3D groups the early family into three fictional alternatives, with a deterministic mixed issue when there is no useful briefing. The existing `kh58_class` is the middle group and remains the default for scripted scenarios. The other two are `kh58_class_low` and `kh58_class_high`. Together they represent alternative loads. An aircraft cannot switch heads after detecting a signal.

In the EM library, `seeker_variants` can override the name, ID, coverage and provenance, with an optional earliest briefing year and a dedicated store indication. They inherit missile motion, memory, range and damage. The aircraft's optional `arm_seeker_fits` lists the choices for a fixed missile family. Removing this list restores the single default. New IDs need the parent munition's visual alias. The loader rejects duplicate or unrelated heads and invalid coverage intervals. New campaigns reserve individual rounds from the [variant inventory](37_ARM_STORES.md). The load stays with the aircraft through handoff, changes of task and save reconstruction. Older campaigns can still carry one fit per flight.

### Choosing a head at briefing

[Air Force Magazine, May 1985, p. 165](https://www.airandspaceforces.com/app/uploads/1985/05/May1985_72.pdf#page=165) describes detachable seeker sections with different frequency coverage. The [Shrike development history and variant table](https://designation-systems.net/dusrm/m-45.html) identifies fixed seeker coverage and the need to anticipate the emitter type when planning. The [China Lake museum display photographed by Youngjim](https://commons.wikimedia.org/wiki/File:AGM-45_Shrike_seeker_display_2_of_2.jpg) names Flat Face as an intended target of the production AGM-45A-7 and labels the -8 developmental. The [US Army equipment guide](https://odin.tradoc.army.mil/exports/pdf/e703a1439c9ce84a7f503ae109513d78e7704547.pdf#page=2) distinguishes the P-15 from the related P-19. This is evidence of design intent, independent of a documented combat kill. The museum entry conflicts with some secondary band labels. The game models one -7 family fit for the P-15, retaining the existing Shrike flight and damage model. The numerical separation between the game P-15 and P-19 is synthetic. It is not a claim about real hardware. No -8 is available.

A direct P-15 report can select the -7 from 1968, using the exhibit's first production year as an issue estimate. When only a standard S-125 family is reported, a stable draw from callsign and report key assigns roughly one in three hunter or suppression briefs to the expected search component. Other briefs retain the reported fire-control family. This share is a game choice. A missing, misplaced, damaged or silent set can leave a flight without a usable indication.

The -7 carries a dedicated simulated store indication. It is sampled separately from cockpit warnings, with the existing signal and visibility checks. It gives no new general warning coverage, vanishes with the last round and cannot grant compatibility to another Shrike. The P-14 and P-18 remain outside the seeker set. See [Standard ARM seeker history](../research/AGM_78_SEEKER_HISTORY.md) for why these choices are specific to Shrike.

The planner looks at the reported family for the hunter's objective or the defence assigned to the suppression flight. An unidentified objective can lead to a briefing about a known defence along the route. Outside the search briefs described above, the planner tests the group's reported tracking channel before its search channel. If the report's combined existence, operating and authenticity score falls below 0.4, or no choice fits, the flight gets its normal issue. The F-4E falls back to broad Shrike. Including the base model in the list requests a mixed fallback, as for the MiG-25BM. The F-4G draws its preferred primary type from the dated allocation. This distinction is a game rule.

Each choice uses the faction's reported family. A mistaken report can give the flight an unsuitable load, even when its objective really is a radar. A radar company with no identified model in its report cannot reveal its exact antenna roster to the briefing. Each aircraft has its own numbered stations. Campaign Review displays the assigned variant of each round. The theatre ledger records stock by variant.

## Historical cross-checks

A reported strike, loss of function, direct impact and confirmed guidance on a particular signal are different claims. A radar company can include several emitting sets. An account of the loss of a site alone cannot identify the damaged component or establish what the missile followed.

| Incident | What the source supports | Game interpretation |
| --- | --- | --- |
| Libya, March and April 1986 | The [Soviet air defence study led by V. S. Yaroshenko, §§3.3–3.4](https://militera.lib.ru/science/sb_libya1986/sb_libya1986.html) explicitly attributes P-15 and P-19 outages to HARM around Tripoli. It also lists Osa vehicles and describes SNR-75, SNR-125 and Kvadrat radar losses at Benghazi. The authors report no observed ARM use against metre-wave sets or height finders there. | Include the P-15 and played P-19 in the HARM profile. Retain the P-14 and P-18 exclusions as provisional game assumptions. A missing observation in one operation cannot establish a technical limit. The specific Osa channel and the weapon for each Benghazi casualty are unconfirmed. |
| Petrovčić, 18 April 1999 | [Belgrade official gazette, 25 July 2019](https://www.sllistbeograd.rs/pdf/download/1339/#page=14) documents a direct anti-radar missile hit on a P-15 cabin. [Dragan Stanković, appendix 1, printed p. 64](https://iskp.co.rs/wp-content/uploads/2022/03/ZBORNIK-NATO-2022.pdf#page=65) records its destruction. | A second case of this radar being hit. Neither record identifies the missile model. |
| Yugoslavia, May 1999 | [Stanković, printed p. 55](https://iskp.co.rs/wp-content/uploads/2022/03/ZBORNIK-NATO-2022.pdf#page=56) records damage to P-18 cabling on 11 May and an attack on a P-18 on 15 May. The report describes mixed ordnance and does not tie either incident to a particular ARM. | Keep collateral and conventional damage possible. The accounts do not justify adding direct HARM compatibility. |
| Vietnam, December 1972 | A [Vietnamese retrospective](https://dantri.com.vn/the-gioi/quyet-dau-voi-uncle-sam-tren-bau-troi-ha-noiiii-1375961908.htm) reports hits on two PRV-11s in its discussion of Shrike. It also lists SON-9 among radars attacked. | Secondary evidence for height-finder exposure, with lower confidence in the specific weapon. No confirmed SON-9 kill inferred. |

The [US Navy program history](https://www.govinfo.gov/content/pkg/GOVPUB-D202-PURL-gpo39984/pdf/GOVPUB-D202-PURL-gpo39984.pdf#page=59) dates HARM’s combat debut to Libya in 1986. This corroborates the weapon family and timing. It does not identify the radar at each impact. Applying the 1986 account to the game's limited 1985 F-4G inventory is an inference. The actual seeker revision and precise limits remain unknown. No change to Standard ARM or Kh-58 coverage follows from a HARM report.

## F-4G transition

| Campaign year | F-4G allocation |
| --- | --- |
| Before the first dated missile entry | No dated ARM available |
| 1969–1984, if the type is present | AGM-78B |
| 1985 | Approximately 25% of flights with AGM-88A, remainder AGM-78B |
| 1986 | Approximately 50% with AGM-88A, remainder AGM-78B |
| 1987 onward | AGM-88A |

The dates in the equipment schedule refer to missile availability. The table does not date entry into service of the aircraft. The shares are game choices. In an [August 1985 manufacturer advertisement](https://www.airandspaceforces.com/app/uploads/1985/08/August1985.pdf#page=61), Texas Instruments reported deliveries to F-4G squadrons. [Air Force Magazine in February 1986](https://www.airandspaceforces.com/app/uploads/1986/02/February1986.pdf#page=37) described operational use by the 52d Tactical Fighter Wing at Spangdahlem and other units receiving the missile. These reports support a transition before the general 1987 date in the project's secondary service table. They do not give an inventory percentage.

The dated F-4G schedule describes the preferred primary weapon before inventory checks. Repeated callsigns get the same draw. Stock limits and briefing information can change actual issue. A Standard-equipped F-4G can also carry a Shrike. F-4Es keep Shrikes and MiG-25BMs carry the Kh-58 family. Each aircraft spends only its own rounds. The transition grants no extra stations or launch opportunities.

## Regression checks

The ground signal regression compares 18 shared search and tracking profiles plus a separately loaded played P-19 with eleven carrier and seeker combinations, including the legacy HARM profile. It checks both acceptance and rejection. It also checks that radar-only emissions never produce a launch warning. Eligibility alone says nothing about detection probability, tactical permission, launch or impact.

Use the test filters `waves bring`, `ground signals`, `strategic ARM seeker`, `em arm:`, `arm drill:`, `an ARM carrier`, `site impacts: played` and `neighbours, guns and ARMs`. Compare save/replay flight IDs, assigned weapons, launch rows, losses and receiver reports in a new campaign. Old recordings keep their original events. The campaign save reconstructs planned flights by replay, so old saves can produce different results under the revised rules.
