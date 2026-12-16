#pragma once
#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class UStaticMeshComponent;
class UProceduralMeshComponent;

// Near-camera presentation only. Rigid parts rotate about measured pivots. On welded
// wings the trailing edge shares vertices with the skin, so bend it about a hinge.
class FSimFlightArt
{
public:
	explicit FSimFlightArt(UStaticMeshComponent* Source);
	~FSimFlightArt();
	void Update(double Time, double Speed, FRotator Pose, bool bFiring);

private:
	friend class USimEditorScripting;
	struct FMoving
	{
		TWeakObjectPtr<UProceduralMeshComponent> Mesh;
		FVector Pivot, Axis;
		double Rate;
	};
	struct FBend
	{
		int32 Index;
		FVector Position, Hinge, Axis;
		FVector RestNormal;
		int32 Control;
	};
	struct FSkin
	{
		int32 Section;
		TArray<FVector> Points, Normals;
		TArray<FBend> Bends;
	};
	TWeakObjectPtr<UStaticMeshComponent> Original;
	TWeakObjectPtr<UProceduralMeshComponent> Body;
	TArray<FMoving> Spinners;
	TArray<FSkin> Skins;
	FVector LastControls = FVector(-5.,-5.,-5.);
	double LastTime = -1.0;
	bool bDelta = false;
	double Spin = 0.0;
	FRotator LastPose = FRotator::ZeroRotator;
	double Turn = 0.0, Pitch = 0.0, Flap = 0.0;
};
