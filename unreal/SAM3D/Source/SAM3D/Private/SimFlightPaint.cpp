#include "SimEditorScripting.h"
#include "UObject/Package.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace SimFlightPaint
{
	// Period paint families. RGB swatches are art approximations, not colour standards.
	struct FFinish
	{
		int32 Pattern;
		uint32 Light, Dark, Accent, Belly;
	};
	static constexpr FFinish Forest{1,0x73744d,0x434e38,0x997655,0xa1b9c1};
	static constexpr FFinish Meadow{1,0x898453,0x475740,0xa38a63,0x90afb9};
	static constexpr FFinish Hind{1,0x999d7d,0x5e7055,0x8e9174,0x9eb5b9};
	static constexpr FFinish Silver{2,0x9caab0,0xaab3b4,0xaab3b4,0x98aaaf};
	static constexpr FFinish Fencer{4,0x8999a3,0x8999a3,0x8999a3,0xc3c9c8};
	static constexpr FFinish Transport{4,0xc6c9c4,0x87969f,0xc6c9c4,0x8999a2};
	static constexpr FFinish Olive{2,0x565b43,0x4d543c,0x4d543c,0x565b43};
	static constexpr FFinish Draken{1,0x4d5b40,0x303f4c,0x49563d,0x959f9e};
	static constexpr FFinish European{0,0x606447,0x384c3b,0x424952,0x424952};
	static constexpr FFinish Sea{5,0x65704d,0x374e3e,0x9e805c,0x262a30};
	static constexpr FFinish Ghost{6,0x9faab0,0x84949f,0x84949f,0x9faab0};
	static constexpr FFinish Falcon{3,0x989fa5,0x565f69,0x565f69,0xadb4b8};
	static constexpr FFinish Raven{4,0x868e9b,0x868e9b,0x868e9b,0xb2b9bf};
	static constexpr FFinish Wrap{6,0x505a47,0x525964,0x505a47,0x525964};
	static constexpr FFinish Rebel{1,0x756b4b,0x495038,0x8c7758,0x949d94};

	// Model ID rather than mesh ID distinguishes Pannonia, the Pact, NATO, Noric and Rava.
	// Badge and wing are planar centre/radius triples in local metres. No wing stamp on rotorcraft.
	struct FScheme
	{
		FName Id;
		FFinish Finish;
		int32 Mark;
		FVector Badge, Wing;
		double Split = 0., Nose = .91;
	};
	static const FScheme Schemes[] = {
		{TEXT("mig21"),Silver,1,{-3.65,0,.39},{-2.1,2.48,.56}},
		{TEXT("mig21mf"),Forest,1,{-3.65,0,.39},{-2.1,2.48,.56}},
		{TEXT("mig21bis"),Meadow,1,{-3.65,0,.39},{-2.1,2.48,.56}},
		{TEXT("mig23ml"),Forest,1,{-4.5,-.07,.38},{-4.7,2.63,.52}},
		{TEXT("su22m3"),Meadow,1,{-4.6,-.06,.45},{-4.3,3.5,.62}},
		{TEXT("mi24d"),Meadow,1,{-3,-.1,.38},{0,0,0},0,1.2},
		{TEXT("mi8"),Forest,1,{-1.1,.02,.32},{0,0,0},0,1.2},
		{TEXT("mi2"),Hind,1,{-1,-.08,.22},{0,0,0},0,1.2},
		{TEXT("an2"),Forest,1,{-1.5,0,.57},{1.72,6.33,.57},0,1.2},
		{TEXT("an26"),Silver,1,{-3.7,.04,.75},{1.28,10.36,.62}},
		{TEXT("l39"),Meadow,1,{-3.2,.07,.35},{-.7,3.47,.45}},
		{TEXT("mig23ml_wp"),Forest,2,{-4.5,-.07,.46},{-4.7,2.63,.65}},
		{TEXT("mig23mld"),Meadow,2,{-4.5,-.07,.46},{-4.7,2.63,.65}},
		{TEXT("mig27"),Forest,2,{-4.2,-.05,.52},{-2.1,4.93,.65}},
		{TEXT("mig25rb"),Silver,2,{-7.6,1.6,.76},{-5.1,4.6,.88}},
		{TEXT("mig25bm"),Silver,2,{-7.6,1.6,.76},{-5.1,4.6,.88}},
		{TEXT("su24"),Fencer,2,{-6,.07,.62},{-3.65,5.68,.63},-.014},
		{TEXT("su25"),Forest,2,{3,-.28,.4},{-1.46,5.07,.63}},
		{TEXT("su17m3"),Forest,2,{-4.6,-.08,.51},{-4.3,3.5,.67}},
		{TEXT("yak28pp"),Silver,2,{-5.6,0,.51},{-3.4,4.08,.63}},
		{TEXT("mi24"),Hind,2,{-3,-.1,.47},{0,0,0},0,1.2},
		{TEXT("il20"),Transport,2,{-7.6,.72,.97},{1.13,13.1,1},.053},
		{TEXT("a50"),Silver,2,{-10,-1,1.22},{-1.2,17.57,1.16}},
		{TEXT("f4e"),Sea,3,{4.65,-.05,.32},{-3.16,4.12,.49},-.065,.78},
		{TEXT("f4g"),European,3,{4.65,-.05,.32},{-3.16,4.12,.49},0,.78},
		{TEXT("rf4c"),European,3,{4.65,-.05,.32},{-3.16,4.12,.49},0,.78},
		{TEXT("f16a"),Falcon,3,{3.6,.21,.26},{-2.51,3.21,.38},0,.76},
		{TEXT("f111f"),Sea,3,{5.9,-.23,.32},{-3.12,6.6,.4},-.036,.77},
		{TEXT("ef111a"),Raven,3,{5.9,-.23,.32},{-3.12,6.6,.4},.024,.77},
		{TEXT("tornado_ids"),Wrap,4,{4.4,-.31,.32},{-1.84,4.81,.47},0,.76},
		{TEXT("a10a"),European,3,{3.5,.59,.34},{-.48,6.19,.49},0,1.2},
		{TEXT("f15c"),Ghost,3,{5,-.06,.31},{-3.73,4.64,.51},0,.77},
		{TEXT("ah1s"),Olive,3,{-.64,-.44,.22},{0,0,0},0,1.2},
		{TEXT("e3a"),Silver,3,{-12,-1.88,.81},{-5.24,15.63,.99}},
		{TEXT("kc135"),Silver,3,{-11,-.05,.83},{-2.86,15.54,1}},
		{TEXT("rc135"),Transport,3,{-11,-.05,.83},{-2.86,15.54,1},.01},
		{TEXT("draken_gun"),Draken,5,{3.2,-.07,.36},{-4.2,3.31,.55},0,.78},
		{TEXT("ab212"),Olive,5,{-.5,-.34,.31},{0,0,0},0,1.2},
		{TEXT("alouette3"),Olive,5,{1.96,-.63,.32},{0,0,0},0,1.2},
		{TEXT("an2_bomber"),Rebel,6,{-1.5,0,.54},{1.72,6.33,.52},0,1.2},
		{TEXT("mi8_doorgun"),Rebel,6,{-1.1,.02,.31},{0,0,0},0,1.2}
	};

	FLinearColor RGB(uint32 C)
	{
		return FLinearColor::FromSRGBColor(FColor(C>>16, (C>>8)&255, C&255));
	}
}

