#pragma once

#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "SimLocalWeather.h"
#include "Async/Async.h"
#include "SimWeatherMix.h"

// Runtime components are registered on the sky actor. The storm has no physics
// bodies or persistent emitters. All positions come from the session clock.
struct FSimStormFx
{
	UProceduralMeshComponent* Rain = nullptr;
	UProceduralMeshComponent* Bolt = nullptr;
	UDirectionalLightComponent* FlashLight = nullptr;
	SimWeatherMix::FScene Sound;
	TArray<ULocalFogVolumeComponent*> Mist;
	TArray<FVector> Points;
	TArray<FLinearColor> Colours;
	TArray<int32> Indices;
	simcore::WeatherSite Site;
	simcore::SurfaceWeather Air;
	simcore::storm::Strike Strike;
	struct FEcho
	{
		double When, Range;
		FVector Source;
		TFuture<TArray<int16>> Pcm;
	};
	TArray<FEcho> Pending;
	struct FDrop { FVector Point; double Width, Threshold; };
	TArray<FDrop> Drops;
	int32 Count = 0, DrawCount = 0;
	double LastAmount = -1.;
	bool bFlashes = true, bSheltered = false, bMeshReady = false;
	double NextReport = -1., LastTime = -1., FlashAt = -100., NextRoof = -1., LastRain = -1.;
	float Light = 1.f;
	double RainTopCm = 0.;
	FVector Drift = FVector::ZeroVector;
	int32 LastSlot = -1;
	FIntPoint LastPool = FIntPoint(MAX_int32, MAX_int32);
	double PoolStrength = -1.;
	bool bStudy = false;

	void Init(AActor* Owner, bool bFull)
	{
		Count = bFull ? 1152 : 448;
		bFlashes = !FParse::Param(FCommandLine::Get(), TEXT("SimNoLightning"));
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PannoniaGround/M_SimStorm.M_SimStorm"));
		if (Material)
		{
			auto Mesh = [&]()
			{
				auto* C = NewObject<UProceduralMeshComponent>(Owner);
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->SetCanEverAffectNavigation(false);
				C->SetCastShadow(false);
				C->SetMaterial(0, Material);
				C->SetVisibility(false);
				C->RegisterComponent();
				return C;
			};
			Rain = Mesh();
			if (bFlashes) Bolt = Mesh();
		}
		else UE_LOG(LogSAM3D, Warning, TEXT("Build the storm material with tools/weather/study.ps1 -Phase ribbons"));
		if (bFlashes)
		{
			FlashLight = NewObject<UDirectionalLightComponent>(Owner);
			FlashLight->SetMobility(EComponentMobility::Movable);
			FlashLight->SetCastShadows(false);
			FlashLight->SetLightColor(FLinearColor(.64f, .75f, 1.f));
			FlashLight->SetIntensity(0.f);
			FlashLight->SetVisibility(false);
			FlashLight->RegisterComponent();
		}
		Sound.Init(Owner);
		Drops.Reserve(Count);
		for (int32 I = 0; I < Count; ++I)
		{
			const unsigned Seed = unsigned(I) * 7;
			const double Width = I % 3 ? 2500. : 1080.;
			Drops.Add(FDrop{FVector(simcore::storm::Draw(Seed) * Width, simcore::storm::Draw(Seed + 1) * Width,
				simcore::storm::Draw(Seed + 2) * 1450.), Width, simcore::storm::Draw(Seed + 3)});
		}
		// Drop ranking is stable across intensities. Only upload buckets which
		// contain visible streaks. Keep original draw order inside each bucket.
		Drops.StableSort([](const FDrop& A, const FDrop& B)
		{
			return int32(A.Threshold * 8.) < int32(B.Threshold * 8.);
		});
	}

