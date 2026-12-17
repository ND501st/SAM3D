#pragma once

#include "CoreMinimal.h"
#include "Misc/Crc.h"

/** Cosmetic round-robin picker for grouped display instances. Presentation only. */
struct FSimVisualCycle
{
	/** Next index in [0, Count) for this group, or INDEX_NONE without advancing. */
	int32 Pick(const FString& GroupId, int32 Count)
	{
		if (GroupId.IsEmpty() || Count <= 0)
		{
			return INDEX_NONE;
		}
		int32& Next = NextByGroup.FindOrAdd(GroupId, 0);
		const int32 Index = (Next >= 0) ? (Next % Count) : 0;
		Next = (Index + 1) % Count;
		return Index;
	}

	void Reset()
	{
		NextByGroup.Reset();
	}

private:
	/** Match scenario ids with exact spelling, as the source feed does. */
	struct FCaseSensitiveKeyFuncs : BaseKeyFuncs<TPair<FString, int32>, FString, false>
	{
		static const FString& GetSetKey(const TPair<FString, int32>& Element) { return Element.Key; }
		static bool Matches(const FString& A, const FString& B) { return A.Equals(B, ESearchCase::CaseSensitive); }
		static uint32 GetKeyHash(const FString& Key) { return FCrc::StrCrc32(*Key); }
	};

	TMap<FString, int32, FDefaultSetAllocator, FCaseSensitiveKeyFuncs> NextByGroup;
};
