#pragma once

#include "Async/Async.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "SimLocalWeather.h"

// The worker owns only immutable simcore inputs. A map change can release
// this object while an old result is still in flight.
struct FSimRainField
{
	struct FSample
	{
		simcore::storm::WeatherGrid Grid;
		double Second, WorkerMs = 0.;
		FVector Eye;
		float Light;
		FSample(const FVector& Camera, const simcore::Vec3& Enu, double At, bool bLean, float Brightness)
			: Grid(Enu.x, Enu.y, bLean), Second(At), Eye(Camera), Light(Brightness) {}
	};
	using FData = TSharedPtr<FSample, ESPMode::ThreadSafe>;
	TFuture<FData> Pending;
	FData Current;
	TWeakObjectPtr<UProceduralMeshComponent> Veils;
	FString PresetId;
	const bool bLean = FParse::Param(FCommandLine::Get(), TEXT("SimLeanSky"));
	const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("SimRegionalWeather"));

	// Weather captures need a settled texture before the cost window opens.
	// Never block the game thread or hold the simulation clock for this.
	double ShotDeadline = 0.;
	bool ReadyForShot(double Hour, const FVector& Camera) const
	{
		return bOff || (Current && FMath::Abs(Current->Second - Hour * 3600.) < .01 &&
			FVector::DistSquaredXY(Camera, Current->Eye) < FMath::Square(230000.));
	}

	void Clear()
	{
		if (Veils.IsValid()) Veils->DestroyComponent();
	}

	static void Publish(UTexture2D* Texture, const simcore::storm::WeatherGrid& Grid, bool bFirst)
	{
		const int32 Side = Grid.side;
		auto* Bytes = new FColor[Side * Side];
		for (int32 I = 0; I < Side * Side; ++I)
		{
			const auto& C = Grid.cells[static_cast<size_t>(I)];
			Bytes[I] = FColor(uint8(C.soil * 255. + .5), uint8(C.road * 255. + .5), 0, 255);
		}
		if (bFirst)
		{
			Texture->SRGB = false;
			Texture->NeverStream = true;
			Texture->AddressX = TA_Clamp;
			Texture->AddressY = TA_Clamp;
			Texture->Filter = TF_Bilinear;
			auto& Data = Texture->GetPlatformData()->Mips[0].BulkData;
			FMemory::Memcpy(Data.Lock(LOCK_READ_WRITE), Bytes, Side * Side * sizeof(FColor));
			Data.Unlock();
			delete[] Bytes;
			Texture->UpdateResource();
		}
		else
		{
			Texture->UpdateTextureRegions(0, 1, new FUpdateTextureRegion2D(0,0,0,0,Side,Side), Side * 4, 4,
				reinterpret_cast<uint8*>(Bytes), [](uint8* Data, const FUpdateTextureRegion2D* Region)
				{
					delete[] reinterpret_cast<FColor*>(Data);
					delete Region;
				});
		}
	}

	// Sample the actual rain depth along each azimuth. A few concentric
	// strips integrate the visible streaks from the cloud deck to the ground.
	// All columns share a mesh, independent of the count of wet cells.
	int32 Curtains(AActor* Owner, const simcore::MapFrameLink& Link, const simcore::WindDef& Wind)
	{
		const auto& G = Current->Grid;
		if (bLean || Current->Light <= .02f || std::none_of(G.cells.begin(), G.cells.end(),
			[](const auto& Cell) { return Cell.rain_mmh > .45; }))
		{
			if (Veils.IsValid()) Veils->SetVisibility(false);
			return 0;
		}
		const FVector Centre = Current->Eye;
		const auto Origin = USimWorldSubsystem::UnrealToEnu(Centre);
		const double Yaw = FMath::DegreesToRadians(Wind.from_deg);
		const FVector Upwind(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.);
		constexpr int32 Steps = 160;
		constexpr int32 Layers = 6;
		constexpr double Heights[Layers] = {-.18,.015,.28,.70,.97,1.45};
		constexpr float Fade[Layers] = {0.f,.35f,.78f,1.f,.84f,0.f};
		TArray<FVector> Vertices;
		TArray<FLinearColor> Colours;
		TArray<int32> Triangles;
		int32 Wet = 0;
		Vertices.Reserve(4 * (Steps + 1) * Layers);
		Colours.Reserve(4 * (Steps + 1) * Layers);
		Triangles.Reserve(4 * Steps * (Layers - 1) * 6);
		{
			// Back to front. Keep a gap around the observer for the local drops.
			for (const double Radius : {9900., 6300., 3300., 1400.})
			{
				const int32 Base = Vertices.Num();
				for (int32 I = 0; I <= Steps; ++I)
				{
					const double A = 2. * UE_DOUBLE_PI * (I % Steps) / Steps;
					const double East = FMath::Sin(A), North = FMath::Cos(A);
					const double E = Origin.x + Radius * East, N = Origin.y + Radius * North;
					const auto S = G.At(E, N);
					const auto P = Link.FrameToMap(E, N);
					const FVector Foot = USimWorldSubsystem::EnuToUnreal(Link.GroundPoint(P.east_m, P.north_m, S.height_m));
					const double Depth = FMath::Clamp(S.ceiling_m - S.height_m, 320., 2500.);
					const double Rift = .79 + .14 * FMath::Sin(E * .009 + N * .016) + .07 * FMath::Sin(E * .029 - N * .019);
					const float Strength = float(.50 * Rift * FMath::SmoothStep(.45, 14., S.rain_mmh));
					if (Strength > .015f) ++Wet;
					for (int32 Z = 0; Z < Layers; ++Z)
					{
						const double H = Heights[Z] * Depth * 100.;
						Vertices.Add(Foot - Centre + FVector(0.,0.,H) + Upwind * H * FMath::Min(.55, .036 * Wind.speed_mps));
						const float V = Current->Light * float(.052 - .017 * Heights[Z]);
						Colours.Add(FLinearColor(V * .74f, V * .90f, V * 1.12f, Strength * Fade[Z]));
						if (I && Z && (Strength > .001f || Colours[Colours.Num() - 1 - Layers].A > .001f ||
							Colours[Colours.Num() - 2 - Layers].A > .001f))
						{
							const int32 K = Base + I * Layers + Z;
							Triangles.Append({K-Layers-1, K-Layers, K, K-Layers-1, K, K-1});
						}
					}
				}
			}
		}
		if (Wet == 0)
		{
			if (Veils.IsValid()) Veils->SetVisibility(false);
			return 0;
		}
		if (!Veils.IsValid())
		{
			auto* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PannoniaGround/M_SimStorm.M_SimStorm"));
			if (!Mat) return 0;
			auto* Mesh = NewObject<UProceduralMeshComponent>(Owner);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCanEverAffectNavigation(false);
			Mesh->SetCastShadow(false);
			Mesh->SetTranslucentSortPriority(-2);
			Mesh->SetMaterial(0, Mat);
			Mesh->RegisterComponent();
			Veils = Mesh;
		}
		Veils->SetWorldLocation(Centre);
		Veils->CreateMeshSection_LinearColor(0, Vertices, Triangles, {}, {}, Colours, {}, false);
		Veils->SetVisibility(true);
		return Wet;
	}

	void Update(AActor* Owner, const std::shared_ptr<const simcore::MapData>& Map,
		const std::shared_ptr<const simcore::MapFrameLink>& Link, const simcore::WeatherPreset& Preset,
		simcore::SkyClock Clock, double Time, double StudyHour, TObjectPtr<UTexture2D>& Atlas,
		const TArray<TObjectPtr<UMaterialInstanceDynamic>>& Ground, UMaterialInstanceDynamic* Road)
	{
		if (bOff || !Map || !Link) return;
		const FVector Camera = SimLocalWeather::Eye(Owner);
		const auto Enu = USimWorldSubsystem::UnrealToEnu(Camera);
		const bool bStudy = StudyHour >= 0.;
		if (bStudy) Clock.start_local_h = StudyHour;
		const double Seconds = bStudy ? 0. : FMath::FloorToDouble(Time);
		const double Stamp = Clock.start_local_h * 3600. + Seconds;
		const FString Id = UTF8_TO_TCHAR(Preset.id.c_str());
		const double Interval = bLean ? 16. : 8.;
		const auto IsCurrent = [&](const FData& D)
		{
			return D && Stamp >= D->Second && Stamp - D->Second < (bStudy ? .01 : Interval) &&
				FVector::DistSquaredXY(Camera, D->Eye) < FMath::Square(230000.);
		};
		if (Pending.IsValid())
		{
			if (!Pending.IsReady()) return;
			FData Result = Pending.Get();
			Pending = TFuture<FData>();
			if (Id == PresetId && IsCurrent(Result))
			{
				const double Start = FPlatformTime::Seconds();
				const bool bRebind = !Current || Current->Grid.east_m != Result->Grid.east_m ||
					Current->Grid.north_m != Result->Grid.north_m;
				Current = MoveTemp(Result);
				const auto& G = Current->Grid;
				const bool bFirst = !Atlas;
				if (!Atlas) Atlas = UTexture2D::CreateTransient(G.side, G.side, PF_B8G8R8A8);
				if (!Atlas) { Current.Reset(); return; }
				Publish(Atlas.Get(), G, bFirst);
				if (bFirst || bRebind)
				{
					const FLinearColor UV(float(G.east_m), float(G.north_m), float(1. / (G.pitch_m * G.side)), 0.f);
					const auto Bind = [&](UMaterialInstanceDynamic* Mid)
					{
						if (!Mid) return;
						if (bFirst) Mid->SetTextureParameterValue(TEXT("WeatherAtlas"), Atlas.Get());
						Mid->SetVectorParameterValue(TEXT("WeatherEN"), UV);
					};
					for (const auto& Mid : Ground) Bind(Mid.Get());
					Bind(Road);
				}
				const int32 Wet = Curtains(Owner, *Link, Preset.surface_wind);
				const auto Here = G.At(Enu.x, Enu.y);
				UE_LOG(LogSAM3D, Log, TEXT("Rain grid time=%.2f side=%d bindings=%d curtains=%d soil=%.3f road=%.3f rain=%.3f worker=%.3fms publish=%.3fms"),
					Stamp, G.side, Ground.Num() + int32(Road != nullptr), Wet, Here.soil, Here.road, Here.rain_mmh,
					Current->WorkerMs, (FPlatformTime::Seconds() - Start) * 1000.);
			}
		}
		if (Id == PresetId && IsCurrent(Current)) return;
		if (Id != PresetId) Current.Reset();
		PresetId = Id;
		const double Sun = Clock.SunAtSession(Seconds).elevation_rad;
		const FData Data = MakeShared<FSample, ESPMode::ThreadSafe>(Camera, Enu, Stamp, bLean,
			float(FMath::SmoothStep(-.105, .15, Sun)));
		Pending = Async(EAsyncExecution::ThreadPool, [Map, Link, Preset, Clock, Seconds, Data]()
		{
			const double Start = FPlatformTime::Seconds();
			Data->Grid.Fill(Preset, Clock, Seconds, [&](double E, double N, double& Height)
			{
				const auto P = Link->FrameToMap(E, N);
				Height = Map->GroundHeight(P.east_m, P.north_m);
				return SimLocalWeather::Site(*Map, P.east_m, P.north_m);
			});
			Data->WorkerMs = (FPlatformTime::Seconds() - Start) * 1000.;
			return Data;
		});
	}
};
