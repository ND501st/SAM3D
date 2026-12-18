#pragma once
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

// Missions inherit the viewport from the menu level. Return continuous relative
// input explicitly on possession and whenever a map releases its cursor.
namespace SimPlayerMouse
{
	inline void Resume(APlayerController* Pc)
	{
		if (!Pc || !Pc->IsLocalController()) return;
		Pc->SetShowMouseCursor(false);
		FInputModeGameOnly Mode;
		Mode.SetConsumeCaptureMouseDown(false);
		Pc->SetInputMode(Mode);
	}
#if WITH_DEV_AUTOMATION_TESTS
	inline void Nudge(APlayerController* Pc)
	{
		Pc->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX,IE_Axis,34.f,1));
	}
	inline bool Captured(APlayerController* Pc)
	{
		const auto* Viewport = Pc->GetWorld()->GetGameViewport();
		return !Pc->bShowMouseCursor && !Pc->IsInputKeyDown(EKeys::RightMouseButton) &&
			Viewport && Viewport->GetMouseCaptureMode()==EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown;
	}
#endif
}