	void UpdateMist(AActor* Owner, const simcore::MapTerrain* Ground, bool bFull, bool bReset)
	{
		// Cache a fixed, map-aligned grid. The outer row is attenuated before
		// recycling. Height extinction keeps the pool down on the valley floor.
		const double Strength = bFull && Ground ? Air.fog : 0.;
		constexpr double Pitch = 510.;
		const FIntPoint Cell(FMath::RoundToInt(Site.east_m / Pitch), FMath::RoundToInt(Site.north_m / Pitch));
		if (!bReset && LastPool == Cell && FMath::Abs(Strength - PoolStrength) < .025) return;
		LastPool = Cell;
		PoolStrength = Strength;
		int32 Used = 0;
		if (Strength > .035 && Ground)
		{
			for (int32 I = -2; I <= 2; ++I) for (int32 J = -2; J <= 2; ++J)
			{
				if (I * I + J * J > 5) continue;
				const double E = (Cell.X + I) * Pitch, N = (Cell.Y + J) * Pitch;
				const auto Local = SimLocalWeather::Site(Ground->Map(), E, N);
				const double Hollow = FMath::Clamp(Local.relief_m / 28. + .8 * Local.water, 0., 1.);
				if (Hollow < .08) continue;
				if (Used == Mist.Num())
				{
					auto* Fog = NewObject<ULocalFogVolumeComponent>(Owner);
					Fog->SetMobility(EComponentMobility::Movable);
					Fog->SetWorldScale3D(FVector(82.)); // unit radius of the component is 5 m
					Fog->SetRadialFogExtinction(0.f);
					Fog->SetHeightFogFalloff(32.f);
					Fog->SetFogPhaseG(.46f);
					Fog->SetFogAlbedo(FLinearColor(.80f,.86f,.91f));
					Fog->RegisterComponent();
					Mist.Add(Fog);
				}
				auto* Fog = Mist[Used++];
				const double H = Ground->Map().GroundHeight(E, N);
				Fog->SetWorldLocation(USimWorldSubsystem::EnuToUnreal(Ground->Link().GroundPoint(E, N, H + 8.)));
				Fog->SetHeightFogExtinction(float(Strength * Hollow * (1.25 - .18 * (I * I + J * J))));
				Fog->SetVisibility(true);
			}
		}
		for (int32 I = Used; I < Mist.Num(); ++I) Mist[I]->SetVisibility(false);
		if (bStudy) UE_LOG(LogSAM3D, Log, TEXT("Storm mist pools=%d fog=%.3f"), Used, Strength);
	}

	// Reuse indices and storage. The near volume wraps world-space drops,
	// so looking round or walking forward doesn't rotate rain with the viewer.
	void DrawRain(const FVector& Eye, double Time)
	{
		const double Vertical = FMath::Clamp((RainTopCm - Eye.Z) / 18000., 0., 1.);
		const bool bShow = Air.rain_mmh * Vertical > .08 && !bSheltered;
		if (!Rain) return;
		if (Rain->IsVisible() != bShow) Rain->SetVisibility(bShow);
		if (!bShow || Time == LastRain) return;
		LastRain = Time;
		const double Amount = FMath::Clamp(FMath::Sqrt(Air.rain_mmh * Vertical / 19.), .08, 1.);
		const FVector Velocity(Drift.X * 46., Drift.Y * 46., -820.);
		const FVector Tail = -Velocity * .029;
		const double Limit = FMath::CeilToDouble(Amount * 8.) / 8.;
		int32 Active = DrawCount;
		if (Limit != LastAmount)
		{
			Active = 0;
			while (Active < Count && Drops[Active].Threshold < Limit) ++Active;
			LastAmount = Limit;
		}
		if (DrawCount != Active)
		{
			DrawCount = Active;
			Indices.Reset(6 * Active);
			bMeshReady = false;
		}
		Points.Reset(4 * Active);
		Colours.Reset(4 * Active);
		const auto Wrap = [](double V, double Span) { return V - Span * FMath::FloorToDouble(V / Span + .5); };
		const FVector Centre = Eye.GridSnap(500.);
		const FVector Displacement = Velocity * Time - Eye;
		for (int32 I = 0; I < Active; ++I)
		{
			const auto& D = Drops[I];
			const FVector Pos = D.Point + Displacement;
			const FVector Offset(Wrap(Pos.X, D.Width), Wrap(Pos.Y, D.Width), Wrap(Pos.Z, 1450.));
			const FVector Head = Offset + Eye - Centre;
			const FVector Side = FVector::CrossProduct(Offset, Tail).GetSafeNormal() * (.20 + .00055 * Offset.Size());
			Points.Add(Head - Side);
			Points.Add(Head + Side);
			Points.Add(Head + Tail + Side * .32);
			Points.Add(Head + Tail - Side * .32);
			const double Edge = FMath::Max(FMath::Max(FMath::Abs(Offset.X), FMath::Abs(Offset.Y)) * 2. / D.Width, FMath::Abs(Offset.Z) / 725.);
			const double Keep = FMath::Clamp((Amount - D.Threshold) * 12., 0., 1.);
			const float Alpha = float(Keep * (.20 + .22 * Amount) * FMath::Clamp((1. - Edge) * 4., 0., 1.) *
				FMath::SmoothStep(45., 195., Offset.Size()));
			const FLinearColor C(.53f * Light, .64f * Light, .74f * Light, Alpha);
			Colours.Add(C); Colours.Add(C);
			Colours.Add(C.CopyWithNewOpacity(0.f)); Colours.Add(C.CopyWithNewOpacity(0.f));
			if (!bMeshReady)
			{
				const int32 K = I * 4;
				Indices.Append({K,K+1,K+2,K,K+2,K+3});
			}
		}
		Rain->SetWorldLocation(Centre);
		if (!bMeshReady)
		{
			Rain->CreateMeshSection_LinearColor(0, Points, Indices, {}, {}, Colours, {}, false);
			bMeshReady = true;
		}
		else Rain->UpdateMeshSection_LinearColor(0, Points, {}, {}, Colours, {});
	}

