#include "SimBasicModels.h"
#include "SimEditorScripting.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SAM3D.h"
#include "SimAirCampaignSubsystem.h"
#include "SimMapAssets.h"
#include "SimPannonia.h"
#include "SimFleetBody.h"
#include "GameFramework/Actor.h"
#include "SimMunitionModels.h"
#include "UObject/Package.h"

namespace
{
	TUniquePtr<simcore::scenery::ModelLibrary> GLibrary;
	bool bTriedLibrary = false;
	TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> GColours;
	TObjectPtr<UStaticMesh> GBasicShapes[4] = {nullptr, nullptr, nullptr, nullptr};
}

const simcore::scenery::ModelLibrary* FSimBasicModels::Library()
{
	if (!bTriedLibrary)
	{
		bTriedLibrary = true;
		TUniquePtr<simcore::scenery::ModelLibrary> Lib = MakeUnique<simcore::scenery::ModelLibrary>();
		const FString Path = FPaths::Combine(USimAirCampaignSubsystem::DataDirectory(), TEXT("scenery/basic_models.json"));
		std::string Error;
		if (simcore::scenery::LoadModelLibrary(std::string(TCHAR_TO_UTF8(*Path)), *Lib, &Error))
		{
			GLibrary = MoveTemp(Lib);
			UE_LOG(LogSAM3D, Log, TEXT("Basic models: %d loaded from %s"), static_cast<int32>(GLibrary->models.size()), *Path);
		}
		else
		{
			UE_LOG(LogSAM3D, Warning, TEXT("Basic models don't load (%s): placeholders stay cones and boxes"), UTF8_TO_TCHAR(Error.c_str()));
		}
	}
	return GLibrary.Get();
}

UStaticMesh* FSimBasicModels::ShapeMesh(simcore::scenery::Shape Shape)
{
	const int32 I = static_cast<int32>(Shape);
	if (GBasicShapes[I] == nullptr)
	{
		const TCHAR* Paths[] = {TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),
			TEXT("/Engine/BasicShapes/Cone.Cone"), TEXT("/Engine/BasicShapes/Sphere.Sphere")};
		GBasicShapes[I] = LoadObject<UStaticMesh>(nullptr, Paths[I]);
		if (GBasicShapes[I] != nullptr)
		{
			GBasicShapes[I]->AddToRoot();
		}
	}
	return GBasicShapes[I];
}

UMaterialInterface* FSimBasicModels::ColourMaterial(const FLinearColor& Colour)
{
	return ColourMaterial(TEXT("#") + Colour.ToFColorSRGB().ToHex().Left(6));
}

UMaterialInterface* FSimBasicModels::ColourMaterial(const FString& Hex)
{
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = GColours.Find(Hex))
	{
		return Found->Get();
	}
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Base == nullptr)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
	const FColor C = FColor::FromHex(Hex);
	Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(C));
	Mid->AddToRoot();
	GColours.Add(Hex, Mid);
	return Mid;
}

FTransform FSimBasicModels::PartTransform(const simcore::scenery::Part& Part, const UStaticMesh* Mesh)
{
	using simcore::scenery::Shape;
	// Cylinders and cones run along their local Z: turn Z onto the part's axis first.
	FQuat Axis = FQuat::Identity;
	if (Part.shape == Shape::Cylinder || Part.shape == Shape::Cone)
	{
		if (Part.axis == 'x')
		{
			Axis = FQuat::FindBetweenNormals(FVector::UpVector, FVector::ForwardVector);
		}
		else if (Part.axis == 'y')
		{
			Axis = FQuat::FindBetweenNormals(FVector::UpVector, FVector::RightVector);
		}
	}
	const FQuat Tilt = FRotator(Part.pitch_deg, Part.yaw_deg, Part.roll_deg).Quaternion();
	const FQuat Rotation = Tilt * Axis;
	// The basic shapes are 1 m across: the scale is the size in metres (a cylinder's or cone's Z its length).
	const FVector Scale(Part.size.x, Part.size.y, Part.size.z);
	// Centre the shape on the part's centre whatever the mesh's pivot.
	const FVector MeshCentre = Mesh != nullptr ? Mesh->GetBounds().Origin : FVector::ZeroVector;
	const FVector At(Part.at.x * 100.0, Part.at.y * 100.0, Part.at.z * 100.0);
	const FVector Location = At - Rotation.RotateVector(MeshCentre * Scale);
	return FTransform(Rotation, Location, Scale);
}

