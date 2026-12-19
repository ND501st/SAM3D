#pragma once

#include "CoreMinimal.h"
#include "SimCoreIncludes.h"

#include <map>
#include "SimEmLayer.h"
#include "Subsystems/WorldSubsystem.h"
#include "SimWorldSubsystem.generated.h"

namespace simcore { namespace review { class Recorder; } }

class ACesium3DTileset;
class USimKnowledgeComponent;
class USimCrewSeatComponent;
class ACesiumGeoreference;
class ASimMapActor;

/** Snapshot of one simulated entity, converted to Unreal units (cm, degrees). */
USTRUCT(BlueprintType)
struct SAM3D_API FSimEntityState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	int32 Id = -1;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	bool bIsMissile = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	bool bAlive = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	FVector Velocity = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	FRotator Rotation = FRotator::ZeroRotator;

	/** A ground vehicle of the player's battery, or a dummy position (roadmap 7.7). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	bool bIsGround = false;

	/** launcher, reload, command_post, maintenance, dummy (ground entities only). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	FString Kind;

	/** A battery vehicle set up in position (its mast raised, for the PU-12M). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	bool bDeployed = false;

	/** The basic model it is drawn with (data/scenery/basic_models.json, docs/scenery/): the scenario target's own
	 *  model, else its class's; our missiles' and the battery vehicles' by their kind. Empty: no model known. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	FString Model;

	/** The simulation time of this state (s): drawn between steps it is carried on by Velocity to the render time
	 *  (USimWorldSubsystem::GetRenderTimeSeconds, docs/fx/README.md 4.3). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	double SimTimeSeconds = 0.0;

	/** Ours: our battery's vehicles and missiles, an aircraft of our side (ScenarioTarget::friendly). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	bool bFriendly = false;

	/** A weapon falling or flying to the ground (a bomb, an air-to-ground or cruise missile: ScenarioTarget::weapon). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	bool bIsWeapon = false;

	/** How long it may be carried on by Velocity before its lowest point meets the ground (s; roadmap R5): an aircraft or
	 *  weapon diving at the ground is not drawn into it between steps. Negative: no limit. */
	double GroundClearSeconds = -1.0;
	// Flight-line aircraft keep their display actor through successive turnarounds.
	bool bFlightLine = false;
	double GearExtension = 0.;
	bool bHose = false, bProbe = false;
};

/** Something standing in the world that the views visit but that is no entity: an air defence site near the scenario, a
 *  scenery model, a theatre object on the map (F12, USimViewComponent). */
USTRUCT(BlueprintType)
struct SAM3D_API FSimViewPlace
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Views")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Views")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Views")
	bool bFriendly = true;

	/** Roughly how big it is (m), for how far the camera stands off. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Views")
	double SizeM = 30.0;
};

/** Where and how one of our missiles left the launcher, from the fx feed's MissileLaunch (its drawn path starts there). */
struct FSimFxMissileLaunch
{
	simcore::Vec3 Position;
	simcore::Vec3 Velocity;
	double TimeSeconds = 0.0;
	double EndTimeSeconds = 0.0;
	/** The munition it is drawn with (the event's weapon resolved in the munitions library); empty: our system's. */
	FString Model;
};

/** An aircraft's name and basic model, looked up once per scenario (not per frame). */
struct FSimAircraftLook
{
	FString Name;
	FString Model;
	bool bFriendly = false;
	bool bIsWeapon = false;
};

/** One enemy the game's campaign can be fought against (data/campaign/campaigns.json; track O, O1). */
struct FSimCampaignChoice
{
	FString Id;
	FString Label;
	FString Line;
	/** The mission the war opens with ("scenarios/....json"). */
	FString Mission;
	bool bPlayable = false;
	/** Why not yet, for one that isn't playable. */
	FString NotYet;
};

/** One mark on the PU-12 plotting board (samsim_osa p20 notation). */
USTRUCT(BlueprintType)
struct SAM3D_API FSimBoardMark
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Board")
	int32 Number = 0;

	/** The plot (minute) it was written at: 1, 2, ... */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Board")
	int32 Stamp = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Board")
	int32 HeightHm = 0;

	/** Type and formation digits (e.g. 21: training target, one aircraft; bguir_tsp). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Board")
	int32 Code = 0;

	/** Metres east and north of the battery. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Board")
	FVector2D EastNorthMeters = FVector2D::ZeroVector;
};

/** One launcher on the PU-12M's IT-1 / IT-2 boards: what its reports on the battery net told the post. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimLauncherStatus
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|PU12M")
	FString Callsign;

	/** unknown, march, ready, engaging, launched, out of missiles (simcore::LauncherStateName). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|PU12M")
	FString State;

	/** Missiles it reported (-1: not reported). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|PU12M")
	int32 Missiles = -1;

	/** The target it reported (0: none). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|PU12M")
	int32 TargetNumber = 0;
};

/** A radio or intercom message the crew heard. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimRadioMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Radio")
	double TimeSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Radio")
	FString Net;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Radio")
	FString From;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Radio")
	FString Text;

	/** A crew callout (voiced from the callout bus), not the radio log's own line. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Radio")
	bool bCallout = false;

	/** The seats that heard it are known (the voice paths: headsets and boxes, docs/crew/12_COMMUNICATIONS.md). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Radio")
	bool bRouted = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Radio")
	TArray<FString> HeardBy;

	/** Did this seat hear it? Everyone when not routed (no voice paths modelled). */
	bool HeardAt(const FString& Station) const { return !bRouted || HeardBy.Contains(Station); }
};

/** A paper handed in to a seat by the chain of command (roadmap P1, simcore/session_deliveries.hpp): in its map case from
 *  the time it came. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimPaper
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Command")
	double TimeSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Command")
	FString Title;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Command")
	FString Text;

	/** Who brought it (and from whom). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Command")
	FString From;

	/** The hour it was handed in, on the session's day clock ("21:40"). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Command")
	FString Clock;
};

/** Track O, O5: a crew's mark for the day as the battery commander would write it now: from his log, or his own. */
struct SAM3D_API FSimCrewMark
{
	FString Crew;
	int32 Grade = 5;
	FString Reasons;
	bool bByPlayer = false;
};

/** A seat's voice paths as the man in it has them in front of him: his headset, his box and what it is on, its lamps. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimSeatComms
{
	GENERATED_BODY()

	/** The vehicle models headsets and boxes at all. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	bool bVoice = false;

	/** The seat has no box (the PU-12M's plotter): it hears only the cabin. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	bool bUnboxed = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	bool bHeadset = false;

	/** The boxes powered (the R-124's A-1 not at ВЫКЛ; the PU-12M's 27 V and, for the RTK-1, its own switch). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	bool bPowered = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	FString BoxName;

	/** What the box is turned to: "ВС", a set's name, or "off". */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	FString Channel;

	/** A second set the box receives (the RTK-1), or empty. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	FString Monitor;

	/** The sets the box reaches, and whether each hears its net now (the РСТ lamps). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	TArray<FString> SetNames;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	TArray<bool> SetLive;

	/** Another box calls this one (its call lamp). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	bool bCalled = false;

	/** Lines ringing on this seat's box (the RTK-1's), 1-5. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	TArray<int32> RingingLines;

	/** The lines raised on the box. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	TArray<int32> LinesUp;

	/** The seat's telephone (the Osa's TA-57) rings, or its handset is taken. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	bool bPhoneRinging = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Voice")
	bool bPhoneTaken = false;
};

/** A seat's best next move from the drill master (docs/crew/06_REFERENCE_PERFORMER.md): the assistance overlay's data. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimDrillAdvice
{
	GENERATED_BODY()

	/** False when the seat has nothing to do toward the task (or there is no crew data). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Station;

	/** The control to move (highlight it in the cabin) and the position to set. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Control;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	int32 Position = 0;

	/** The drill it belongs to ("" for a single switch). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Procedure;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Description;

	/** When the ideal crew does it, seconds from now (about the reaction time: now). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	double DueInSeconds = 0.0;

	/** Why, nearest reason first, up to the task. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	TArray<FString> Why;

	/** The task it aims at (ready_halted, captured, launched). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Task;

	/** Demonstrate level: the seat's NPC is about to make this move (the player watches). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	bool bDemonstrating = false;
};

/** A player's move at a held seat, judged against the drill master's best (docs/crew/08_TRAINING_AND_ASSISTANCE.md). */
USTRUCT(BlueprintType)
struct SAM3D_API FSimMoveVerdict
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	double TimeSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Control;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	int32 Position = 0;

	/** The drill master's best move, or as good. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	bool bBest = true;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString BestControl;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString BestDescription;

	/** How much later the task is done than after the best move. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	double CostSeconds = 0.0;
};

/** One move the helper shows for the seat a player holds (simcore/helper.hpp, docs/crew/14_HELPER.md): what that seat's
 *  NPC would do now, in the lessons' terms. Kind: control, wheel, order, report, designate, plot, halt or wait. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimHelpStep
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString Kind;

	/** Where it comes from: duty (the NPC would have done it already), drill (the order's next step), wheel, wait, ahead
	 *  (the drill master, nobody will order the seat), demonstrate. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString Source;

	/** Why, one line: the NPC's rule, the drill's step. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString Rule;

	/** The move in a few words, for the hint line. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString Text;

	/** A control or wheel to work (highlight it in the cabin), its label and the position or mark. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString Control;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString ControlLabel;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	int32 Position = -1;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString PositionLabel;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	double Target = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	double Value = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	bool bOnMark = false;

	/** An order or report: its callout id (the crew menu's line) and words. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString Callout;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString WordsRu;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString WordsEn;

	/** A target to give a launcher or plot: its number on the board, and the launcher. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	int32 Number = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString Callsign;

	/** What the move waits for (a wait), or why the menu would refuse the order now. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString WaitingFor;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString Blocked;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	double DueInSeconds = 0.0;
};

/** The helper for one seat at the level set (simcore::HelpFor). */
USTRUCT(BlueprintType)
struct SAM3D_API FSimSeatHelp
{
	GENERATED_BODY()

