# Aircraft reconnaissance and ground spotting

## What the commander can order

The planning staff considers camera geometry, light, weather, threat estimates, target uncertainty
and the value of a quick report. A crew may still be sent over an area to find a mobile unit.
For a high oblique pass it flies across the line to the **believed** objective. The planner rejects
an approach or exit that cuts inside the selected offset. The camera can miss a displaced target.
The aircraft's own visual contacts and radar warning receiver are independent of its imagery.

All distances in this table are **game estimates** for the 1985 scenario. A planned offset is
horizontal. A slant limit includes height. A local corridor is measured from the track on the map.
They measure different things. Camera quality is the existing faction value before losses due to
geometry, weather, light or concealment. Even a centred pass can fail.

| Aircraft | Quality | Local corridor | Specialist pass and reporting |
|---|---:|---:|---|
| RF-4C | .85 | 12 km | Conventional film or infrared line scan. Clear daylight or twilight allows a KS-127 class pass 30 km to the side at 9.5 km AGL, fading to zero by 40 km slant. At night or in cloud a radar-equipped flight can use a 24 km offset at 6.5 km AGL, 35 km slant limit, and transmit the radar image. |
| MiG-25RB | .70 | 12 km | Both the conventional and offset routes use 15 km AGL. A 16 km offset at 15 km AGL, 26 km slant limit, in good light. Photographic interpretation after return. No automatic night camera from the all-weather flight flag. |
| Su-17M3 | .60 | 9 km | The reconnaissance assignment represents a pod-equipped aircraft. From the game year 1985 the KKR-1/2 TV or infrared report can be relayed to ground. Strike flights do not inherit it. |
| Saab 105 | .50 | 6 km | Local photography |
| Galeb | .40 | 5 km | Local photography |
| Alouette III | .35 | 3 km | Low, local observation |
| AB 212 | .30 | 3 km | Low, local observation |
| UTVA 75 | .30 | 3 km | Local observation |
| Mi-8 door gun | .25 | 3 km | Low, local observation |

The remaining 28 faction entries, including weapons and drones, have no campaign photo quality.
ELINT, surveillance, pilot reports and attacks on moving columns use their own rules.
The model makes the specialist fit available by task. It does not maintain a separate inventory
of pods, equipped airframes or receiving stations.

## Spotting and reporting

* The live cockpit's visual model already uses the scenario clock, sun, visibility, cloud,
  line of sight and field of view. A night imaging aid can now acquire an unlit ground object
  inside its field. The 1985 sensor file assigns Pave Tack to the F-111F from 1982. The F-4E's
  daylight Pave Spike and TISEO do not confer that ability.
* The campaign uses the planned light period and weather. The played raid samples the sun
  during each pass. Infrared retains more night capability than visible photography and
  suffers in bad weather. Radar imagery can work in darkness and cloud with reduced detail.
  These are probability estimates. Individual terrain occlusion for the reconnaissance camera,
  thermal target contrast, radar processing and link propagation are not simulated.
* Moving-column search and ground opportunities use the existing light factors, with cloud
  penalties. The F-111F has its period infrared aid. Tornado IDS and Su-24 receive partial
  night search credit for their attack radar. A generic night flight rating confers no
  ground imaging capability. Only aircraft eligible for those tasks can use these checks.
* Film is held until the flight survives and the faction's processing delay has elapsed
  (NATO 4 h, Pact 3 h, neutral 5 h, rebels 2 h). In-flight reports use a separate channel,
  800 m estimated uncertainty and a one-minute game interpretation delay. In a continuously
  stepped campaign the ground station queues the image on the air step. In standalone raids
  the campaign receives it at resolution. A later loss cannot recall a sent image.
* Old campaign actions retain the original corridor, planning and random draws during replay.
  The save stores the boundary separately from the earlier jamming update. Existing plans and
  exported recordings can still show old routes.

## Evidence and confidence

