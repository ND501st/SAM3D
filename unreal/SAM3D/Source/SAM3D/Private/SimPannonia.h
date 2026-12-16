#pragma once
#include "CoreMinimal.h"
#include "SimCoreIncludes.h"
#include "simcore/scenery/pannonia_placement.hpp"
#include <set>

struct FSimCivicPower;
class AActor;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;

namespace SimPannonia
{
const simcore::scenery::PlacementSet* Resolve(const std::shared_ptr<const simcore::MapData>& Map);
UMaterialInterface* RoadMaterial();
std::set<simcore::scenery::LocationKey> BuildModels(AActor& Owner, const simcore::MapFrameLink& Link,
	const simcore::scenery::PlacementSet& Plan, bool bCollision,
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& Parts, int32& BoxCount, FSimCivicPower* Power);
}