	/** The level: unassisted (off), hint, guided (on), demonstrate, exam. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	FString Level;

	/** The level shows the moves now (on; hints once the player has hesitated longer than his seat's NPC would). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	bool bShown = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	bool bHesitating = false;

	/** Best first. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Helper")
	TArray<FSimHelpStep> Steps;
};

/** A prepared position's works at one place (roadmap 7.6): where, which way, the emplacement, the net. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimPositionWorkState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Battery")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Battery")
	double YawDeg = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Battery")
	bool bEmplacement = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Battery")
	bool bNets = false;
};

/** One line of the crew menu: an order (the commander's seat) or a report (any other seat), from the crew data. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimCrewMenuEntry
{
	GENERATED_BODY()

	/** The callout id (GiveCrewOrder for an order, PlayerSay for a report). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Ru;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString En;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	bool bOrder = false;

	/** An order that can be carried out now (the honest menu greys the others, docs/crew/07_COMMANDER_MODE.md). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	bool bAvailable = true;

	/** Why not, in Russian and English. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Reason;

	/** The radial menu's sector that holds it (an index into GetCrewMenuSectors; one past them: a line the menu's data
	 *  misses, in a sector "Other" of its own). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	int32 Sector = INDEX_NONE;

	/** Whom it is said to (an order: the seat that carries it out, or "crew"; a radio line: "battery"), for the menu's
	 *  seat-first ring. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Doer;
};

/** A group on the radial crew menu's first ring: a sector of lines by subject (the crew data's "menu"), or, seat first,
 *  whom the commander's orders are said to (docs/crew/15_TALK.md section 5). */
USTRUCT(BlueprintType)
struct SAM3D_API FSimCrewMenuGroup
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Ru;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString En;
};

/** One place on the radial crew menu's ring as it is drawn: a group (a sector or a seat) or a line. Places are fixed:
 *  the first at the top, then clockwise, 45 degrees apart; a line that can't be said now keeps its place, greyed. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimCrewMenuSlot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Ru;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString En;

	/** Why it can't be said now; empty when it can. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Reason;

	/** A group with none of this seat's lines: drawn faint, in its place. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	bool bEmpty = false;

	/** The lesson's line or the helper's pick, or the group that holds it. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	bool bAdvised = false;

	/** A line: its index in the menu's entries; INDEX_NONE for a group. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	int32 Entry = INDEX_NONE;
};

/** A target as one crewman knows it: what reached him through his own instruments and his ears (simcore CrewPicture),
 *  never the truth. The "what I've heard" page (docs/crew/15_TALK.md section 6). */
USTRUCT(BlueprintType)
struct SAM3D_API FSimHeardTarget
{
	GENERATED_BODY()

	/** The number it was designated by (0: none heard). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	int32 Number = 0;

	/** Its azimuth in thousandths ("05-40"; empty: not known), and whether it is a true azimuth (a designation's). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Azimuth;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	bool bTrueAzimuth = false;

	/** Range (km) and height (m), negative when not known. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	double RangeKm = -1.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	double HeightM = -1.0;

	/** How long ago he learnt it, and from what ("scope", "told by Senior operator", "radio"). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	double AgeSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	FString Source;

	/** Answered the IFF or reported a friend; asked and didn't answer. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	bool bFriendly = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Crew")
	bool bNoReply = false;
};

/** One of the battery's other launchers in the fight (battery_fire.hpp). */
USTRUCT(BlueprintType)
struct SAM3D_API FSimBatteryShooter
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Battery")
	FString Callsign;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Battery")
	int32 Missiles = 0;

	/** Its target ("" for none), and what it is doing: idle, acquiring, tracking, preparing, in flight. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Battery")
	FString Target;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Battery")
	FString Phase;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Battery")
	bool bDeployed = false;
};

UENUM(BlueprintType)
enum class ESimEventType : uint8
{
	MissileLaunched,
	MissileDetonated,
	MissileMissed,
	MissileSelfDestructed,
	MissileHitGround,
	AircraftDestroyed
};

USTRUCT(BlueprintType)
struct SAM3D_API FSimEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	ESimEventType Type = ESimEventType::MissileLaunched;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	double TimeSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	int32 MissileId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	int32 AircraftId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Sim")
	double MissDistanceMeters = 0.0;
};

/** State of one piece of equipment behind the console (simcore::SubsystemState). */
UENUM(BlueprintType)
enum class ESimSubsystemState : uint8
{
	Off,
	Starting,
	Ready,
	Stopping,
	Fault
};

/** One line of the session debrief: crew report, fault, deviation, sensor event, launch, hit or miss. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimDebriefEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Scenario")
	double TimeSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Scenario")
	FString Kind;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Scenario")
	FString Who;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Scenario")
	FString What;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Scenario")
	FString Detail;
};

/** What happened when the player moved a control (simcore::StepResult). */
UENUM(BlueprintType)
enum class ESimPlayerActionResult : uint8
{
	/** Moved; no procedure is being judged (free play), or it is already complete. */
	Moved,
	/** Moved; the correct next step of the player's procedure. */
	Accepted,
	/** Moved; the correct step, but before its lamp/condition. Counted in the debrief. */
	AcceptedEarly,
	/** Moved; not the step that was due. Counted in the debrief. */
	OutOfOrder,
	/** Not moved: the correct step, but too soon after the previous one. */
	NotYet,
	/** Not moved: a closed cover or lock, or a key switch jumping a position. */
	Blocked,
	/** Not moved: no such control or position, or no scenario running. */
	Invalid,
	/** Multiplayer crew, network client: sent to the server; the console shows the result when the next snapshot comes. */
	Sent
};

/** A seat the player can start a mission in (the missions menu; simcore/missions.hpp). */
USTRUCT(BlueprintType)
struct SAM3D_API FSimMissionSeat
{
	GENERATED_BODY()

	/** The console's station id (the SimSeat option). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Label;

	/** Whoever sits here gives the orders (the crew data's commander_seat): the game's "in command" half. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	bool bCommands = false;

	/** The crewman in it and what he does (data/crew/<system>_crew.json), for the menu's choice of who to play. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Title;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	TArray<FString> Duties;
};

/** A vehicle a mission can start in: one for a scenario, the Osa and the PU-12M in a battery link. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimMissionVehicle
{
	GENERATED_BODY()

	/** "" for a plain scenario; "osa" or "post" in a battery link (the SimVehicle option). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Label;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString SystemId;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	TArray<FSimMissionSeat> Seats;
};

/** A mission of the menu (data/scenarios/missions.json): its scenario's name and description, where it can start. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimMission
{
	GENERATED_BODY()

	/** The scenario file's base name (the SimMission option): scenarios/<Id>.json. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Title;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString GroupId;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString GroupLabel;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString GroupNotes;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Description;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	bool bLink = false;

	/** The level it plays in (e.g. /Game/Maps/KesmarkRange); empty: the menu's own level. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Level;

	/** The guide shown over it (data/tutorials/, the SimTutorial option); empty: none. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Tutorial;

	/** Where the menu starts the player by default: a seat id, "outside", or empty for the commander's seat. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	FString Start;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	TArray<FSimMissionVehicle> Vehicles;

	/** The mission holds its own time of day (missions.json "time": "fixed"; roadmap R7). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	bool bTimeFixed = false;

	/** The time presets offered, in order (simcore::TimePresetName: mission, dawn, day, dusk, night, hour); the first is the mission's own. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	TArray<FString> TimeOptions;

	/** The menu's words for each, by the scenario's sun ("Dusk 17:08"). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	TArray<FString> TimeLabels;

	/** The local hour of the mission's own start (for the menu's hour choice). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Missions")
	float StartHour = 10.5f;
};

/** What a lesson's step asks of the learner now (simcore::TutorialStatus::Phase). */
UENUM(BlueprintType)
enum class ESimTutorialPhase : uint8
{
	None,
	/** Read, then Enter. */
	Read,
	/** The action can't be done yet: WaitText says what for. */
	Wait,
	/** Do it: the highlighted control, wheel, order or report. */
	Act,
	/** Nothing to do: the step waits for the crew or the world (WaitText). */
	Watch,
	/** The lesson's last step. */
	End
};

/** The lesson's step on the screen (data/tutorials/, simcore/tutorial.hpp): what it says, what it asks, and its state. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimTutorialStep
{
	GENERATED_BODY()

	/** The lesson's title. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Guide;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Chapter;

	/** 1-based, of Count. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	int32 Number = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	int32 Count = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Title;

	/** What to do, a sentence or two each. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	TArray<FString> Lines;

	/** One sentence: what the action is for. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Why;

	/** The keys for it, one line. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Hint;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	ESimTutorialPhase Phase = ESimTutorialPhase::None;

	/** What the step waits for, in words (Wait and Watch). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString WaitText;

	/** The control or wheel to work ("" none), its label and its station. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Control;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString ControlLabel;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Station;

	/** A job done outside: the place it is worked at and its label ("" a control inside). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Place;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString PlaceLabel;

	/** Where the learner's body must go before he can work it, in words ("" he is there): out to the place, or back in. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Away;

	/** The position to set and its label; the position now. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	int32 Position = -1;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString PositionLabel;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	int32 CurrentPosition = -1;

	/** A wheel: the mark (when known), how close, the wheel now, whether it wraps at 360 and is on the mark. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	bool bWheel = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	bool bTargetKnown = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	double Target = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	double Tolerance = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	double Value = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	bool bWraps = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	bool bOnMark = false;

	/** An order to give or a report to make from the crew menu: its id and words. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Order;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString OrderRu;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString OrderEn;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	bool bReport = false;

	/** A panel, display, lamp or control to point at (a tour step), else the step's control. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Look;

	/** The learner's last move off the step, in words. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Feedback;

	/** The lesson runs time faster while this step waits. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	bool bFastForward = false;

	/** The lesson's seat ("" any) and whether only the step's control works. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString Seat;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	bool bStrict = false;

	/** The step's finishing conditions as written (for scripted checks). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	TArray<FString> DoneWhen;

	/** The last step: it stays. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	bool bLast = false;

	/** Gone back to (Backspace): shown again to read; Enter moves on. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	bool bReview = false;

	/** Skipped (N): the instructor is doing it. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	bool bInstructor = false;

	/** There is a step to go back to. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	bool bCanGoBack = false;

	/** Real seconds since this step came up (to mark a new step). */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	float ShownSeconds = 0.0f;

