#pragma once

#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "SAM3D.h"
#include "SimCoreIncludes.h"

// Only the two recording subsystems need the concrete offline writer.
THIRD_PARTY_INCLUDES_START
#include "simcore/review.hpp"
THIRD_PARTY_INCLUDES_END

inline std::shared_ptr<simcore::review::Recorder> OpenSimReview(const char* Mode)
{
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Reviews")));
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString File = FPaths::Combine(Dir, FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S-")) +
		FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8) + TEXT(".samlog"));
#if PLATFORM_WINDOWS
	const std::filesystem::path NativeFile(*File);
#else
	const std::filesystem::path NativeFile(TCHAR_TO_UTF8(*File));
#endif
	auto ReviewRecorder = std::make_shared<simcore::review::Recorder>(NativeFile, Mode);
	if (!ReviewRecorder->Good())
	{
		UE_LOG(LogSAM3D, Warning, TEXT("Review file unavailable: %s"), *File);
		return {};
	}
	UE_LOG(LogSAM3D, Log, TEXT("Review recording: %s"), *File);
	return ReviewRecorder;
}