* The [1980 reconnaissance proceedings indexed by NASA](https://ntrs.nasa.gov/api/citations/19820005171/downloads/19820005171.pdf#page=25)
  identify the KS-127A long-range system for RF-4s. The [December 1986 Air Force Magazine report](https://www.airandspaceforces.com/app/uploads/1986/12/December1986.pdf#page=41)
  describes imaging beyond twenty miles with the later KS-127B. This supports the scale,
  with low confidence in any numerical ceiling. The game assumes availability of a KS-127
  class fit from 1985 and does not backdate the B model.
* [Air Force Magazine, May 1981](https://www.airandspaceforces.com/app/uploads/2024/09/AFmag_1981_05.pdf#page=148),
  [FAS](https://irp.fas.org/program/collect/rf-4.htm) and [FLYMAG](https://flymag.dk/Magazines/FLYMAG_2017_02.pdf#page=38)
  distinguish infrared, film, APQ-102 and the APD-10 replacement on some RF-4Cs. The game
  models side-looking radar imagery and a ground link for the selected radar fit. It makes
  no claim about a particular synthetic-aperture mode or real-time transmission of film.
* The [16th Air Army reconnaissance history](https://www.16va.be/3.4_la_reco_part1_eng.html)
  distinguishes the KKR-1 and KKR-1/2, including Zima infrared, Chibis TV and the Trassa link.
  Its [Foxbat account](https://www.16va.be/3.4_la_reco_part4_eng.html) distinguishes oblique
  and detailed camera fits and disputed night variants. Confidence is moderate for equipment
  families and low for exact assignment, date, offsets and numerical performance.
* [USAF Museum, Pave Tack](https://www.nationalmuseum.af.mil/Visit/Museum-Exhibits/Fact-Sheets/Display/Article/196740/AFmuseum/ford-aerospace-anavq-26-pave-tack/)
  and the existing sensors.json entries cover the fitted aids. The [RAF Tornado history](https://www.rafmuseum.org.uk/documents/research/RAF-Historical-Society-Journals/Journal-27A-Seminar-Birth-of-Tornado.pdf#page=119)
  and [Su-24 overview](https://en.wikipedia.org/wiki/Sukhoi_Su-24) provide context for
  navigation and attack equipment. The moving-column bonus, local observer distances,
  sensor selection, weather factors and judgement of report urgency are design choices.

Tests are in simcore/tests/test_photography.cpp, test_perception.cpp and test_air_war.cpp.


## Electronic reconnaissance and the two Foxbats

* The [MiG-25RB](https://www.16va.be/3.4_la_reco_part4_eng.html) carries cameras and a
  Romb-family passive receiver. It can cover a gap beyond the front-based ELINT network
  when a campaign emission is sampled during a surviving recce flight. The check uses
  time, interpolated height, horizon and slant distance, independently of the camera.
  It uses the Pact's reduced coverage budget (90 km) and ordinary reporting delay.
  This is an abstract network report. There is no instant photographic link, individual
  frequency matching, or dedicated electronic-only Foxbat variant in the order of battle.
  A passive receiver does not initiate an extra sortie in unsuitable camera weather.
* The BM is a separate suppression aircraft. Its game profile uses 12 km AGL on escort
  and hunter assignments. It no longer copies the strike group's low approach. Both
  variants skip generic planned dives. The preset BM mission retains 200 m formation
  spacing. Actual evasive manoeuvres and pre-update orders can still differ.
* The [RC-135](https://www.af.mil/About-Us/Fact-Sheets/Display/Article/104608/rc-135vw-rivet-joint/)
  and [Il-20M](https://www.globalsecurity.org/military/world/russia/il-20a.htm) contribute
  standing signals coverage through available sorties. Full network depths from the front
  are 250 and 150 km respectively, with 18 and 60 minute reporting delays. Without air
  support depth falls to 60 percent. Neutral ground coverage is 40 km and rebel ELINT is off.
  No separate orbit tracks or Il-20M camera and side-looking radar runs are simulated.
  All heights, collection distances and delays here are scenario estimates.