	/** The step done just before this one and how long ago (real s), for the tick that marks it done. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	FString LastDone;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Tutorial")
	float LastDoneSeconds = 1000.0f;
};

/** A target as the trainer's instructor sees it (roadmap 10.3): the truth, for his seat only. */
USTRUCT(BlueprintType)
struct SAM3D_API FSimInstructorTrack
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Instructor")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Instructor")
	FString Name;

	/** Range from the vehicle, km, and true azimuth from north, degrees. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Instructor")
	double RangeKm = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Instructor")
	double AzimuthDeg = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Instructor")
	double HeadingDeg = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Instructor")
	double SpeedMps = 0.0;

	/** Height above the ground, m. */
	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Instructor")
	double AglM = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Instructor")
	bool bHeld = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Instructor")
	bool bHasJammer = false;

	UPROPERTY(BlueprintReadOnly, Category = "SAM3D|Instructor")
	bool bJamming = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSimEvent, const FSimEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSimDebriefEntry, const FSimDebriefEntry&, Entry);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSimTerrainReady, bool, bSucceeded);

/**
 * Owns the simulation for a game world and advances it at a fixed rate.
 *
 * Two modes:
 *   - Demo: a bare simcore::World with the generic placeholder radar/missile demo (StartDemoScenario).
 *   - Scenario: a simcore::ScenarioRunner loaded from data/scenarios/<file>.json, with the unit's console,
 *     crew, gameplay engagement model and debrief (LoadScenario). The console API below works in this mode.
 *
 * Coordinates: simcore works in ENU metres at the scenario origin. With a Cesium georeference set
 * (SetGeoreference), positions convert ENU -> lat/lon/height -> Unreal through the georeference, which also
 * handles Earth curvature. Without one, a flat mapping is used: Unreal X = North, Y = East, Z = Up (cm).
 */
