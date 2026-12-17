#pragma once

#include "CoreMinimal.h"
#include "SimVisualCycle.h"
#include "UObject/WeakObjectPtr.h"

class AActor;
class USimFleetBody;

/** One per Unreal FX world. Only site actors created by the scenario director can register.
 * A source with an individual id is authoritative. Group-only events cycle through the
 * actual art in layout order without changing the scenario, feed, or event count. */
struct FSimFleetVisuals
{
	struct FMember
	{
		FString Group;
		FString Individual;
		FString Model;
		bool bLauncher;
		TWeakObjectPtr<USimFleetBody> Rig;
	};
	TArray<FMember> Members;
	FSimVisualCycle Cycle;
	void Register(AActor* Actor, const FString& Group, const FString& Individual, const FString& Model);
	USimFleetBody* Pick(const FString& Source, bool bLauncher);
	void Clear() { Members.Reset(); Cycle.Reset(); }
};
