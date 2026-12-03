#include "SimCrewTorchComponent.h"

#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SAM3D.h"
#include "SimNightLook.h"
#include "SimWorldSubsystem.h"

namespace
{
	// The lens: a disc about 4 cm across (the KSF-1's window), drawn as a small sphere.
	constexpr double LensRadiusM = 0.02;
	// How far a torch's light is drawn, cm: past it a blue torch lights nothing the eye could see.
	constexpr float AttenuationCm = 4000.0f;
	// The player's hand from his eyes, cm: a little right, below and ahead.
	const FVector PlayerHandFromEye(20.0, 18.0, -45.0);
}

USimCrewTorchComponent::USimCrewTorchComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	bForceOn = FParse::Param(FCommandLine::Get(), TEXT("SimTorch"));
}

bool USimCrewTorchComponent::LoadDef()
{
	bDefTried = true;
	USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim == nullptr)
	{
		return false;
	}
	simcore::TorchDef Def;
	std::string Error;
	if (!simcore::LoadTorchDef(TCHAR_TO_UTF8(*Sim->GetDataDirectory()), "crew/torch.json", Def, &Error))
	{
		UE_LOG(LogSAM3D, Warning, TEXT("Torch: %s; the code's own torch stands in"), UTF8_TO_TCHAR(Error.c_str()));
		return false;
	}
	Torches.SetDef(Def);
	if (bForceOn)
	{
		Torches.SetPlayerWants(true);
	}
	UE_LOG(LogSAM3D, Log, TEXT("Torch: the crew carry the %s (%.0f cd, discipline filter %s)"), UTF8_TO_TCHAR(Def.model.c_str()), Def.axial_cd,
		UTF8_TO_TCHAR(Def.discipline_filter.c_str()));
	return true;
}

void USimCrewTorchComponent::SetPlayer(const FString& Station, const FVector& EyeLocation, const FRotator& EyeRotation)
{
	PlayerStation = Station;
	PlayerEye = EyeLocation;
	PlayerLook = EyeRotation;
	Torches.SetPlayerStation(TCHAR_TO_UTF8(*Station));
}

bool USimCrewTorchComponent::TogglePlayerTorch()
{
	return Torches.TogglePlayer();
}

FString USimCrewTorchComponent::CyclePlayerFilter()
{
	return UTF8_TO_TCHAR(Torches.CyclePlayerFilter().c_str());
}

bool USimCrewTorchComponent::IsPlayerTorchLit() const
{
	const simcore::TorchState* T = Torches.Of(Torches.PlayerStation());
	return T != nullptr && T->on;
}

USimCrewTorchComponent::FLamp& USimCrewTorchComponent::LampFor(const FString& Station)
{
	for (FLamp& L : Lamps)
	{
		if (L.Station == Station)
		{
			return L;
		}
	}
	FLamp& L = Lamps.AddDefaulted_GetRef();
	L.Station = Station;
	AActor* Owner = GetOwner();
	L.Light = NewObject<USpotLightComponent>(Owner);
	L.Light->SetMobility(EComponentMobility::Movable);
	L.Light->SetupAttachment(this);
	L.Light->SetUsingAbsoluteLocation(true);
	L.Light->SetUsingAbsoluteRotation(true);
	L.Light->SetIntensityUnits(ELightUnits::Candelas);
	L.Light->SetAttenuationRadius(AttenuationCm);
	L.Light->SetCastShadows(true);
	L.Light->SetVolumetricScatteringIntensity(0.0f);
	L.Light->SetVisibility(false);
	L.Light->RegisterComponent();
	Owned.Add(L.Light);
	L.Lens = NewObject<UStaticMeshComponent>(Owner);
	L.Lens->SetMobility(EComponentMobility::Movable);
	L.Lens->SetupAttachment(this);
	L.Lens->SetUsingAbsoluteLocation(true);
	L.Lens->SetUsingAbsoluteRotation(true);
	L.Lens->SetUsingAbsoluteScale(true);
	L.Lens->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	L.Lens->SetCastShadow(false);
	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		L.Lens->SetStaticMesh(Sphere);
		L.Lens->SetWorldScale3D(FVector(LensRadiusM * 2.0));  // the basic sphere is 1 m across
	}
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Sky/M_TorchLens.M_TorchLens")))
	{
		L.LensMaterial = UMaterialInstanceDynamic::Create(M, this);
		L.Lens->SetMaterial(0, L.LensMaterial);
	}
	L.Lens->SetVisibility(false);
	L.Lens->RegisterComponent();
	Owned.Add(L.Lens);
	if (L.LensMaterial != nullptr)
	{
		Owned.Add(L.LensMaterial);
	}
	return L;
}

void USimCrewTorchComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	if (R == nullptr)
	{
		for (FLamp& L : Lamps)
		{
			L.Light->SetVisibility(false);
			L.Lens->SetVisibility(false);
		}
		return;
	}
	if (!bDefTried)
	{
		LoadDef();
	}
	const bool bWasLit = IsPlayerTorchLit();
	Torches.Update(R->CrewBodies(), R->LightNow());
	if (IsPlayerTorchLit() != bWasLit)
	{
		UE_LOG(LogSAM3D, Log, TEXT("Torch: the player's %s (%s filter)"), IsPlayerTorchLit() ? TEXT("lit") : TEXT("out"),
			UTF8_TO_TCHAR(Torches.PlayerFilter().c_str()));
	}
	const simcore::TorchDef& Def = Torches.Def();
	const FSimNightLook& Look = FSimNightLook::Current();
	for (const simcore::TorchState& T : Torches.Torches())
	{
		FLamp& L = LampFor(UTF8_TO_TCHAR(T.station.c_str()));
		const simcore::TorchFilter* F = Def.Filter(T.filter);
		if (!T.on || F == nullptr)
		{
			L.Light->SetVisibility(false);
			L.Lens->SetVisibility(false);
			continue;
		}
		FVector At;
		FRotator Aim;
		if (T.player)
		{
			// His torch where he looks, from his hand.
			At = PlayerEye + PlayerLook.RotateVector(PlayerHandFromEye);
			Aim = PlayerLook;
		}
		else
		{
			// Held low in front of him and pointed at the ground a few steps ahead, the way he walks.
			At = USimWorldSubsystem::EnuToUnreal(T.hand_enu);
			Aim = FRotator(-Def.aim_down_deg, FMath::RadiansToDegrees(T.heading_rad), 0.0);
		}
		const double RealCd = Def.axial_cd * F->transmittance;
		const float Cd = static_cast<float>(Look.EngineCandela(RealCd));
		const FLinearColor Colour(static_cast<float>(F->r), static_cast<float>(F->g), static_cast<float>(F->b));
		L.Light->SetWorldLocationAndRotation(At, Aim);
		L.Light->SetIntensity(Cd);
		L.Light->SetLightColor(Colour);
		L.Light->SetInnerConeAngle(static_cast<float>(Def.beam_half_angle_deg * 0.7));
		L.Light->SetOuterConeAngle(static_cast<float>(FMath::Min(Def.beam_half_angle_deg * 1.8, Def.spill_half_angle_deg)));
		L.Light->SetVisibility(true);
		// The lens just ahead of the hand, its glow its light over its area (capped: a point that blooms, not a sun).
		L.Lens->SetWorldLocation(At + Aim.Vector() * 3.0);
		L.Lens->SetVisibility(!T.player);  // his own lens is below his eyes, out of view
		if (L.LensMaterial != nullptr)
		{
			const double Luminance = FMath::Min(static_cast<double>(Cd) / (UE_DOUBLE_PI * LensRadiusM * LensRadiusM), 50.0);
			L.LensMaterial->SetVectorParameterValue(TEXT("Color"), Colour);
			L.LensMaterial->SetScalarParameterValue(TEXT("Intensity"), static_cast<float>(Luminance));
		}
	}
}