	void DrawBolt(const simcore::MapTerrain& Ground, const FVector& Eye)
	{
		const double E = Strike.east_m, N = Strike.north_m;
		const FVector Base = USimWorldSubsystem::EnuToUnreal(Ground.Link().GroundPoint(E, N, Ground.Map().GroundHeight(E, N)));
		FlashLight->SetWorldRotation((Eye - Base - FVector(0.,0.,280000.)).Rotation());
		if (!Bolt) return;
		Bolt->SetWorldLocation(Base);
		TArray<FVector> V;
		TArray<int32> Tri;
		TArray<FLinearColor> C;
		FVector Prev = FVector::ZeroVector;
		for (int32 I = 1; I <= 32; ++I)
		{
			const unsigned S = Strike.seed + unsigned(I) * 4;
			const FVector Next = Prev + FVector((simcore::storm::Draw(S) - .5) * 4000.,
				(simcore::storm::Draw(S + 1) - .5) * 4000., 2600.);
			const FVector Side = FVector::CrossProduct(Eye - Base - Prev, Next - Prev).GetSafeNormal() *
				(32. + .095 * Strike.distance_m);
			const int32 K = V.Num();
			V.Append({Prev - Side, Prev + Side, Next + Side, Next - Side});
			Tri.Append({K,K+1,K+2,K,K+2,K+3});
			for (int32 J = 0; J < 4; ++J) C.Add(FLinearColor(.82f,.91f,1.f,.95f));
			Prev = Next;
		}
		Bolt->CreateMeshSection_LinearColor(0, V, Tri, {}, {}, C, {}, false);
	}

	void Schedule(const simcore::MapTerrain* Ground, const FVector& Eye)
	{
		const double E = Strike.east_m, N = Strike.north_m;
		const FVector Source = Ground ? USimWorldSubsystem::EnuToUnreal(Ground->Link().GroundPoint(E, N,
			Ground->Map().GroundHeight(E, N) + 300.)) : Eye + FVector(0.,0.,30000.);
		auto& Echo = Pending.AddDefaulted_GetRef();
		Echo.When = FlashAt + Strike.delay_s;
		Echo.Range = Strike.distance_m;
		Echo.Source = Source;
		if (Sound.bEnabled)
		{
			const int32 Take = Sound.Library.Choose(Strike.seed, Strike.distance_m);
			const PannoniaSound::Clip Recording = Take >= 0 ? Sound.Library.clips[Take] : nullptr;
			const FString Name = Take >= 0 ? UTF8_TO_TCHAR(PannoniaSound::Files[Take]) : TEXT("synthetic");
			UE_LOG(LogSAM3D, Log, TEXT("Weather thunder source=%s frames=%d"), *Name, PannoniaSound::ThunderLength(Recording));
			Echo.Pcm = Async(EAsyncExecution::ThreadPool, [Recording, Seed = Strike.seed, Range = Strike.distance_m]()
			{
				TArray<int16> Samples;
				Samples.SetNumUninitialized(PannoniaSound::ThunderLength(Recording));
				PannoniaSound::RenderThunder(Recording, Seed, Range, Samples.GetData());
				return Samples;
			});
		}
	}

