#pragma once

#include "Components/AudioComponent.h"
#include "EngineUtils.h"
#include "SimClutterRing.h"
#include "SimMapActor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/FileHelper.h"
#include "SimWorldSubsystem.h"
#include "WeatherRecordings.h"
#include <atomic>

namespace SimWeatherMix
{
inline TAutoConsoleVariable<float> Volume(TEXT("sam3d.WeatherVolume"), 1.f,
	TEXT("Atmosphere, wind, precipitation and thunder level (0 to 2)."));

// Only this state is shared with the render callback. No scene queries,
// component access, or gameplay time on the mixer thread.
struct FStream
{
	PannoniaSound::Voice Synth;
	std::atomic<float> Gain{0}, Activity{0}, Openness{1};
	std::atomic<int32> Blocks{0};
	explicit FStream(int32 Index) : Synth(static_cast<PannoniaSound::Layer>(Index)) {}

	void Fill(USoundWaveProcedural* Wave, int32 Needed)
	{
		const PannoniaSound::Level Target{Gain.load(), Activity.load(), Openness.load()};
		int16 Buffer[1024];
		while (Needed > 0)
		{
			const int32 N = FMath::Min(1024, Needed);
			for (int32 J = 0; J < N; ++J)
			{
				const float V = Synth.Next(Target);
				Buffer[J] = int16(32767.f * FMath::Clamp(V, -1.f, 1.f));
			}
			Wave->QueueAudio(reinterpret_cast<const uint8*>(Buffer), N * sizeof(int16));
			Needed -= N;
		}
		++Blocks;
	}
};

inline UAudioComponent* Source(AActor* Owner)
{
	auto* Audio = NewObject<UAudioComponent>(Owner);
	Audio->bAutoActivate = false;
	Audio->bAutoDestroy = false;
	Audio->bStopWhenOwnerDestroyed = true;
	Audio->bIsUISound = false;
	Audio->bAllowSpatialization = true;
	Audio->bOverrideAttenuation = true;
	// Distances are accounted for by the environment model. Let the selected
	// Unreal output device handle speaker layout and listener rotation.
	Audio->AttenuationOverrides.bAttenuate = false;
	Audio->AttenuationOverrides.bSpatialize = true;
	Audio->AttenuationOverrides.bEnableOcclusion = false;
	Audio->AttenuationOverrides.bEnableReverbSend = false;
	Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(2000000., 0., 0.);
	Audio->bOverridePriority = true;
	Audio->Priority = .28f;
	Audio->SetUsingAbsoluteLocation(true);
	Audio->RegisterComponent();
	return Audio;
}

struct FBed
{
	UAudioComponent* Audio = nullptr;
	TSharedPtr<FStream, ESPMode::ThreadSafe> Stream;
	double StopAt = -1.;
	void Update(AActor* Owner, int32 Index, const FVector& Point, const PannoniaSound::Level& Target, double Time, const PannoniaSound::Recordings& Library)
	{
		if (Target.gain < .001f)
		{
			if (!Audio || !Audio->IsPlaying()) return;
			Stream->Gain = 0.f;
			if (StopAt < 0.) StopAt = Time + .65;
			if (Time >= StopAt) Audio->Stop();
			return;
		}
		if (!Audio)
		{
			Stream = MakeShared<FStream, ESPMode::ThreadSafe>(Index);
			Stream->Synth.SetLoop(Library.Loop(static_cast<PannoniaSound::Layer>(Index)));
			Audio = Source(Owner);
			auto* Wave = NewObject<USoundWaveProcedural>(Audio);
			Wave->SetSampleRate(PannoniaSound::Rate);
			Wave->NumChannels = 1;
			Wave->Duration = INDEFINITELY_LOOPING_DURATION;
			Wave->bLooping = false;
			Wave->OnSoundWaveProceduralUnderflow.BindLambda([Render = Stream](USoundWaveProcedural* Sound, int32 Samples)
			{
				Render->Fill(Sound, Samples);
			});
			Audio->SetSound(Wave);
			Audio->SetVolumeMultiplier(.43f);
		}
		StopAt = -1.;
		Stream->Activity = Target.activity;
		Stream->Openness = Target.openness;
		Stream->Gain = Target.gain;
		Audio->SetWorldLocation(Point);
		if (!Audio->IsPlaying()) Audio->FadeIn(.18f, 1.f);
	}
};

struct FThunder
{
	UAudioComponent* Audio = nullptr;
	double StopAt = -1.;
	float Strength = 0;
};

struct FScene
{
	PannoniaSound::Recordings Library;
	FBed Beds[PannoniaSound::Layers];
	FThunder Rolls[2];
	int32 Roll = 0;
	double NextMix = -1., NextSurvey = -1., NextLog = -1., LastMix = -1.;
	FVector LastPlacement = FVector::ZeroVector, LastEye = FVector::ZeroVector, SurveyEye = FVector::ZeroVector;
	FVector Water = FVector::ForwardVector, Trees = FVector::RightVector;
	float Shore = 0, Wood = 0, Walls = 0, Height = 0, Master = 0, Cover = 0, Paved = 0;
	TWeakObjectPtr<USimClutterRing> Ring;
	FVector Velocity = FVector::ZeroVector;
	bool bPaused = false;
	double LastAdvance = 0.;
	bool bEnabled = false;