UCLASS()
class SAM3D_API USimWorldSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// USubsystem / FTickableGameObject
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// ------------------------------------------------------------------ demo mode

	/** Create a fresh demo simulation anchored at a geodetic origin. Ends any running scenario. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Sim")
	void ResetSimulation(double OriginLatitudeDeg, double OriginLongitudeDeg, double OriginAltitudeM);

	/** One generic radar + launcher at the origin vs. one inbound target, with automatic fire control. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Sim")
	void StartDemoScenario();

	// ------------------------------------------------------------------ scenario mode

	/**
	 * Load and start a scenario. ScenarioFile is relative to the data folder (e.g. "scenarios/osa_practice.json").
	 * The data folder is the repo's data/ (two levels above the .uproject) unless DataDirectory is set.
	 */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Scenario")
	bool LoadScenario(const FString& ScenarioFile, FString& OutError);

	UFUNCTION(BlueprintPure, Category = "SAM3D|Scenario")
	bool IsScenarioRunning() const { return Runner != nullptr; }

	UFUNCTION(BlueprintPure, Category = "SAM3D|Scenario")
	bool IsScenarioFinished() const;

	/** Scenario origin as (longitude, latitude, height) in degrees and metres, the order Cesium uses. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Scenario")
	FVector GetOriginLongitudeLatitudeHeight() const;

	UFUNCTION(BlueprintPure, Category = "SAM3D|Scenario")
	FString GetDebriefText() const;

	/** Where the search antenna points (true azimuth from north, degrees) when the EM layer turns it; false without
	 *  one (the gameplay rules have no antenna). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Sim")
	bool GetSearchAntennaAzimuth(double& OutTrueAzimuthDeg) const;

	/** The running scenario's name (its file's "name"). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Scenario")
	FString GetScenarioName() const;

	/** The missions menu's list (data/scenarios/missions.json, simcore/missions.hpp): each mission with its scenario's
	 *  name and description and the vehicles and seats it starts in. False with OutError if the catalogue doesn't load. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Missions")
	bool GetMissions(TArray<FSimMission>& OutMissions, FString& OutError) const;

	/** A launch option: the level URL's ?Key=Value (a mission started from the menu), else the command line's
	 *  -Key=Value. Empty if neither has it. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Missions")
	FString GetLaunchOption(const FString& Key) const;

	/** The level URL carries ?Key (with or without a value). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Missions")
	bool HasUrlOption(const FString& Key) const;

	// ------------------------------------------------------------------ the campaign (track O, O1)

	/**
	 * The game's campaign (docs/campaign/12_ORDERS_MAPS_AND_THE_CAMPAIGN.md section 9): one long battery mission with the
	 * enemy's air war on its clock (simcore/campaign/mission_session.hpp), saved at the regiment's evening briefing.
	 * How: "new:<adversary>" (data/campaign/campaigns.json) or "continue" (CampaignSaveFile()). Seat: the player's (empty:
	 * the save's, else the battery commander's). Ends any running scenario.
	 */
	bool StartCampaign(const FString& How, const FString& Seat, FString& OutError);

	UFUNCTION(BlueprintPure, Category = "SAM3D|Campaign")
	bool IsCampaign() const { return Session.IsValid(); }

	/** The seat the campaign was started in (the save's on a continue), without its vehicle ("osa:commander": "commander"). */
	const FString& GetCampaignSeat() const { return CampaignSeat; }

	/** Track O, O3: the lines of the scenes the player's character is at as they are spoken (the regiment's briefing, the
	 *  battery commander's combat order in person, the crew's briefing), "speaker: words", the newest last; and where the
	 *  battery commander is while he is away from his post ("" at it, or not the player's seat). No voices yet. */
	void GetSceneSubtitles(TArray<FString>& OutLines, FString& OutAway) const;

	/** The pause menu's W: time runs at sam3d.WaitScale until the director wakes the player's seat (a word heard there, a
	 *  new contact, a new mark on the board: what reaches the player's person, never the truth) or the evening briefing's
	 *  save comes. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Campaign")
	void SetCampaignWaiting(bool bWait);

	UFUNCTION(BlueprintPure, Category = "SAM3D|Campaign")
	bool IsCampaignWaiting() const { return bCampaignWaiting; }

	/** The campaign's line for the HUD: the enemy, the day and the hour, and waiting or what woke the player last. Empty
	 *  without a campaign. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Campaign")
	FString GetCampaignStatus() const;

	/** The reveal (track O, O5; simcore/campaign/reveal.hpp): what our side believed beside the truth, the only page that
	 *  shows the truth. Empty without a campaign. */
	FString GetCampaignRevealText() const;

	/** The last save's label ("Day 2, 19:00"), or empty. */
	const FString& GetCampaignSavedLabel() const { return CampaignSavedLabel; }

	/** The campaign's save: <project>/Saved/Campaign/campaign.json. */
	static FString CampaignSaveFile();

	/** The saved campaign's label, adversary and seat; false: none, or it does not read. */
	bool ReadCampaignSave(FString& OutLabel, FString& OutAdversary, FString& OutSeat) const;

	/** The enemies a campaign can be fought against, for the menu. */
	bool GetCampaignChoices(TArray<FSimCampaignChoice>& Out, FString& OutError) const;

	/** Fired for every new debrief line while a scenario runs. */
	UPROPERTY(BlueprintAssignable, Category = "SAM3D|Scenario")
	FOnSimDebriefEntry OnDebriefEntry;

	// The unit (the player's vehicle).
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Scenario")
	void SetUnitLocation(const FVector& UnrealLocation);

	UFUNCTION(BlueprintPure, Category = "SAM3D|Scenario")
	FVector GetUnitLocation() const;

	/** The hull's true heading, degrees clockwise from north (Unreal yaw, X = north). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Scenario")
	void SetUnitHeading(double HeadingDeg);

	/** True heading (degrees clockwise from north) of an Unreal yaw at a place. Unreal yaw is only clockwise from north
	 *  in the flat mapping (X = north); with the Cesium georeference X points east at the origin and the frame turns
	 *  with the Earth, so convert through here. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Sim")
	double YawToHeadingDeg(const FVector& Location, double YawDeg) const;

	/** The Unreal yaw at a place that points along a true heading (degrees clockwise from north). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Sim")
	double HeadingToYawDeg(const FVector& Location, double HeadingDeg) const;

	/** The hull's heading the sim has: the scenario's own_unit.heading_deg until the vehicle drives. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Scenario")
	double GetUnitHeading() const;

	/**
	 * An azimuth in the crew's frame (the azimuth wheel, the search scope) as true azimuth from north. They differ
	 * until the crew has oriented the vehicle's gyro half-compass.
	 */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Scenario")
	double IndicatedToTrueAzimuth(double IndicatedDeg) const;

	// ------------------------------------------------------------------ console (scenario mode)

	/** Position of a switch, selector, key or button; -1 if unknown or a wheel. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Console")
	int32 GetControlPosition(const FString& ControlId) const;

	/** Move a switch/selector/key or press a button (1). False if blocked by a cover or lock, or invalid. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Console")
	bool SetControlPosition(const FString& ControlId, int32 Position);

	/** Change the early-warning / command source the crew listens to (a source id from the scenario's command network,
	 *  or "none" for the vehicle's own radar alone). The PU-12 is "pu12". False if unknown or already listened to. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Command")
	bool RequestC2Source(const FString& SourceId, const FString& Why);

	/** Turn R-123M set 0 (left) or 1 (right) to preset 1-4. Takes a few seconds in the sim. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Command")
	bool TuneC2Radio(int32 Set, int32 Preset);

	/** Take the headset to set 0 (left) or 1 (right): the crew then hears the source on that set's preset. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Command")
	bool ListenToC2Radio(int32 Set);

	/** The preset (1-4) a set is on, 0 if there is no command network. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Command")
	int32 GetC2RadioPreset(int32 Set) const;

	/** The source id on a preset (1-4), "" if free. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Command")
	FString GetC2PresetSource(int32 Preset) const;

	/** The source the crew listens to now ("" while changing or off the net). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Command")
	FString GetActiveC2Source() const;

	/** Ids of the scenario's early-warning / command sources (PU-12 first). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Command")
	TArray<FString> GetC2SourceIds() const;

	UFUNCTION(BlueprintPure, Category = "SAM3D|Console")
	double GetWheelValue(const FString& ControlId) const;

	UFUNCTION(BlueprintCallable, Category = "SAM3D|Console")
	bool SetWheelValue(const FString& ControlId, double Value);

	UFUNCTION(BlueprintPure, Category = "SAM3D|Console")
	ESimSubsystemState GetSubsystemState(const FString& SubsystemId) const;

	/** 0 = fully off / stowed, 1 = fully ready / deployed. Drives deploy/stow animations. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Console")
	double GetSubsystemProgress(const FString& SubsystemId) const;

	UFUNCTION(BlueprintPure, Category = "SAM3D|Console")
	bool GetSimInput(const FString& InputId) const;

	UFUNCTION(BlueprintCallable, Category = "SAM3D|Console")
	bool SetSimInput(const FString& InputId, bool bValue);

	/** Give a crew member a procedure: bQueue = after current orders, otherwise drop everything. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Console")
	bool OrderCrew(const FString& CrewName, const FString& ProcedureId, bool bQueue);

	/** Give a whole order of the crew data as the commander (the order menu, docs/crew/07_COMMANDER_MODE.md), e.g.
	 *  "order_k_boyu": its drills go to their seats and the words are spoken. False if there is no such order. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	bool GiveCrewOrder(const FString& OrderId);

	/** The map the player's character holds (track O, O2; simcore/command/held_map.hpp): in a campaign his post's, from what
	 *  reached it through the pipeline (the net's player), else in the scenario the battery commander's (at his seat) or the
	 *  own launcher's commander's from his sector card. OutHolder: whose. Nothing on it the holder was not told. */
	simcore::command::HeldMap GetHeldMap(const FString& Station, FString& OutHolder) const;
	/** The battery commander decides at his seat once the regiment's task has reached him. */
	bool CanDecideOnMap(const FString& Station) const;
	/** The battery commander's decision from his map, then the combat order given with it (O2): the march to the decided main,
	 *  the decided sectors, the sector cards. OutBreaches: what it breaks of the order (listed, never refused); false with
	 *  OutWhy when the order cannot be given now (the decision is kept for when it is). */
	bool GiveCombatOrderFromMap(const simcore::command::BatteryDecision& Decision, TArray<FString>& OutBreaches, FString& OutWhy);
	/** O4: a launcher commander chooses his exact spot on his map once he holds his sector card (the Osa beside the post). */
	bool CanChooseSpotOnMap(const FString& Station) const;
	/** His spot, chosen on his map: his crew drives there and he reports it on the battery net once deployed. Nothing about
	 *  the place is refused (a spot outside his leeway is in the post's record); false with OutWhy with no card yet. */
	bool ChooseSpotFromMap(const simcore::Vec3& At, FString& OutWhy);
	/** The order's point of a place (the task's positions), in the session's ENU metres; false if unknown. */
	bool GetTaskPlace(const FString& Id, simcore::Vec3& Out) const;
	const simcore::campaign::MissionSession* GetCampaignSession() const { return Session.Get(); }

	/** The drill master's best next move for a seat toward a task of the crew data (e.g. "ready_halted"): the
	 *  training overlay's highlight. Runs the ideal crew on a copy of the console: call it when the state changes or
	 *  the player asks for help, not every frame. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	FSimDrillAdvice GetDrillAdvice(const FString& Station, const FString& TaskId) const;

	/** The training overlay for a seat at the scenario's assistance level (guided, hint, demonstrate; nothing when
	 *  unassisted or in an exam): docs/crew/08_TRAINING_AND_ASSISTANCE.md section 2. Call it about once a second. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	FSimDrillAdvice GetAssistance(const FString& Station) const;

	/** The assistance level: demonstrate, guided, hint, unassisted or exam. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	bool SetAssistLevel(const FString& Level);

	UFUNCTION(BlueprintPure, Category = "SAM3D|Crew")
	FString GetAssistLevel() const;

	/** The last move the player made at a held seat, judged against the drill master's best. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Crew")
	FSimMoveVerdict GetLastMoveVerdict(const FString& Station) const;

	/** The helper (docs/crew/14_HELPER.md): for the seat the player holds, the moves its NPC would make now, best first,
	 *  at the helper's level (the assist level). Cheap: call it a few times a second. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Helper")
	FSimSeatHelp GetHelp(const FString& Station) const;

	/** The helper's first move for the seat, made as the player's hand would make it ("do it for me"). False with the
	 *  reason when there is none or it can't be made yet. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Helper")
	bool DoHelpMove(const FString& Station, FString& OutWhy);

	/** The helper's level as the menus keep it, saved in GameUserSettings.ini (section SAM3D.Helper): unassisted (off),
	 *  hint, guided (on) or demonstrate; never set: off. Every scenario that starts takes it (?SimHelper=<level> overrides
	 *  it for one start); an exam keeps the helper off. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Helper")
	static FString GetHelperPreference();

	UFUNCTION(BlueprintCallable, Category = "SAM3D|Helper")
	static void SetHelperPreference(const FString& Level);

	/** The menus' round of levels: off, hints, on, back to off. */
	static FString NextHelperLevel(const FString& Level);

	/** Faults that come about by themselves (simcore/faults.hpp, docs/FAULTS.md): on unless the menus turned them off,
	 *  saved in GameUserSettings.ini (section SAM3D.Faults). ?SimFaults=0 or 1 overrides it for one start. A scenario's own
	 *  "faults": {"random": false} (the lessons, the trainer) keeps them off; faults a scenario or the instructor sets
	 *  come regardless. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Faults")
	static bool GetFaultsPreference();

	UFUNCTION(BlueprintCallable, Category = "SAM3D|Faults")
	static void SetFaultsPreference(bool bOn);

	/** A level in the menus' words: Off, Hints, On, Watch the crewman, Exam (off); and in one word for a button. */
	static FString HelperLevelLabel(const FString& Level);
	static FString HelperLevelShort(const FString& Level);

	/** The order menu: give an order if it can be carried out; otherwise the seat answers and OutReason says why. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	bool TryCrewOrder(const FString& OrderId, FString& OutReason);

	// ------------------------------------------------------------------ the trainer's instructor (roadmap 10.3)

	/** The instructor's seat works where the simulation runs (single player, or the server); a mirror can't. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Instructor")
	bool CanInstruct() const { return Runner != nullptr && !IsMirrorOnly(); }

	/** Every target in the sky as it truly is, nearest first. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Instructor")
	TArray<FSimInstructorTrack> GetInstructorPicture() const;

	/**
	 * One order: Kind is take, release, turn (Value: the true heading, deg), height (m above the ground), speed (m/s),
	 * evade or jam (Value 1 on, 0 off). The trainer holds two targets at a time. False, and OutWhy, if it can't be done.
	 */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Instructor")
	bool Instruct(const FString& Target, const FString& Kind, double Value, FString& OutWhy);

	/** Enters a training drone into the air picture, RangeKm out on a true bearing, flying past the vehicle. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Instructor")
	bool InstructorEnterDrone(double BearingDeg, double RangeKm, double HeightM, FString& OutId, FString& OutWhy);

	/** Whether a task of the crew data holds now (e.g. "ready_halted"). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Crew")
	bool IsCrewTaskDone(const FString& TaskId) const;

	/** The crew menu for a seat, in its sectors' order: at the commander's seat the orders of the crew data, what he says
	 *  on the air himself and the warnings; at any other the seat's own reports and warnings. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	TArray<FSimCrewMenuEntry> GetCrewMenu(const FString& Station) const;

	/** The radial crew menu's sectors (the crew data's "menu"), in their fixed places. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	TArray<FSimCrewMenuGroup> GetCrewMenuSectors() const;

	/** The commander's seat-first ring: the crew, each seat, the battery (an entry's Doer is one of these ids). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	TArray<FSimCrewMenuGroup> GetCrewMenuDoers() const;

	/** The player's quick replies at his seat (docs/crew/15_TALK.md section 5): "ack" «Есть!», "done" «Выполнено!»,
	 *  "say_again" «Повторите!» (the last line said to him is said again). False with OutWhy when there is nothing to
	 *  reply to. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	bool PlayerReply(const FString& Station, const FString& Reply, FString& OutWhy);

	/** What a heard line's abbreviations and azimuths mean, in English ("" when nothing needs explaining): the helper's
	 *  aid under the subtitles (simcore GlossLine). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Crew")
	FString GlossLine(const FString& Ru) const;

	/** What a seat's crewman knows of the air in the last MaxAgeSeconds, newest first: his own picture, from his
	 *  instruments and what he heard (the "what I've heard" page). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	TArray<FSimHeardTarget> GetSeatPicture(const FString& Station, double MaxAgeSeconds = 300.0) const;

	/** A prepared position's works (roadmap 7.6): the emplacements and nets at the battery's places (also on a client). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Battery")
	TArray<FSimPositionWorkState> GetPositionWorks() const;

	/** A player in a seat speaks a report (filled from his own instruments: a contact from his scope). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	bool PlayerSay(const FString& Station, const FString& CalloutId);

	/** The battery commander's fire distribution: give one of the battery's other launchers a target (the battery net). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Battery")
	bool AssignBatteryTarget(const FString& Callsign, const FString& Target);

	/** The battery's other launchers: missiles, target, phase. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Battery")
	TArray<FSimBatteryShooter> GetBatteryShooters() const;

	/** Who holds a seat ("" for the NPC). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Crew")
	FString GetCrewSeatHolder(const FString& Station) const;

	/** Target currently tracked by the tracking radar or TV ("" if none). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Console")
	FString GetTrackedTarget() const;

	// ------------------------------------------------------------------ player and cabin (scenario mode)

	/**
	 * Load the 3D cabin layout for the scenario's console (relative to the data folder, e.g. "cabins/osa_ak.json").
	 * Load the scenario first; loading a scenario drops the cabin.
	 */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Cabin")
	bool LoadCabin(const FString& CabinFile, FString& OutError);

	UFUNCTION(BlueprintPure, Category = "SAM3D|Cabin")
	bool HasCabin() const { return Cabin.IsValid(); }

	/**
	 * The player's hand on a switch, selector, key or button. Goes through the player's procedure tracker, so
	 * early and out-of-order actions reach the debrief (SetControlPosition bypasses it; use that for scripts).
	 */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Cabin")
	ESimPlayerActionResult PlayerSetControl(const FString& ControlId, int32 Position);

	/** The player turning a hand wheel. False if its lock is closed, the equipment turns it now, or it isn't a wheel. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Cabin")
	bool PlayerTurnWheel(const FString& ControlId, double Value);

	/** Why the equipment turns this hand wheel itself now (the tracking servo, the elevation search, ПОЛУАВТОМАТ), or ""
	 *  if a hand turns it: a drag on it then does nothing. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Cabin")
	FString GetWheelDriven(const FString& ControlId) const;

	/** Why the player's last wheel turn did nothing ("Hands off: ...", "Locked: ...", "At its stop ..."), or "" if it
	 *  turned. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Cabin")
	FString GetWheelRefusal() const { return LastWheelRefusal; }

	/** Judge the player's actions against a procedure of the console; empty = free play. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Cabin")
	bool SetPlayerProcedure(const FString& ProcedureId);

	/** Whether a lamp of the cabin layout is lit now. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Cabin")
	bool IsLampLit(const FString& LampId) const;

	/** The loaded cabin layout (null without one). */
	const simcore::CabinLayout* GetCabinLayout() const { return Cabin.Get(); }

	/** The crew's bodies and voices (roadmap 8.10): data/crew/body.json and voices.json, loaded with the scenario (null if
	 *  missing). USimCrewBodiesComponent and USimCrewVoiceComponent read them. */
	const simcore::BodyData* GetBodyData() const { return CrewBodies.Get(); }
	const simcore::VoiceData* GetVoiceData() const { return CrewVoices.Get(); }

	/** Absolute path of the data folder in use. */
	FString GetDataDirectory() const { return ResolveDataDirectory(); }

	// ------------------------------------------------------------------ the tutorial guide (simcore/tutorial.hpp)

	/** Show a guide (relative to the data folder, e.g. "tutorials/basics.json") over the running scenario. Load the
	 *  scenario first; loading another drops the guide. False with OutError if it doesn't load or names what the
	 *  scenario hasn't got. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Tutorial")
	bool LoadTutorial(const FString& TutorialFile, FString& OutError);

	UFUNCTION(BlueprintPure, Category = "SAM3D|Tutorial")
	bool HasTutorial() const { return Tutorial.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "SAM3D|Tutorial")
	FSimTutorialStep GetTutorialStep() const;

	/** Skip the step (N): passed if there is nothing to do, else the instructor does it (simcore TutorialGuide::Skip). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Tutorial")
	void SkipTutorialStep();

	/** Any step but the last can be skipped. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Tutorial")
	bool CanSkipTutorialStep() const;

	/** Back a step (Backspace), to read it again; what was done stays done. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Tutorial")
	void BackTutorialStep();

	/** The continue key (Enter): a reading step is done. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Tutorial")
	void NoteTutorialContinue();

	/** A strict lesson is on: only the step's control works ("" for any control the learner may use now). The reason
	 *  otherwise, to show him. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Tutorial")
	FString GetTutorialRefusal(const FString& ControlId) const;

	/** The same for an order or report from the crew menu. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Tutorial")
	FString GetTutorialMenuRefusal(const FString& CalloutId) const;

	/** A strict lesson is on (the crew hotkeys and giving up the seat are off). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Tutorial")
	bool IsTutorialStrict() const;

	/** The instructor's next line to say (a new step), once; false if there is none. */
	bool TakeTutorialSpeech(FString& OutLine);

	/** What the screen shows now, for the guide's conditions: the camera view ("F1".."F11"), the cabin seat, the seat
	 *  the player holds ("" none). The view component calls it each frame. */
	void SetTutorialView(const FString& ViewKey, bool bInCabin, const FString& Seat, const FString& Holding);

	/** A front-end event the guide may wait for (simcore::TutorialUiEvents: keys_card, time_faster, crew_menu, ...). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Tutorial")
	void NoteTutorialEvent(const FString& Event);

	// ------------------------------------------------------------------ terrain and Cesium

	/** Use this georeference for all ENU <-> Unreal conversions (null = flat mapping). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Cesium")
	void SetGeoreference(ACesiumGeoreference* InGeoreference);

	/**
	 * Sample terrain heights from a Cesium tileset on a square grid around the scenario origin
	 * and give them to the simulation (line of sight, target heights). Asynchronous: OnTerrainReady fires.
	 */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Cesium")
	bool RequestCesiumTerrain(ACesium3DTileset* Tileset, double HalfSizeMeters = 30000.0, double SpacingMeters = 300.0);

	UPROPERTY(BlueprintAssignable, Category = "SAM3D|Cesium")
	FOnSimTerrainReady OnTerrainReady;

	// ------------------------------------------------------------------ electromagnetic layer

	/**
	 * Start the electromagnetic-layer demo (simcore::em: radar, ESM, jamming, C2, knowledge) at the current sim
	 * origin and terrain. Overlays: console variable sam3d.em.Debug. Console: sam3d.em.Start / sam3d.em.Stop.
	 */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|EM")
	bool StartEmDemo(FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "SAM3D|EM")
	void StopEmDemo();

	UFUNCTION(BlueprintPure, Category = "SAM3D|EM")
	bool IsEmDemoRunning() const;

	/** Simulated time of the EM layer (s). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|EM")
	double GetEmTimeSeconds() const;

	/** Nodes (C2 status, knowledge size) and radars (on/off, tracks), one per line. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|EM")
	FString GetEmStatusText() const;

	const FSimEmLayer* GetEmLayer() const { return EmLayer.Get(); }

	// ------------------------------------------------------------------ multiplayer knowledge (roadmap E10)

	/** Server: a player's knowledge component starts or stops receiving its node's view (USimKnowledgeComponent). */
	void RegisterKnowledgeClient(USimKnowledgeComponent* Client);
	void UnregisterKnowledgeClient(USimKnowledgeComponent* Client);
	/** Server: the player holds view `Seq`; the next delta is taken from it. */
	void AckKnowledge(USimKnowledgeComponent* Client, uint32 Seq);
	/** Server: send each registered player its view when its period is up (called after the sim steps). */
	void PumpKnowledge();

	/** The local player's knowledge stream (its scope block feeds the cabin's scopes on a network client). */
	void SetLocalKnowledge(USimKnowledgeComponent* Knowledge);
	void ClearLocalKnowledge(USimKnowledgeComponent* Knowledge);
	/** Network client: the scopes as the server's last view gave them (null: none yet). */
	const simcore::em::ViewScope* GetMirroredScope() const;

	/** The EM scene players' knowledge comes from: the scenario's EM layer, else the EM demo (null: none). */
	const simcore::em::EmScene* GetActiveEmScene() const;

	// ------------------------------------------------------------------ multiplayer crew

	/** Server: players' seat components (console snapshots go to each). */
	void RegisterCrewSeat(USimCrewSeatComponent* Seat);
	void UnregisterCrewSeat(USimCrewSeatComponent* Seat);
	/** The local player's seat (cabin clicks go through it when it holds a seat). */
	void SetLocalCrewSeat(USimCrewSeatComponent* Seat);
	void ClearLocalCrewSeat(USimCrewSeatComponent* Seat);
	/** Server: a player takes or leaves a crew seat (a console station id). In a battery link, Vehicle says whose: "osa"
	 *  or "post" ("" the vehicle this machine's player is in). The same for the seat calls below. */
	bool TakeCrewSeat(const FString& Role, const FString& Player, const FString& Vehicle = FString());
	void LeaveCrewSeat(const FString& Role, const FString& Vehicle = FString());
	/** Server: a seated player's control move / wheel turn. True if the control moved; otherwise Why says why not. */
	bool SeatSetControl(const FString& Role, const FString& ControlId, int32 Position, FString& Why, const FString& Vehicle = FString());
	/** The player's body out of his seat (docs/crew/13_OUT_OF_THE_VEHICLE.md): his place and feet in the vehicle's body
	 *  frame (m: x right, y forward, z up) and his facing (rad, clockwise from the vehicle's forward) to the runner, or from
	 *  a client to the server through his seat. */
	void ReportPlayerBody(const FString& Station, simcore::BodyPlace Place, const simcore::Vec3& FeetM, double YawRad);
	/** Server (and single player): a seated player's body, as his machine reports it. */
	void SeatSetBody(const FString& Role, int32 Place, const FVector& FeetM, double YawRad, const FString& Vehicle = FString());
	/** Lead the player's body along the vehicle's ways to a goal (this machine's runner; a client steps it itself,
	 *  StepPlayerBody, and reports the pose). False and Why if there is no way (the hatches shut in combat work). */
	bool PlayerBodyGoTo(const FString& Station, const simcore::MoveGoal& Goal, FString& Why);
	/** A client: the led walk stepped on this machine (the runner here isn't stepped). Nothing on the server. */
	void StepPlayerBody(const FString& Station, float DeltaSeconds);
	/** Server: a seated player's designation (the commanding seat only) or plot (the plotter's only). */
	bool SeatDesignate(const FString& Role, const FString& Callsign, int32 Number, FString& Why, const FString& Vehicle = FString());
	bool SeatPlot(const FString& Role, int32 Number, FString& Why, const FString& Vehicle = FString());
	/** In a battery link, the runner of a vehicle ("osa", "post"; "" the one this machine's player is in); else the
	 *  scenario's. */
	simcore::ScenarioRunner* RunnerFor(const FString& Vehicle) const;
	/** The vehicle this machine's player is in: "osa" or "post" in a battery link, "" otherwise (sent with his seat). */
	FString GetLocalVehicle() const;
	/** The command post's instruments (the IT-45, the board's glass, the IT boards): from the sim where it runs, from the
	 *  local player's knowledge stream on a network client (simcore/post_feed.hpp). */
	simcore::PostFeed GetPostFeed() const;
	bool SeatTurnWheel(const FString& Role, const FString& ControlId, double Value, FString& Why, const FString& Vehicle = FString());
	/** Network client: overwrite the local console with the server's snapshot if it is newer than Seq. */
	bool ApplyConsoleSnapshot(const TArray<uint8>& Bytes, uint32& Seq);
	/** Network client: the server's sky clock (its start hour, day and year) and its sim time, sent with the console
	 *  (roadmap S8, docs/MULTIPLAYER.md): the sky and the light are the server's, whatever this machine was launched with. */
	void ApplyServerSky(double StartLocalHours, int32 DayOfYear, int32 Year, double ServerSimSeconds);
	/** Server: console snapshots and seat procedures to seated players (called after the sim steps). */
	void PumpConsole();
	/** The ground check's second (StartGroundCheck), after the steps. */
	void TickGroundCheck();
	bool TraceGroundAt(const FVector& Where, FVector& OutGround, FVector* OutNormal, const AActor* Ignore) const;
	TWeakObjectPtr<ASimMapActor> GroundMap;
	bool bGroundCheckArgRead = false;
	bool bGroundCheckExit = false;
	double GroundCheckUntil = -1.0;
	double GroundCheckNext = 0.0;
	int32 GroundChecks = 0;
	int32 GroundListings = 0;
	TSet<FString> GroundListed;

	// ------------------------------------------------------------------ battery, board and radio (roadmap 7.7)

	/** The PU-12 plotting board's marks of the last five plots (on a network client: from the knowledge stream). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Board")
	TArray<FSimBoardMark> GetBoardMarks() const;

	/** The board's range rings (m) and its current plot number. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Board")
	TArray<float> GetBoardRangeRings() const;

	/** When the player's vehicle is the PU-12M: its mast's extension, 0 stowed to 1 raised (the console's mast_up
	 *  progress); -1 for any other vehicle. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|PU12M")
	float GetPostMastExtension() const;

	/** When the player's vehicle is the PU-12M: its AB-1 set is out on the ground (ab1_placed past half-way). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|PU12M")
	bool IsPostGeneratorOut() const;

	/** The player's vehicle is a battery command post (the PU-12M): the scenario gives it the post's information chain. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|PU12M")
	bool IsCommandPost() const;

	/** The scenario is a battery link: the player's Osa and the PU-12M in one battery (docs/PU12_DEVELOPMENT.md P8). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|PU12M")
	bool IsBatteryLink() const { return Link.IsValid(); }

	/** In a battery link: the player moves to the other vehicle (the Osa <-> the PU-12M), its console, crew and cabin; the
	 *  one he leaves fights on with its NPC crew. False without a link. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|PU12M")
	bool SwitchLinkedVehicle();

	/** In a battery link: the vehicle the player is not in ("the PU-12M", or "the Osa 21"); "" without a link. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|PU12M")
	FString GetOtherLinkedVehicle() const;

	/** The targets' numbers on the IT-45 now (the ASPD-U's 00-99), nearest first. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|PU12M")
	TArray<int32> GetPostTrackNumbers() const;

	/** The targets' numbers on the post's board now (each target's latest mark), nearest first. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|PU12M")
	TArray<int32> GetPostBoardNumbers() const;

	/** Each target on the post's board read as the commander reads it (its crosses' minutes): X the number, Y the range
	 *  (km), Z the speed (m/s), W the minutes until it reaches the post (-1: no speed yet, or not closing); nearest first. */
	TArray<FVector4f> GetPostBoardReadings() const;

	/** The regiment's last two-digit command on the IT-45 with its meaning ("20 fire ban"; empty: none). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|PU12M")
	FString GetPostCommandText() const;

	/** The reports heard on the air-picture net and not yet written on the board (the board's numbers), oldest first. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|PU12M")
	TArray<int32> GetPostHeardNumbers() const;

	/** The plotter (the player, at his seat) writes a report he heard or a tube track where he clicked on the board
	 *  (ENU east, north; the board's scale). How near he came decides where the mark goes. Its miss in cm, -1 if refused. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|PU12M")
	float PlotPostAt(int32 Number, double EastM, double NorthM, double MetresPerBoardM);

	/** The plotting board swung open (or the vehicle has no board to swing). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|PU12M")
	bool IsPostBoardOpen() const;

	/** The IT-1 / IT-2 boards: each launcher as the post last heard it. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|PU12M")
	TArray<FSimLauncherStatus> GetLauncherStatus() const;

	/** The player in the battery commander's seat gives launcher `Callsign` the board's target `Number`, by voice on the
	 *  battery net. False if the net is down, the launcher is unknown or the number is not on the board. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|PU12M")
	bool DesignateBatteryTarget(const FString& Callsign, int32 Number);

	/** The player at the plotter's seat writes on the board the report he heard with board number `Number`. False if
	 *  no report waiting has it, the seat isn't the player's, or he is still writing the last one. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|PU12M")
	bool PlotPostTrack(int32 Number);

	/** The last radio and intercom messages, oldest first. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Radio")
	TArray<FSimRadioMessage> GetRadioMessages(int32 MaxCount = 8) const;

	/** The papers a seat's map case holds, in the order they came (the chain of command's, handed in at the hatch). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Command")
	TArray<FSimPaper> GetMapCase(const FString& Station) const;

	/** Track O, O2: whether this seat may look at its commander's map; false while the battery commander has it with him
	 *  away from the post (`OutWhere`: where he is). */
	bool IsMapAtSeat(const FString& Station, FString& OutWhere) const;

	/** Track O, O5: the day's marks for the battery's launcher crews as the battery commander would write them now (his
	 *  log's reasons, or his own mark), at his seat in the post only; empty elsewhere. `OutGraded`: the hour he last
	 *  wrote them (empty: not yet). */
	TArray<FSimCrewMark> GetCrewMarks(const FString& Station, FString& OutGraded) const;
	/** His own mark (2 to 5) for a crew, written into his log by his next order_grade_crews. */
	bool SetCrewMark(const FString& Crew, int32 Grade);

	/** The voice paths at a seat (docs/crew/12_COMMUNICATIONS.md): the HUD's comms strip. */
	FSimSeatComms GetSeatComms(const FString& Station) const;
	/** The seat's headset on or off (its control, through the seat like any move). */
	bool ToggleHeadset(const FString& Station);
	/** Turn the seat's box selector one position (Direction +1 or -1). */
	bool TurnBox(const FString& Station, int32 Direction);
	/** Answer what rings at the seat: the first ringing line's lever up, or the telephone's handset taken (again: put back). */
	bool AnswerCall(const FString& Station);
	/** A document kept in the cabin (a cabin display of kind document): its lines of text. */
	TArray<FString> GetDocumentLines(const FString& Document) const;

	/** The radiotelephonist's journal by hand (simcore/radio_journal.hpp): his pencil on the page (the oldest message he
	 * heard becomes the line he writes), a digit into its box, rub out, the next box (Step -1: the one before), the line done
	 * (bBrief: the number and the time only). Only the journal keeper's seat held by the player; a local scenario (not yet
	 * over the network). */
	bool JournalBegin(const FString& Role);
	bool JournalType(const FString& Role, int32 Digit);
	bool JournalRub(const FString& Role);
	bool JournalNextBox(const FString& Role, int32 Step);
	bool JournalFinish(const FString& Role, bool bBrief);
	/** A line is being written in the journal now. */
	bool IsJournalDrafting() const;
	/** The line being written: its time and who passed it (Lead), its printed words (one more than the boxes), each box's
	 * digits so far and its width in digits, the box the pencil is on. False when no line is being written. */
	bool GetJournalDraft(FString& Lead, TArray<FString>& Words, TArray<FString>& Typed, TArray<int32>& Widths, int32& Box) const;
	/** The seat that keeps the post's radio journal ("" none). */
	FString GetJournalKeeper() const;

	/** The cabin layout of the scenario's own vehicle, relative to the data folder (cabins/<its system>.json), or "" if
	 *  there is none. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Cabin")
	FString GetDefaultCabinFile() const;

	/** The crew's commanding seat (the crew data's commander_seat: the Osa's "commander", the PU-12M's
	 *  "battery_commander"); "" without crew data. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Crew")
	FString GetCommanderStation() const;

	/** The command post's plotter's seat (the console's post block: the PU-12M's "operator"); "" if not a post. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Crew")
	FString GetPlotterStation() const;

	/** Who holds a crew seat ("" the NPC). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Crew")
	FString GetSeatHolder(const FString& Role) const;

	/** True on a network client: the simulation runs on the server, and this machine only mirrors it. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Crew")
	bool IsMirrorOnly() const;

	/** The node a knowledge component with NodeId 0 sees: the scenario unit's own node (0: none). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Knowledge")
	int32 GetDefaultKnowledgeNode() const;

	// ------------------------------------------------------------------ both modes

	/** Every entity now (a copy of the cached snapshot, for Blueprints; C++ reads GetEntityStatesCached). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Sim")
	TArray<FSimEntityState> GetEntityStates() const;

	/** One entity by id, from the cached snapshot (O(1)). A finished missile, or a mover or visitor gone out of the list,
	 *  is given as its last state, not alive (where it was, not the origin). Any other display id (100000 and up) while a
	 *  scenario runs answers true, not alive, at the origin, so its actor hides. False for any other id never listed. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Sim")
	bool GetEntityState(int32 Id, FSimEntityState& OutState) const;

	/** The entities, built once a frame at the end of Tick, after its steps (or on a read when it was invalidated, or no
	 *  tick built it last frame): every actor, view and effect reads this one snapshot (docs/fx/README.md 4.3). The
	 *  reference is valid until the next rebuild. */
	const TArray<FSimEntityState>& GetEntityStatesCached() const;

	/** GetEntityState without the copy: a pointer into the snapshot (or the last state of one gone), null if unknown.
	 *  Valid until the next rebuild (the next Tick). */
	const FSimEntityState* FindEntityStateCached(int32 Id) const;

	/** Drop the snapshot: the next read rebuilds it (Tick rebuilds it itself; for tests and scripted steps). */
	void InvalidateEntityCache() const { bEntityCacheDirty = true; }

	/** The places the views visit that are no entities, registered by `Owner` (the scenario director's sites and scenery,
	 *  the map's assets): replaces what that owner registered before. */
	void SetViewPlaces(FName Owner, TArray<FSimViewPlace>&& Places);

	/** Every registered place, the owners' in the order they registered. */
	TArray<FSimViewPlace> GetViewPlaces() const;

	UFUNCTION(BlueprintPure, Category = "SAM3D|Sim")
	double GetSimTimeSeconds() const;

	/** The session's sun now (roadmap R7, simcore/light.hpp): what the TV, the battery's night and the visual range read.
	 *  False without a scenario. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Sim")
	bool GetSunNow(double& ElevationDeg, double& AzimuthDeg, bool& bDaylight, float& NightShare) const;

	/** The scenario's sky clock (its place, date, clock offset and start hour), for the sky actor to turn the same sun. On a
	 *  network client, the server's (its start hour may be another than this machine's -SimTime gave, roadmap S8). */
	bool GetSkyClock(simcore::SkyClock& Out) const;

	/** The year of the scenario's "date" (1985 without a scenario): the sky clock's day of the year read as a date. */
	int32 GetScenarioYear() const;

	/** The session second the sky stands at: the sim time, or on a network client (which never steps) the server's, as it
	 *  last sent it with the console (roadmap S8). */
	double GetSkyTimeSeconds() const;

	/** The moment being drawn: sim time plus the fixed step's leftover in the accumulator (between two steps); the sim
	 *  time itself when paused, finished or on a network client (which never steps). */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Sim")
	double GetRenderTimeSeconds() const;

	/** Where an entity is drawn now: its state carried on by its velocity to the render time, at most 0.15 s (not alive:
	 *  where it was). */
	FVector GetRenderLocation(const FSimEntityState& State) const;

	/** The runner whose fx::Feed the effects read: in a battery link the Osa's (it fires), else the scenario's runner;
	 *  null without a scenario. */
	simcore::ScenarioRunner* GetFxRunner() const;

	UFUNCTION(BlueprintCallable, Category = "SAM3D|Sim")
	void SetSimPaused(bool bInPaused) { bPaused = bInPaused; }

	UFUNCTION(BlueprintPure, Category = "SAM3D|Sim")
	bool IsSimPaused() const { return bPaused; }

	/** Time compression: how fast sim time runs against real time, 0.25 to 32 (1 = real time). The same value is the
	 *  console variable sam3d.TimeScale. A cold start takes minutes of sim time (roadmap 6.2). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Sim")
	void SetTimeScale(float Scale);

	UFUNCTION(BlueprintPure, Category = "SAM3D|Sim")
	float GetTimeScale() const;

	/** Fired for every simcore World event in demo mode (launch, detonation, kill...). */
	UPROPERTY(BlueprintAssignable, Category = "SAM3D|Sim")
	FOnSimEvent OnSimEvent;

	/** Absolute path of the data folder; empty = <repo>/data next to the unreal/ folder. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Scenario")
	FString DataDirectory;

	/** Direct access for C++ gameplay code. */
	simcore::World* GetSimWorld() const;
	simcore::ScenarioRunner* GetScenarioRunner() const { return Runner; }

	/** ENU metres -> Unreal cm, and back (through the georeference when set). */
	FVector ToUnreal(const simcore::Vec3& Enu) const;
	simcore::Vec3 ToEnu(const FVector& Unreal) const;

	/** Flat mapping without a georeference: ENU (x=E, y=N, z=U) m <-> Unreal (X=N, Y=E, Z=U) cm. */
	static FVector EnuToUnreal(const simcore::Vec3& Enu);
	static simcore::Vec3 UnrealToEnu(const FVector& Unreal);

	/** The level's drawn ground (roadmap R5, one ground): the map actor that draws it registers itself here. */
	void SetGroundMap(ASimMapActor* Map);
	ASimMapActor* GetGroundMap() const;

	/** The ground under (and over) `Where`: on a level with a map actor its drawn triangles, from the map's own link (no
	 *  trace: what the sim samples is what is drawn); else (a Cesium level) the first WorldStatic surface on a trace from
	 *  3 km over it to 3 km under, entity actors, pawns and actors tagged GroundTag ignored. False: no ground there. */
	bool GroundAt(const FVector& Where, FVector& OutGround, FVector* OutNormal = nullptr, const AActor* Ignore = nullptr) const;

	/** Actors with this tag are not ground for GroundAt's trace (the neighbours' sites, put on the ground themselves). */
	static const FName GroundTag;

	/** The game's own "nothing under the map" check (roadmap R5; tools/ue_ground_check.py, sam3d.ground.check): for
	 *  `Seconds` of sim time, once a second, every shown entity actor against the ground as drawn (on a map's level the
	 *  ground tiles' built meshes, ASimMapActor::DrawnGroundAt, not GroundAt that placed them; else GroundAt's trace);
	 *  what is under it (an aircraft by
	 *  its bounds' bottom, the rest by its location) or a ground item floating over it is logged "Below ground:" /
	 *  "Floats:". Started from the command line by -SimGroundCheck=<s>, which also ends the game after the summary. */
	void StartGroundCheck(double Seconds, bool bExitAfter);

