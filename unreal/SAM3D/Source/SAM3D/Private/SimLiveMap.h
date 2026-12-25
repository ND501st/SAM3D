#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"

class USimWorldSubsystem;
class APlayerController;
class AHUD;
class UCanvas;

// All world coordinates on the page are metres in the country's ENU frame.
struct FSimMapLens
{
	FVector2D Centre = FVector2D::ZeroVector, Origin = FVector2D::ZeroVector;
	double Mpp = 100.;
	FVector2D Screen(FVector2D P) const { return Origin + FVector2D(P.X-Centre.X, Centre.Y-P.Y)/Mpp; }
	FVector2D World(FVector2D P) const { return Centre + FVector2D(P.X-Origin.X, Origin.Y-P.Y)*Mpp; }
	void Zoom(FVector2D Anchor, double Factor)
	{
		const FVector2D A = World(Anchor);
		Mpp = FMath::Clamp(Mpp*Factor, .125, 3000.);
		Centre += A - World(Anchor);
	}
	void Pan(FVector2D Pixels) { Centre += FVector2D(-Pixels.X, Pixels.Y)*Mpp; }
};

struct FSimLiveMap
{
	using V = FVector2D;
	enum class EKind : uint8 { Own, Missile, Air, Ground, Site, Formation };
	struct FMark
	{
		FString Key, Name, Model;
		EKind Kind;
		bool Friend;
		V At;
		double Heading, Speed, Alt;
	};
	struct FTrail
	{
		struct FSample { V At; double Time; };
		TArray<FSample> Points;
	};
	struct FLine { V A, B; int32 Layer; };
	struct FTown { V At; FString Label; double Radius; };
	struct FHit { V At; TArray<int32> Indices; };
	struct FButton { FBox2D Box; int32 Id; };
	FSimMapLens Lens;
	TArray<FMark> Marks;
	TArray<FLine> Lines;
	TArray<V> ContactLine;
	TArray<FTown> Towns;
	TArray<FHit> Hits;
	TArray<FButton> Buttons;
	TMap<FString,FTrail> Trails;
	TMap<FString,int32> ByKey;
	TStrongObjectPtr<UTexture2D> Relief;
	FBox2D ReliefArea{ForceInit};
	V Mouse = V::ZeroVector, Drag = V::ZeroVector, Extent = V(1280,720);
	FString Selected, Hover, Clock, Coordinate;
	bool bAll = true, bFriends = true, bEnemies = true, bMissiles = true, bLabels = true, bTrails = true;
	bool bAutoFit = false, bFollow = false, bDragging = false, bRuler = false, bFit = true, bPaused = false, bRecordedMissile = false;
	int32 Points = 0, LastCheck = -1, Crowd = 0;
	V A = V::ZeroVector, B = V::ZeroVector;
	double NextFit = 0., Now = 0., Scale = 1., LastUpdate = -1.;
	const void* Source = nullptr;
	FString CheckPath;
	void Update(USimWorldSubsystem& Sim, APlayerController& Pc, bool bBothSides);
	void Draw(AHUD& Hud, UCanvas& Surface);
	void Paint(AHUD* Hud, bool bRecord);
	void BuildBase(USimWorldSubsystem& Sim);
	void Collect(USimWorldSubsystem& Sim);
	void Layout();
	void Input(APlayerController& Pc);
	bool Visible(const FMark& M) const;
	void Action(int32 N);
	void SelectAt(V Point);
	void FitAll();
};