	void Init(AActor* Owner)
	{
		bEnabled = FApp::CanEverRenderAudio() && Owner->GetWorld()->AllowAudioPlayback() &&
			!FParse::Param(FCommandLine::Get(), TEXT("SimNoWeatherAudio"));
		int32 Loaded = 0;
		if (bEnabled && !FParse::Param(FCommandLine::Get(), TEXT("SimSyntheticWeather")))
		{
			if (const auto* Sim = Owner->GetWorld()->GetSubsystem<USimWorldSubsystem>())
			{
				const FString Root = FPaths::Combine(Sim->GetDataDirectory(), TEXT("weather/recordings"));
				for (int32 I = 0; I < PannoniaSound::TakeCount; ++I)
				{
					const FString Path = FPaths::Combine(Root, UTF8_TO_TCHAR(PannoniaSound::Files[I]));
					TArray<uint8> Bytes;
					if (FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
						Library.clips[I] = PannoniaSound::Decode(Bytes.GetData(), Bytes.Num());
					if (Library.clips[I]) ++Loaded;
					else UE_LOG(LogSAM3D, Warning, TEXT("Unavailable weather recording %s"), *Path);
				}
			}
		}
		UE_LOG(LogSAM3D, Log, TEXT("Weather audio enabled=%d recordings=%d/%d"), int32(bEnabled), Loaded, int32(PannoniaSound::TakeCount));
	}
	void Reset()
	{
		NextMix = NextSurvey = NextLog = LastMix = -1.;
		Library.previous = -1;
		Velocity = FVector::ZeroVector;
		Ring.Reset();
		bPaused = false;
		LastAdvance = FPlatformTime::Seconds();
		for (auto& Bed : Beds)
		{
			if (Bed.Audio) Bed.Audio->Stop();
			Bed.StopAt = -1.;
		}
		for (auto& R : Rolls)
		{
			if (R.Audio) R.Audio->Stop();
			R.StopAt = -1.;
		}
	}

	// Sim time can remain unchanged for several render frames.
	void Clock(bool bAdvanced)
	{
		if (!bEnabled) return;
		const double Now = FPlatformTime::Seconds();
		if (bAdvanced) LastAdvance = Now;
		const bool bHold = Now - LastAdvance > .25;
		if (bPaused == bHold) return;
		bPaused = bHold;
		for (auto& Bed : Beds) if (Bed.Audio) Bed.Audio->SetPaused(bHold);
		for (auto& R : Rolls) if (R.Audio) R.Audio->SetPaused(bHold);
	}

	// Look in eight fixed compass directions. Keep the previous bearing in
	// uniform forest or open water. Do not scan the road or scenery lists.
	void Survey(AActor* Owner, const simcore::MapTerrain* Ground, const FVector& Eye)
	{
		SurveyEye = Eye;
		Wood = Shore = Height = Walls = Paved = 0;
		if (!Ground) return;
		if (!Ring.IsValid())
		{
			for (TActorIterator<ASimMapActor> It(Owner->GetWorld()); It; ++It)
			{
				Ring = It->FindComponentByClass<USimClutterRing>();
				if (Ring.IsValid()) break;
			}
		}
		const auto* Detail = Ring.Get();
		const auto Enu = USimWorldSubsystem::UnrealToEnu(Eye);
		const auto& Link = Ground->Link();
		const auto& Map = Ground->Map();
		const auto P = Link.FrameToMap(Enu.x, Enu.y);
		if (Detail) Paved = Detail->SoundSurface(P.east_m, P.north_m).bHard ? 1.f : 0.f;
		Height = float(Enu.z - Link.GroundPoint(P.east_m, P.north_m, Map.GroundHeight(P.east_m, P.north_m)).z);
		FVector BankDir = FVector::ZeroVector, TreeDir = FVector::ZeroVector;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(WeatherAcoustics), false, Owner);
		for (int32 I = 0; I < 8; ++I)
		{
			const double A = I * UE_DOUBLE_PI / 4.;
			const double E = FMath::Sin(A), N = FMath::Cos(A);
			const FVector Dir = USimWorldSubsystem::EnuToUnreal({E,N,0.}).GetSafeNormal();
			if (I % 2 == 0 && Owner->GetWorld()->LineTraceTestByChannel(Eye, Eye + Dir * 420., ECC_Visibility, Query))
				Walls += .25f;
			for (const double M : {9., 32.})
			{
				const auto Q = Link.FrameToMap(Enu.x + M * E, Enu.y + M * N);
				const float Weight = M < 10. ? .095f : .045f;
				const auto Surface = Detail ? Detail->SoundSurface(Q.east_m, Q.north_m) :
					USimClutterRing::FSurface{false, Map.WaterAt(Q.east_m, Q.north_m), false};
				if (Surface.bWater) { Shore += Weight; BankDir += Dir * Weight; }
				if (Surface.bCanopy || Map.LandUseWood(Q.east_m, Q.north_m)) { Wood += Weight; TreeDir += Dir * Weight; }
			}
		}
		if (Map.WaterAt(P.east_m, P.north_m)) Shore = 1;
		if (BankDir.SizeSquared() > .002) Water = BankDir.GetSafeNormal();
		if (TreeDir.SizeSquared() > .002) Trees = TreeDir.GetSafeNormal();
	}