	void Reset()
	{
		Pending.Reset();
		Sound.Reset();
		NextReport = LastTime = NextRoof = LastRain = -1.;
		FlashAt = -100.;
		LastSlot = -1;
		if (FlashLight) FlashLight->SetVisibility(false);
		if (Bolt) Bolt->SetVisibility(false);
		if (Rain) Rain->SetVisibility(false);
	}

	void Tick(AActor* Owner, const simcore::ScenarioRunner& Session, const simcore::WeatherPreset& Preset,
		double Time, double StudyHour, bool bSounding)
	{
		if (bStudy && LastTime >= 0.) return;
		if (Time < LastTime || Time - LastTime > 2.) Reset();
		Sound.Clock(Time != LastTime);
		if (Time == LastTime) return;
		LastTime = Time;
		const FVector Eye = SimLocalWeather::Eye(Owner);
		const auto* Ground = Session.MapGround();
		if (Time >= NextRoof && (Sound.bEnabled || Air.rain_mmh > .08 || !Pending.IsEmpty()))
		{
			NextRoof = Time + (Air.rain_mmh > .08 ? .12 : .35);
			FCollisionQueryParams Query(SCENE_QUERY_STAT(StormShelter), false, Owner);
			bSheltered = Owner->GetWorld()->LineTraceTestByChannel(Eye, Eye + FVector(0.,0.,6500.), ECC_Visibility, Query);
			if (bStudy || Time >= NextReport)
			{
				NextReport = Time + 10.;
				UE_LOG(LogSAM3D, Log, TEXT("Storm precipitation sheltered=%d quads=%d rate=%.2f t=%.3f drawn=%d"), int32(bSheltered), Count, Air.rain_mmh, Time, bSheltered ? 0 : DrawCount);
			}
		}
		DrawRain(Eye, bStudy ? StudyHour * 3600. : Time);
		if (!bStudy && Sound.bEnabled && Time >= Sound.NextMix)
		{
			Sound.Update(Owner, Ground, Eye, Drift, Air, Site, Session.Clock().SunAtSession(Time).elevation_rad,
				bSheltered, Time, FMath::Clamp((RainTopCm - Eye.Z) / 18000., 0., 1.), bSounding);
		}
		if (Preset.cycle.peak_mmh <= 0.) return;
		const double Seconds = bStudy ? FMath::RoundToDouble(StudyHour * 3600.) : Session.Clock().LocalHourAt(Time) * 3600.;
		const int32 Slot = FMath::FloorToInt(Seconds / 24.);
		const double Age = Seconds - Slot * 24.;
		if (LastSlot != Slot)
		{
			LastSlot = Slot;
			Strike = simcore::storm::Nearest(Preset, Slot, Site);
			if (Strike.active && Age <= .48)
			{
				FlashAt = Time - Age;
				if (FlashLight && Ground) DrawBolt(*Ground, Eye);
				if (!bStudy) Schedule(Ground, Eye);
				UE_LOG(LogSAM3D, Log, TEXT("Storm event slot=%d range=%.0fm delay=%.2fs flash=%d"), Slot,
					Strike.distance_m, Strike.delay_s, int32(bFlashes));
			}
		}
		const double Pulse = simcore::storm::Flash(bStudy ? Age : Time - FlashAt);
		if (FlashLight)
		{
			const bool bLit = Strike.active && Pulse > .003;
			if (FlashLight->IsVisible() != bLit) FlashLight->SetVisibility(bLit);
			if (bLit) FlashLight->SetIntensity(float(10. * Pulse / (1. + Strike.distance_m / 4200.)));
			if (Bolt && Bolt->IsVisible() != bLit) Bolt->SetVisibility(bLit);
		}
		for (int32 K = Pending.Num() - 1; K >= 0; --K)
		{
			auto& Echo = Pending[K];
			if (Echo.When > Time) continue;
			if (Time - Echo.When < .5)
			{
				if (Echo.Pcm.IsValid())
				{
					if (!Echo.Pcm.IsReady()) continue;
					Sound.Thunder(Owner, Echo.Source, Echo.Pcm.Get(), Echo.Range, Time);
				}
				UE_LOG(LogSAM3D, Log, TEXT("Storm thunder at %.3f s, range %.0f m, due %.3f"), Time, Echo.Range, Echo.When);
			}
			else UE_LOG(LogSAM3D, Warning, TEXT("Storm missed late echo"));
			Pending.RemoveAtSwap(K);
		}
	}
};
