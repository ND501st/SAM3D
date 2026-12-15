#pragma once
#include "CoreMinimal.h"
#include "SimCoreIncludes.h"
#include "simcore/scenery/civil_power.hpp"

class UHierarchicalInstancedStaticMeshComponent;
class UPointLightComponent;
class USceneComponent;
struct FHitResult;
class UMaterialInstanceDynamic;
class USimWorldSubsystem;
class ASimMapActor;

// Component ownership stays with the map actor, as for the other scenery.
struct FSimCivicPower
{
	using FId = simcore::civic::Id;
	using FGroup = UHierarchicalInstancedStaticMeshComponent;
	using FItem = simcore::scenery::PlacedModel;
	struct FBatch
	{
		TArray<FId> Circuit;
		TArray<float> Brightness;
		TArray<uint8> Energized;
	};
	struct FLamp
	{
		FVector Position;
		FId Meter;
		float Intensity;
	};
	simcore::civic::Grid Grid;
	TMap<FGroup*,FBatch> Batches;
	UMaterialInstanceDynamic* Windows = nullptr;
	TArray<FLamp> Lamps;
	TArray<UPointLightComponent*> Pool;
	TArray<FId> ExternalNodes;
	const void* LastCampaign = nullptr;
	uint64 Rendered = 0;
	float LastNight = -1.f;
	FVector LastEye = FVector(1.e15);
	int32 DarkModels = 0;
	int32 LineSupports = 0;
	int32 WireSpans = 0;
	simcore::MapPoint SpanStart{},SpanEnd{};
	int32 Kiosks = 0;
	int32 AddressCount = 0;
	int32 Missing = 0;
	void Bind(FGroup* Group, const TArray<const FItem*>& Ordered, const TArray<FTransform>& Transforms);
	void Install(ASimMapActor& Owner, const simcore::MapData& Map, const simcore::MapFrameLink& Link,
		bool bCollision, TArray<TObjectPtr<FGroup>>& Parts, TArray<TObjectPtr<USceneComponent>>& Extras);
	void Refresh(ASimMapActor& Owner, USimWorldSubsystem* Sim);
	FId Hit(const FHitResult& Result) const;
};