	void Update(AActor* Owner, const simcore::MapTerrain* Ground, const FVector& Eye, const FVector& Drift,
		const simcore::SurfaceWeather& Air, const simcore::WeatherSite& Site, double Sun, bool bRoof,
		double Time, double Vertical, bool bSounding)
	{
		if (!bEnabled) return;
		if (Time < NextMix)
		{
			// Keep near emitters centred between acoustic surveys in a moving view.
			const FVector Delta = Eye - LastPlacement;
			if (Delta.SizeSquared() > 25. * 25.)
			{
				for (auto& Bed : Beds)
					if (Bed.Audio && Bed.Audio->IsPlaying()) Bed.Audio->SetWorldLocation(Bed.Audio->GetComponentLocation() + Delta);
				LastPlacement = Eye;
			}
			return;
		}
		LastPlacement = Eye;
		const double Start = FPlatformTime::Seconds();
		NextMix = Time + .095;
		const double Step = LastMix < 0. ? 0. : Time - LastMix;
		const FVector Measured = Step > 0. ? (Eye - LastEye) * (.01 / Step) : FVector::ZeroVector;
		if (Measured.SizeSquared() > 6400.) Velocity = FVector::ZeroVector;
		else Velocity = FMath::Lerp(Velocity, Measured, .42);
		const double Speed = Velocity.Size2D();
		LastEye = Eye;
		LastMix = Time;
		static const auto* FxOn = IConsoleManager::Get().FindConsoleVariable(TEXT("sam3d.fx.Audio"));
		static const auto* FxVolume = IConsoleManager::Get().FindConsoleVariable(TEXT("sam3d.fx.AudioVolume"));
		const float Bus = FxVolume ? FMath::Clamp(FxVolume->GetFloat(), 0.f, 2.f) : 1.f;
		Master = bSounding && (!FxOn || FxOn->GetInt() != 0) ?
			FMath::Clamp(Volume.GetValueOnGameThread() * Bus, 0.f, 2.f) : 0.f;
		if (Time >= NextSurvey || FVector::DistSquared(Eye, SurveyEye) > 1200. * 1200.)
		{
			NextSurvey = Time + .48;
			Survey(Owner, Ground, Eye);
		}
		Cover = bRoof ? 1.f : 0.f;
		const FVector From = Drift.IsNearlyZero() ? FVector::ForwardVector : -Drift.GetSafeNormal();
		const FVector Side(-From.Y, From.X, 0.);
		const FVector Up = FVector::UpVector;
		SiteSound(Owner, Eye, From, Side, Up, Air, Site, Sun, Speed, Vertical, Drift.Size(), Time, Start);
	}

