#pragma once

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/HUD.h"

// Draw on the departing HUD's last frame. No timer, travel delay or persistent
// widget: a failed/cancelled request stops drawing as soon as Unreal clears it.
namespace SimTravelCard
{
	inline void DrawStatus(AHUD& Hud, UCanvas* Surface, const TCHAR* Label)
	{
		UFont* Font = GEngine->GetMediumFont();
		const float W = Surface->ClipX;
		const float H = Surface->ClipY;
		Hud.DrawRect(FLinearColor(0.012f, 0.016f, 0.012f, 1.0f), 0.0f, 0.0f, W, H);
		auto Center = [&](const FString& Text, float RowY, float Size, FLinearColor Color)
		{
			float Tw = 0.0f;
			float Th = 0.0f;
			Hud.GetTextSize(Text, Tw, Th, Font);
			const float Scale = FMath::Min(Size, 0.9f * W / FMath::Max(1.0f, Tw));
			Hud.DrawText(Text, Color, (W - Tw * Scale) * 0.5f, RowY - Th * Scale * 0.5f, Font, Scale);
		};
		const FLinearColor Accent(1.0f, 0.78f, 0.35f);
		const float Gap = FMath::Min(48.0f, H * 0.09f);
		Center(TEXT("SAM3D"), H * 0.5f - Gap, 1.25f, Accent);
		Hud.DrawRect(Accent, W * 0.45f, H * 0.5f - 1.0f, W * 0.1f, 2.0f);
		Center(Label, H * 0.5f + Gap, 1.6f, FLinearColor(0.93f, 0.92f, 0.86f));
	}

	inline bool DrawPending(AHUD& Hud, UCanvas* Surface)
	{
		if (!Surface || !GEngine || !Hud.GetWorld())
		{
			return false;
		}
		const FWorldContext* Context = GEngine->GetWorldContextFromWorld(Hud.GetWorld());
		if (!Context || Context->TravelURL.IsEmpty())
		{
			return false;
		}
		const FString& Destination = Context->TravelURL;
		const TCHAR* Label = nullptr;
		if (Destination.Contains(TEXT("?SimMenu")))
		{
			Label = TEXT("Returning to the main menu");
		}
		else if (Destination.Contains(TEXT("?SimWar=continue")))
		{
			Label = TEXT("Restoring your campaign");
		}
		else if (Destination.Contains(TEXT("?SimWar=new:")))
		{
			Label = TEXT("Preparing your campaign");
		}
		else if (Destination.Contains(TEXT("?SimTutorial=")))
		{
			Label = TEXT("Preparing your lesson");
		}
		else if (Destination.Contains(TEXT("?SimMission=")))
		{
			Label = TEXT("Preparing your mission");
		}
		else
		{
			return false;
		}

		DrawStatus(Hud, Surface, Label);
		return true;
	}
}