int32 USimEditorScripting::ApplyFlightPaint(UStaticMeshComponent* Component, const FString& ModelId)
{
	using namespace SimFlightPaint;
	if (!Component || !Component->GetStaticMesh()) return 0;
	const FName Id(*ModelId);
	const FScheme* S = nullptr;
	for (const auto& Candidate : Schemes) if (Candidate.Id==Id) { S=&Candidate; break; }
	if (!S) return 0;
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/SAM3D/Vehicles/M_FlightPaint.M_FlightPaint"));
	if (!Paint) return 0;
	// Non-owning cache. Slots that share an atlas and a scheme share a single dynamic instance.
	static TMap<TPair<FName,FName>,TWeakObjectPtr<UMaterialInstanceDynamic>> Cache;
	int32 Count = 0;
	for (int32 I=0; I<Component->GetNumMaterials(); ++I)
	{
		UMaterialInterface* Original = Component->GetStaticMesh()->GetMaterial(I);
		if (!Original || Original->GetBlendMode()!=BLEND_Opaque) continue;
		UTexture* Base = nullptr;
		Original->GetTextureParameterValue(FMaterialParameterInfo(TEXT("BaseColorTexture")),Base);
		auto& Handle = Cache.FindOrAdd(TPair<FName,FName>(Id,Base ? Base->GetOutermost()->GetFName() : NAME_None));
		auto* Mid = Handle.Get();
		if (!Mid)
		{
			Mid = UMaterialInstanceDynamic::Create(Paint,GetTransientPackage());
			if (!Mid) continue;
			if (Base) Mid->SetTextureParameterValue(TEXT("Original"),Base);
			Mid->SetVectorParameterValue(TEXT("LightTint"),RGB(S->Finish.Light));
			Mid->SetVectorParameterValue(TEXT("DarkTint"),RGB(S->Finish.Dark));
			Mid->SetVectorParameterValue(TEXT("Accent"),RGB(S->Finish.Accent));
			Mid->SetVectorParameterValue(TEXT("Belly"),RGB(S->Finish.Belly));
			const double Half = Component->GetStaticMesh()->GetBoundingBox().GetExtent().X*.01;
			Mid->SetVectorParameterValue(TEXT("Profile"),FLinearColor(S->Finish.Pattern,S->Mark,Half));
			Mid->SetVectorParameterValue(TEXT("Badge"),FLinearColor(S->Badge));
			Mid->SetVectorParameterValue(TEXT("Wing"),FLinearColor(S->Wing));
			Mid->SetVectorParameterValue(TEXT("Detail"),FLinearColor(S->Split,S->Nose,0));
			Handle = Mid;
		}
		Component->SetMaterial(I,Mid);
		++Count;
	}
	return Count;
}
