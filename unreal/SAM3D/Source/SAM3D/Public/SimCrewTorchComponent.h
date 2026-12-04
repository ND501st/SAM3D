#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "SimCoreIncludes.h"
#include "SimCrewTorchComponent.generated.h"

class UMaterialInstanceDynamic;
class USpotLightComponent;
class UStaticMeshComponent;

/**
 * The crew's hand torches at night (roadmap R8, docs/crew/17_TORCH.md): one spot light and a small glowing lens per
 * crewman, lit by simcore's CrewTorches (simcore/crew_torch.hpp) from the crew's bodies and the scenario's light. An NPC
 * lights his out of the vehicle in the battery's dark, through the blue filter, held low and pointed at the ground ahead
 * as he walks; the player switches his own (L) and changes its filter (Shift+L), and it points where he looks. Its
 * brightness is the torch's own (data/crew/torch.json) through the night's look (FSimNightLook), so it reads against the
 * night as the eye would see it. Presentation only: what an enemy pilot could see of it is PerceptionFeed::Torch's.
 *
 * Attach it to the player's pawn (ASimOsaVehicle); it places its lights in the world, not on the pawn.
 */
UCLASS(ClassGroup = (SAM3D), meta = (BlueprintSpawnableComponent))
class SAM3D_API USimCrewTorchComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	USimCrewTorchComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The player's seat and where his eyes are and look (world): his torch is lit from his hand and points that way. */
	void SetPlayer(const FString& Station, const FVector& EyeLocation, const FRotator& EyeRotation);

	/** The player's switch: returns whether he now wants it lit (it lights only out of the vehicle). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	bool TogglePlayerTorch();

	/** The player's torch's next filter: returns its name (white, blue, red, green). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Crew")
	FString CyclePlayerFilter();

	/** Whether the player's torch is lit now. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Crew")
	bool IsPlayerTorchLit() const;

	/** The torches lit now, NPCs' and the player's. */
	UFUNCTION(BlueprintPure, Category = "SAM3D|Crew")
	int32 GetLitCount() const { return Torches.LitCount(); }

	/** The torches' state (simcore). */
	const simcore::CrewTorches& GetTorches() const { return Torches; }

private:
	struct FLamp
	{
		FString Station;
		TObjectPtr<USpotLightComponent> Light;
		TObjectPtr<UStaticMeshComponent> Lens;
		TObjectPtr<UMaterialInstanceDynamic> LensMaterial;
	};
	FLamp& LampFor(const FString& Station);
	bool LoadDef();

	simcore::CrewTorches Torches;
	bool bDefTried = false;
	FString PlayerStation;
	FVector PlayerEye = FVector::ZeroVector;
	FRotator PlayerLook = FRotator::ZeroRotator;
	bool bForceOn = false;  // -SimTorch: the player's torch wanted from the start (screenshots)

	TArray<FLamp> Lamps;

	/** The lights and lenses, kept alive for the garbage collector. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> Owned;
};