UStaticMesh* FSimBasicModels::MunitionMesh(const FString& ModelId)
{
	const simcore::scenery::MunitionLibrary* Munitions = FSimMunitionModels::Library();
	if (Munitions == nullptr || ModelId.IsEmpty())
	{
		return nullptr;
	}
	const std::string Id(TCHAR_TO_UTF8(*ModelId));
	const simcore::scenery::ModelLibrary* Lib = Library();
	if (Lib != nullptr && Lib->Find(Id) != nullptr && Munitions->models.find(Id) == Munitions->models.end())
	{
		// A basic model the munitions library doesn't name as a munition's: an aircraft, a vehicle, equipment (the
		// Strela-2 in a man's hands): drawn as it always was.
		return nullptr;
	}
	return FSimMunitionModels::Mesh(ModelId);
}

int32 FSimBasicModels::Build(const FString& ModelId, USceneComponent* Parent, TArray<UStaticMeshComponent*>* OutParts,
	const FLinearColor* Override)
{
	if (Parent == nullptr)
	{
		return 0;
	}
	AActor* Owner = Parent->GetOwner();
	// A munition (our missiles, the ARMs, the cruise missiles): one component with its mesh built from its shape
	// (FSimMunitionModels, docs/fx/README.md 4.3), at its real size, casting no shadow.
	if (UStaticMesh* Munition = MunitionMesh(ModelId))
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner != nullptr ? static_cast<UObject*>(Owner) : static_cast<UObject*>(Parent));
		C->SetStaticMesh(Munition);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCastShadow(false);
		C->SetupAttachment(Parent);
		if (Override != nullptr)
		{
			if (UMaterialInterface* Mat = ColourMaterial(*Override))
			{
				C->SetMaterial(0, Mat);
			}
		}
		C->RegisterComponent();
		if (OutParts != nullptr)
		{
			OutParts->Add(C);
		}
		return 1;
	}
	// A model the register draws whole by a real asset (an aircraft from Sketchfab, docs/scenery/ASSETS.md), if it is on
	// this machine: one component, its fix into the model's frame; else its basic shapes below.
	FTransform Fix;
	if (UStaticMesh* Real = FSimMapAssets::ModelMesh(ModelId, Fix))
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner != nullptr ? static_cast<UObject*>(Owner) : static_cast<UObject*>(Parent));
		C->SetStaticMesh(Real);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCastShadow(true);
		C->SetupAttachment(Parent);
		C->SetRelativeTransform(Fix);
		if (!Override)
		{
			USimEditorScripting::ApplyFlightPaint(C, ModelId);
		}
		if (Override != nullptr)
		{
			if (UMaterialInterface* Mat = ColourMaterial(*Override))
			{
				for (int32 I = 0; I < FMath::Max(1, Real->GetStaticMaterials().Num()); ++I)
				{
					C->SetMaterial(I, Mat);
				}
			}
		}
		C->RegisterComponent();
		if (OutParts != nullptr)
		{
			OutParts->Add(C);
		}
		return 1;
	}
	const simcore::scenery::ModelLibrary* Lib = Library();
	if (Lib == nullptr)
	{
		return 0;
	}
	const simcore::scenery::ModelDef* Model = Lib->Find(std::string(TCHAR_TO_UTF8(*ModelId)));
	if (Model == nullptr)
	{
		return 0;
	}
	// Generated ground art uses the same three-LOD format as the scenery library.
	// Require the complete set before replacing any of the fallback components.
	const FString FleetKey = TEXT("fleet_") + ModelId;
	const FString FleetFile = FPaths::ProjectDir() / TEXT("../../build/placement/runtime") / (FleetKey + TEXT(".mesh"));
	if (!FParse::Param(FCommandLine::Get(), TEXT("SimPannoniaLegacy")) && FPaths::FileExists(FleetFile))
	{
		UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Fleet/M_FieldFinish.M_FieldFinish"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Paint) Paint = FSimMapAssets::Material();
		// Keep static placements batched. Live vehicle roots receive signed distance playback.
		const bool bReview = FParse::Param(FCommandLine::Get(), TEXT("FleetMotionReview")) &&
			FParse::Param(FCommandLine::Get(), TEXT("FleetReview"));
		const bool bStudio = FParse::Param(FCommandLine::Get(), TEXT("FleetStudioReview")) && Parent->ComponentHasTag(TEXT("StudioDisplay"));
		if (!Override && Owner && (bReview || bStudio || Parent == Owner->GetRootComponent() || ModelId==TEXT("pu12m") || Parent->ComponentHasTag(TEXT("PlayerExterior"))))
		{
			const int32 Count = USimFleetBody::Attach(FleetKey, Parent, Paint, OutParts, Model->antenna_rpm * 6., bReview || bStudio);
			if (Count) return Count;
		}
		UStaticMesh* Body = SimPannonia::MeshFor(FleetKey, Paint);
		const bool bMoving = Model->antenna_rpm > 0.0;
		UStaticMesh* Top = bMoving ? SimPannonia::MeshFor(FleetKey + TEXT("_turn"), Paint) : nullptr;
		if (Body && (!bMoving || Top))
		{
			for (UStaticMesh* Piece : {Body, Top})
			{
				if (!Piece) continue;
				auto* Part = NewObject<UStaticMeshComponent>(Owner ? static_cast<UObject*>(Owner) : Parent);
				Part->SetStaticMesh(Piece);
				Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Part->SetGenerateOverlapEvents(false);
				Part->SetupAttachment(Parent);
				if (Override) Part->SetMaterial(0, ColourMaterial(*Override));
				Part->RegisterComponent();
				if (OutParts) OutParts->Add(Part);
				if (Piece == Top && Owner && !Override)
				{
					auto* Motion = NewObject<URotatingMovementComponent>(Owner);
					Motion->RotationRate = FRotator(0., Model->antenna_rpm * 6., 0.);
					Motion->SetUpdatedComponent(Part);
					Motion->RegisterComponent();
				}
			}
			return Top ? 2 : 1;
		}
	}
	int32 Built = 0;
	for (const simcore::scenery::Part& Part : Model->parts)
	{
		UStaticMesh* Mesh = ShapeMesh(Part.shape);
		if (Mesh == nullptr)
		{
			continue;
		}
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner != nullptr ? static_cast<UObject*>(Owner) : static_cast<UObject*>(Parent));
		C->SetStaticMesh(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(true);
		C->SetupAttachment(Parent);
		C->SetRelativeTransform(PartTransform(Part, Mesh));
		if (Part.turns && Model->antenna_rpm > 0.0 && Owner != nullptr)
		{
			// A search radar's antenna turns round the vertical through its centre at the model's turns a minute (6 degrees
			// a second for each): a rotating movement on the part, about the part's centre whatever the mesh's pivot. The
			// owner removes it with the part (RemoveTurningAntennas).
			C->SetMobility(EComponentMobility::Movable);
			URotatingMovementComponent* Turn = NewObject<URotatingMovementComponent>(Owner);
			Turn->RotationRate = FRotator(0.0, Model->antenna_rpm * 6.0, 0.0);
			Turn->bRotationInLocalSpace = false;
			Turn->PivotTranslation = (Mesh->GetBounds().Origin * FVector(Part.size.x, Part.size.y, Part.size.z));
			Turn->SetUpdatedComponent(C);
			Turn->RegisterComponent();
		}
		UMaterialInterface* Mat = Override != nullptr ? ColourMaterial(*Override) : ColourMaterial(UTF8_TO_TCHAR(Part.colour.c_str()));
		if (Mat != nullptr)
		{
			C->SetMaterial(0, Mat);
		}
		C->RegisterComponent();
		if (OutParts != nullptr)
		{
			OutParts->Add(C);
		}
		++Built;
	}
	return Built;
}

void FSimBasicModels::RemoveTurningAntennas(AActor* Owner)
{
	if (Owner == nullptr)
	{
		return;
	}
	TArray<URotatingMovementComponent*> Turns;
	Owner->GetComponents(Turns);
	for (URotatingMovementComponent* T : Turns)
	{
		if (T != nullptr)
		{
			T->DestroyComponent();
		}
	}
}
