#include "SimFleetVisuals.h"
#include "SimFleetBody.h"
#include "GameFramework/Actor.h"
#include "SAM3D.h"

void FSimFleetVisuals::Register(AActor* Actor, const FString& Group, const FString& Individual, const FString& Model)
{
	if (!IsValid(Actor) || Group.IsEmpty()) return;
	const bool bLauncher = Model == TEXT("osa_9a33") || Model == TEXT("kub_launcher") ||
		Model == TEXT("s75_launcher") || Model == TEXT("s125_launcher") ||
		Model == TEXT("strela1_9p31") || Model == TEXT("strela10");
	const bool bGun = Model == TEXT("s60_gun") || Model == TEXT("ks30_gun") ||
		Model == TEXT("zu23") || Model == TEXT("zsu_23_4");
	if (!bLauncher && !bGun) return;
	USimFleetBody* Rig = Actor->FindComponentByClass<USimFleetBody>();
	if (!Rig || !Rig->CanPoseForEffect())
	{
		UE_LOG(LogSAM3D, Warning, TEXT("Fleet visual missing rig for %s in %s"), *Model, *Group);
		return;
	}
	Members.Add(FMember{Group, Individual, Model, bLauncher, Rig});
}

USimFleetBody* FSimFleetVisuals::Pick(const FString& Source, bool bLauncher)
{
	if (Source.IsEmpty()) return nullptr;
	TArray<USimFleetBody*, TInlineAllocator<8>> Candidates;
	for (const FMember& Member : Members)
	{
		if (bLauncher != Member.bLauncher) continue;
		USimFleetBody* Body = Member.Rig.Get();
		const bool bIndividual = Source.Equals(Member.Individual, ESearchCase::CaseSensitive);
		if (!bIndividual && !Source.Equals(Member.Group, ESearchCase::CaseSensitive)) continue;
		const bool bReady = Body && Body->CanPoseForEffect();
		if (bIndividual) return bReady ? Body : nullptr;
		if (bReady) Candidates.Add(Body);
	}
	const int32 Index = Cycle.Pick(Source, Candidates.Num());
	if (Index == INDEX_NONE) return nullptr;
	// Prefer a visible piece. A cosmetic restore timer must never suppress a real event.
	for (int32 I = 0; I < Candidates.Num(); ++I)
	{
		USimFleetBody* Rig = Candidates[(Index + I) % Candidates.Num()];
		if (!bLauncher || Rig->HiddenProps() < Rig->CountGroup(5)) return Rig;
	}
	return Candidates[Index];
}