	void SiteSound(AActor* Owner, const FVector& Eye, const FVector& From, const FVector& Side, const FVector& Up,
		const simcore::SurfaceWeather& Air, const simcore::WeatherSite& Site, double Sun, double Speed,
		double Vertical, double Wind, double Time, double Start)
	{
		const PannoniaSound::Site Location{float(Wind * Air.wind_factor), float(Air.rain_mmh * Vertical),
			float(Air.PavementWet()), float(Air.SoilWet()), FMath::Max(Wood, float(Site.shelter)),
			FMath::Max(Shore, float(Site.water * .4)), Cover, Height, float(Air.temperature_c),
			float(Sun), float(Speed), Paved, Walls};
		auto Mix = PannoniaSound::Balance(Location);
		const FVector Travel = Speed > 1. ? Velocity.GetSafeNormal2D() : From;
		const FVector Apparent = (From * (Wind * Air.wind_factor + .1) + Velocity * .5).GetSafeNormal2D();
		const FVector Offset[] = {Apparent * 710. + Up * 130., Side * 510. - From * 175.,
			Trees * 880. + Up * 360., From * 340. - Side * 365. + Up * 215.,
			Side * 305. + From * 80. - Up * 110., Up * 185. + From * 64.,
			Trees * 290. + Up * 74., Water * 1180. - Up * 120., Trees * 1600. + Up * 520.,
			-Side * 1200. - Up * 105., -Travel * 315. - Up * 130.};
		static_assert(UE_ARRAY_COUNT(Offset) == PannoniaSound::Layers);
		int32 Playing = 0, Blocks = 0;
		for (int32 I = 0; I < PannoniaSound::Layers; ++I)
		{
			Mix[I].gain *= Master;
			auto& Bed = Beds[I];
			Bed.Update(Owner, I, Eye + Offset[I], Mix[I], Time, Library);
			if (Bed.Audio && Bed.Audio->IsPlaying()) ++Playing;
			if (Bed.Stream) Blocks += Bed.Stream->Blocks.load();
		}
		for (auto& R : Rolls)
		{
			if (R.StopAt < 0.) continue;
			if (Time >= R.StopAt)
			{
				const int32 Remaining = CastChecked<USoundWaveProcedural>(R.Audio->GetSound())->GetAvailableAudioByteCount();
				UE_LOG(LogSAM3D, Log, TEXT("Weather thunder drain remaining=%d"), Remaining);
				R.Audio->Stop();
				R.StopAt = -1.;
				continue;
			}
			R.Audio->SetVolumeMultiplier(R.Strength * Master * (1.f - .59f * Cover));
			R.Audio->SetLowPassFilterFrequency(Cover > 0 ? 880.f : 12000.f);
		}
		if (Time >= NextLog)
		{
			NextLog = Time + 5.;
			UE_LOG(LogSAM3D, Log, TEXT("Weather mix t=%.2f voices=%d blocks=%d wind=%.2f rain=%.2f roof=%.1f wood=%.2f shore=%.2f pavement=%.1f spray=%.3f cpu=%.3fms"),
				Time, Playing, Blocks, Location.wind, Location.rain, Cover, Wood, Shore, Paved, Mix[PannoniaSound::Spray].gain, (FPlatformTime::Seconds() - Start) * 1000.);
		}
	}

	void Thunder(AActor* Owner, const FVector& Position, const TArray<int16>& Pcm, double Range, double Time)
	{
		if (!bEnabled || Master <= 0.) return;
		FThunder& R = Rolls[Roll];
		Roll ^= 1;
		if (!R.Audio)
		{
			R.Audio = Source(Owner);
			R.Audio->bEnableLowPassFilter = true;
		}
		// Reuse only fully consumed waves. ResetAudio is asynchronous and
		// can reset the queued byte counter after a new buffer is added.
		auto* Wave = Cast<USoundWaveProcedural>(R.Audio->GetSound());
		const bool bInterrupted = R.Audio->IsPlaying();
		R.Audio->Stop();
		if (!Wave || bInterrupted || Wave->GetAvailableAudioByteCount() != 0)
		{
			Wave = NewObject<USoundWaveProcedural>(R.Audio);
			Wave->SetSampleRate(simcore::storm::sample_rate);
			Wave->NumChannels = 1;
			Wave->bLooping = false;
			R.Audio->SetSound(Wave);
		}
		Wave->Duration = float(Pcm.Num()) / PannoniaSound::Rate;
		Wave->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * sizeof(int16));
		R.Audio->SetWorldLocation(Position);
		R.Strength = float(.76 / (1. + Range / 4000.));
		R.Audio->SetVolumeMultiplier(R.Strength * Master * (1.f - .59f * Cover));
		R.Audio->SetLowPassFilterFrequency(Cover > 0 ? 880.f : 12000.f);
		R.Audio->Play();
		R.StopAt = Time + Wave->Duration + .2;
	}
};
} // namespace SimWeatherMix
