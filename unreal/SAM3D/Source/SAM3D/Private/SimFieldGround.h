#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "SimCoreIncludes.h"

// An overlay on just the terrain tiles meeting the pit. Keep each original section
// once, so striking camp and unloading a district cannot leave permanent holes.
struct FSimFieldGround
{
	struct FTile
	{
		TWeakObjectPtr<UProceduralMeshComponent> Mesh;
		FProcMeshSection Original;
	};
	TArray<FTile> Tiles;
	simcore::FieldSite Site;
	int32 Level = 0;
	using FStand=simcore::FieldRecord::Stand;
	TArray<FStand> Stands;
	void Sync(const simcore::FieldSite& Next, const TArray<TObjectPtr<UProceduralMeshComponent>>& Ground, const TArray<FStand>& Bays);
	double Offset(const FVector& Where) const;
};