private:
	FString ResolveDataDirectory() const;
	static void StopCesiumSplatSubsystem();
	void RunDemoFireControl();
	void BroadcastEvents();
	void BroadcastNewDebriefEntries();
	FSimEntityState MakeState(int32 Id, const FString& Name, bool bMissile, bool bAlive, const simcore::Vec3& Pos,
		const simcore::Vec3& Vel) const;

	// The entity snapshot (docs/fx/README.md 4.3): rebuilt once a frame at the end of Tick, never per actor.
	void RebuildEntityCache() const;
	/** Every entity of the active world and the runner, into Out (in the snapshot's order). */
	void BuildEntityList(const simcore::World& InWorld, TArray<FSimEntityState>& Out) const;
	/** A new scenario, world or vehicle: the snapshot, the lookups and the feed's cursor start again. */
	void ResetEntityCache();
	/** An aircraft's name and basic model (its scenario target's own, else its class's), looked up once. */
	const FSimAircraftLook& AircraftLookOf(const simcore::Aircraft& A) const;
	/** The model an anti-radiation missile is drawn with: its munition, else "missile_arm". */
	const FString& ArmModelOf(const std::string& LibraryName) const;
	/** The model our missiles are drawn with: our system's missile in the munitions library, else "missile_9m33". */
	const FString& OurMissileModel() const;
	/** Reads the fx runner's feed since the last read: each of our missiles' launch, for its drawn path. */
	void ReadFxLaunches(const simcore::ScenarioRunner& FxRunner) const;
	/** Our missile `Number`'s drawn position and velocity now (ENU), from its launch onto the simulation's line; false
	 *  without its launch (it keeps the simulation's). */
	bool MissileDisplayState(const simcore::ScenarioRunner& FxRunner, int32 Number, const simcore::Vec3& SimPos,
		const simcore::Vec3& SimVel, simcore::Vec3& OutPos, simcore::Vec3& OutVel) const;

	mutable TArray<FSimEntityState> EntityCache;
	mutable TArray<FSimEntityState> EntityCachePrev;
	mutable TMap<int32, int32> EntityIndex;
	/** The last state of each display entity that left the list (a finished missile, a mover out of sight), not alive. */
	mutable TMap<int32, FSimEntityState> GoneEntities;
	mutable TMap<FString, int32> GroundIdentities;
	mutable uint64 EntityCacheFrame = MAX_uint64;
	mutable bool bEntityCacheDirty = true;
	mutable TMap<int32, FSimAircraftLook> AircraftLooks;
	mutable size_t AircraftLookTargets = 0;
	TArray<FName> ViewPlaceOwners;
	TMap<FName, TArray<FSimViewPlace>> ViewPlaces;
	mutable TMap<FString, FString> ArmModels;
	mutable FString OurMissileModelId;
	mutable TMap<int32, FSimFxMissileLaunch> MissileLaunches;
	mutable uint64 FxFeedCursor = 0;
	mutable const simcore::ScenarioRunner* FxFeedRunner = nullptr;

	const simcore::World* ActiveWorld() const;
	/** The board, radio and battery extras: built from the runner here, or the mirrored view on a client. */
	const simcore::em::ViewExtras* GetViewExtras(simcore::em::ViewExtras& Scratch) const;
	/** Where the battery (the player's vehicle) is, in ENU. */
	simcore::Vec3 BatteryCentreEnu() const;
	const simcore::LocalFrame* ActiveFrame() const;

	/** Why the player's last wheel turn was refused (simcore's ScenarioRunner::SeatTurn). */
	FString LastWheelRefusal;

	// Demo mode.
	TUniquePtr<simcore::World> SimWorld;
	double Accumulator = 0.0;
	double FixedStepSeconds = 0.01;
	bool bPaused = false;
	bool bDemoActive = false;
	bool bDemoLaunched = false;
	int32 DemoTargetId = -1;
	double DemoLaunchRangeM = 12000.0;
	simcore::Vec3 DemoSite;
	simcore::RadarParams DemoRadar;
	simcore::MissileParams DemoMissile;
	simcore::FlatTerrain DemoGround{0.0};

	// Scenario mode.
	/** The runner the player plays: the scenario's own, or in a battery link the vehicle he is in (the Osa's or the post's). */
	simcore::ScenarioRunner* Runner = nullptr;
	TUniquePtr<simcore::ScenarioRunner> OwnedRunner;
	/** A battery link (simcore/battery_link.hpp): the player's Osa and the PU-12M stepped as one battery. */
	TUniquePtr<simcore::BatteryLink> Link;
	/** The game's campaign (track O, O1): the mission session that owns the runner, the director of the player's seat, the
	 *  save's header. */
	TUniquePtr<simcore::campaign::MissionSession> Session;
	TUniquePtr<simcore::campaign::Director> CampaignDirector;
	simcore::campaign::CampaignSave CampaignHeader;
	FString CampaignSeat;
	FString CampaignEnemy;
	bool bCampaignWaiting = false;
	/** What woke the player last, and when (session seconds; < 0: nothing yet). */
	FString CampaignWoken;
	double CampaignWokenAtS = -1.0;
	FString CampaignSavedLabel;
	/** After each step of the session: the director's wakes (they end a wait) and the session's seam (written as the save). */
	void AfterCampaignStep();
	// Host-side diagnostics. No recording or access from the player's UI by default.
	std::shared_ptr<simcore::review::Recorder> ReviewRecorder;
	void BeginReview();
	void SampleReview(bool bFinal = false);
	/** Drops the scenario (its runner or its link). */
	void ClearScenario();
	/** The crew's bodies and voices for the runner the player is in (presentation data: a scenario runs without them). */
	void LoadCrewPresentation(const FString& DataDir);
	/** The helper's level (?SimHelper, else the saved preference) on every runner of the scenario; an exam keeps its own. */
	void ApplyHelperLevel();
	/** The menus' Faults (?SimFaults, else the saved preference) on every runner of the scenario, before its first step. */
	void ApplyFaultsPreference();
	/** A level on one runner: the assist level, and the helper's NPC reckoning (shadow commander, wheels) on or off. */
	static void SetRunnerHelper(simcore::ScenarioRunner& R, simcore::AssistLevel Level);
	/** The drill master's advice for GetHelp, kept until the console changes (a ghost run is tens of milliseconds). */
	mutable simcore::HelpMemo HelpMemoState;
	TUniquePtr<simcore::CabinLayout> Cabin;
	TUniquePtr<simcore::BodyData> CrewBodies;
	TUniquePtr<simcore::VoiceData> CrewVoices;
	TUniquePtr<simcore::GridTerrain> SampledTerrain;
	/** The tutorial guide over the scenario, what the front end reports to it, and when its step came up. */
	TUniquePtr<simcore::TutorialGuide> Tutorial;
	simcore::TutorialUi TutorialUiState;
	double TutorialStepShownAt = 0.0;
	FString TutorialLastDone;
	double TutorialLastDoneAt = -1000.0;
	FString TutorialSpeech;
	/** The lesson set time faster for a wait (and sets it back after). */
	bool bTutorialFastForward = false;
	void UpdateTutorial(float DeltaTime);
	void OnTutorialStep();
	double ScenarioStepSeconds = 0.05;
	size_t DebriefEntriesSent = 0;

	TWeakObjectPtr<ACesiumGeoreference> Georeference;
	int32 TerrainRequestSerial = 0;

	// Electromagnetic layer (runs on the active sim world's origin and terrain; stopped when they change).
	TUniquePtr<FSimEmLayer> EmLayer;

	// Multiplayer knowledge: one stream per registered player (simcore/em/replication.hpp).
	TUniquePtr<simcore::em::KnowledgeReplicator> Replicator;
	TArray<TWeakObjectPtr<USimKnowledgeComponent>> KnowledgeClients;
	double LastKnowledgeSimTime = -1.0;
	std::map<int32, simcore::EchoKeys> EchoKeysByClient;  // opaque echo keys per player
	TWeakObjectPtr<USimKnowledgeComponent> LocalKnowledge;

	// Multiplayer crew.
	TArray<TWeakObjectPtr<USimCrewSeatComponent>> CrewSeats;
	TWeakObjectPtr<USimCrewSeatComponent> LocalCrewSeat;
	double LastConsoleSimTime = -1.0;
	// The server's sky on a network client (roadmap S8): set by ApplyServerSky, cleared by a new scenario.
	bool bHasServerSky = false;
	simcore::SkyClock ServerSky;
	double ServerSkySeconds = 0.0;
};
