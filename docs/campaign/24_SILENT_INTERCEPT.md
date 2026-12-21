# Fighter emissions on a controlled intercept

## Evidence and scope

East German pilot Michael Wegerich describes repeated practice flying intercepts under Lazur guidance without spoken radio calls in [the OldJets MiG-21 history](https://www.oldjets.net/mig-21-fishbed.html). The same account distinguishes differently equipped MiG-21 variants. The [East German radar troops' WP-1M technical record](https://www.nva-futt.de/besonderheiten/technik/tta/wp1m.html) describes compatible airborne command receivers. Confidence is high in the ability to give a properly equipped interceptor steering orders without a voice conversation.

[The Centre for Air Power Studies review of MiG-23MF operations, pp. 7–8](https://capssindia.org/wp-content/uploads/2025/06/CAPS_Reminiscences-of-IAF_APS-SS_24-_6_25.pdf#page=7) discusses Lazur-M and radar standby during an externally controlled approach. It also illustrates the dependence on compatible ground infrastructure. Confidence is moderate in late activation as an option. None of these sources establishes a Warsaw Pact probability, a standard night preference or a universal last-second switch-on.

The ground transmitter still radiates. Suppressing a fighter's search radar removes one possible source of RWR alerts. Opposing radars can still find the aircraft. The [USAF description of the E-3](https://www.af.mil/About-Us/Fact-Sheets/Display/Article/104504/e-3-sentry-awacs/) describes its independent surveillance role. Visual, IRST, ground observer and controller reporting remain active in the campaign. An earlier warning or contact can persist until its normal expiry.

## Game decisions

This extends the existing short offset manoeuvre with an independent decision on an earlier, controller-supported leg. See `silent_intercept.hpp` and `pilot_emissions.inl`. All timings, thresholds and probabilities here are game estimates.

* Pannonian patrol and alert fighters retain the dated vector actually given to them. As in the existing order model, the MiG-23ML on an automated order can receive commands without a voice readback. The local MiG-21MF continues to use voice vectors. A voice-controlled fighter can limit outgoing calls after acknowledgement. No extra Lazur fit is assumed.
* Visiting CAP, sweep and escort pilots can use the existing copied GCI or AWACS warning. This uses the flight radio abstraction. It does not assume every visiting fighter is fitted with an automated command receiver. A relay retains the original observation time. Sightings by ground observers alone cannot supply a vector.
* Eligibility requires an airborne, armed, available fighter with a search set and a sufficiently fresh controller plot. Pilots in the same element share a seeded draw on a given flight report. Each aircraft checks its own circumstances. A failed draw cannot be repeated each two-second scan.
* The decision uses reported motion confidence, report age and error, skill, radio discipline, surveillance source, passive equipment and visibility. A crossing course can influence the choice only with evidence of target motion. Poor visibility makes unaided waiting less attractive. Darkness gives no universal advantage.
* Standby disables new onboard radar returns and that fighter's transmission to RWR receivers. The slower flight observation pass consults a history of the actual transmitter state. An external cue supplies neither a local lock nor positive identification. Semi-active launches still require local radar and ongoing guidance takes priority.
* Search resumes for local acquisition, uncertainty, stale information, a changed assignment, local contact or a warning. A change of which member of the same flight supplied a return preserves the assignment. An aircraft can make another choice after the cooldown on fresh evidence. The earlier short offset behaviour remains available.
* Routine voice discipline is separate from radar standby. Weapons, losses, urgent smoke warnings and commitment handoffs remain possible. Controller reception continues. This is not a simulation of every onboard radio, IFF reply, data transmission, warm-up cycle or intercepted waveform.

## Review and compatibility

In objective truth, select the individual aircraft with sortie events enabled. **Radar standby** records the source, plot age, motion confidence and voice policy. **Radar search** records the exit reason for thirty seconds. The timeline retains both decisions. A resumed search is no guarantee of acquisition. The pilot decision is hidden in participant views. Radio and RWR evidence remain available under their existing visibility rules.

The new `silent_intercepts` replay flag defaults on for new campaigns using recurrent flight perception and active pilot decisions. Old saves with no flag retain previous behaviour. This changes the shared campaign core. It does not add a cockpit control or a separate scripted encounter mode.

Run the review tests, then `python tools/review/emissions.py <logs...>` to check each completed silent window for conflicting individual search returns, new RWR indications and routine contact updates. The browser test in `tools/review/radar.cjs` checks the inspector, time reversal and faction filtering.
