#include "SimCabinComponent.h"

#include "Components/PointLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SAM3D.h"
#include "SimCabinDisplayComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	std::string ToStd(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
	FString ToF(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }

	// Layout body frame (x right, y forward, z up, m) -> this component (X forward, Y right, Z up, cm).
	FVector BodyPoint(const simcore::Vec3& V) { return FVector(V.y, V.x, V.z) * 100.0; }
	FVector BodyDir(const simcore::Vec3& V) { return FVector(V.y, V.x, V.z); }

	const FLinearColor PanelColor(0.03f, 0.03f, 0.03f);  // the dark rack behind the blocks
	const FLinearColor PlateColor(0.55f, 0.54f, 0.47f);  // the blocks' cream front plates
	constexpr double PlateDepthCm = 1.0;                  // blocks stand this far proud of the rack
	const FLinearColor CabinPaint(0.15f, 0.2f, 0.18f);   // the compartment's grey-green paint
	const FLinearColor FloorColor(0.04f, 0.04f, 0.04f);
	const FLinearColor GlassColor(0.01f, 0.012f, 0.015f);
	const FName CabinLightTag(TEXT("SAM3DCabinLight"));
	const FLinearColor MetalColor(0.25f, 0.25f, 0.27f);
	const FLinearColor DarkColor(0.02f, 0.02f, 0.02f);
	const FLinearColor ChromeColor(0.7f, 0.7f, 0.72f);
	const FLinearColor CoverColor(0.5f, 0.49f, 0.43f);   // guards: painted metal like the plates (samsim_panels)
	// A legend lamp's letters when dark (white glass, unlit) and the smoked glass round them. Both are drawn in the unlit
	// screen material, where 1.0 shows white in the cabin: at 0.45 the letters read light grey on the dark glass, as on
	// tools/blender/sl2m_check.py's renders (SAM Simulator's AK photo); the glass about as dark as the lit bezel round it.
	const FLinearColor LegendUnlit(0.45f, 0.45f, 0.43f);
	const FLinearColor LegendGlass(0.08f, 0.08f, 0.08f);
	// An unlit lamp's coloured glass: the share of its lit colour it shows (the screen material does not take the cabin's
	// light). At 0.2 a dark lens reads as red, green or amber glass, as on sl2m_check.py's renders, and well apart from lit.
	constexpr float UnlitGlass = 0.2f;
	const FLinearColor RedDotColor(0.75f, 0.0f, 0.0f);
	const FLinearColor BrassColor(0.6f, 0.45f, 0.1f);
	const FLinearColor HighlightColor(1.0f, 0.85f, 0.2f);

	// A look colour name (simcore::CabinLook) as a linear colour for the basic-shape material.
	// A turned control (a potentiometer: SŁ-2M's ВЕРТ. СМЕЩ., ЯРКОСТЬ, a slotted trim) drawn as its knob, not as a hand
	// wheel with a crank: the part the look names, turned with the control's value.
	const TCHAR* KnobPart(simcore::CabinLookKind Kind)
	{
		switch (Kind)
		{
		case simcore::CabinLookKind::Knob: return TEXT("SM_Knob");
		case simcore::CabinLookKind::PointerKnob: return TEXT("SM_KnobPointer");
		case simcore::CabinLookKind::BarKnob: return TEXT("SM_KnobBar");
		case simcore::CabinLookKind::Lever: return TEXT("SM_KnobBar");
		case simcore::CabinLookKind::Trim: return TEXT("SM_Trim");
		default: return nullptr;
		}
	}

	FLinearColor LookColor(const std::string& Name, const FLinearColor& Fallback)
	{
		if (Name == "black") return FLinearColor(0.015f, 0.015f, 0.015f);
		if (Name == "white") return FLinearColor(0.62f, 0.6f, 0.52f);
		if (Name == "grey") return FLinearColor(0.22f, 0.22f, 0.21f);
		if (Name == "chrome") return FLinearColor(0.6f, 0.6f, 0.62f);
		// ЗАПРЕТ ПУСКА's polished lock barrel (the project owner's reading of SAM Simulator's AK photo: brighter than chrome)
		if (Name == "silver") return FLinearColor(0.82f, 0.82f, 0.84f);
		// the SŁ-2M's signal lamps' caps: a dark, almost black metal (the project owner's reading of SAM's AK photo),
		// and the thin rubber washer under them
		if (Name == "gunmetal") return FLinearColor(0.1f, 0.1f, 0.105f);
		if (Name == "rubber") return FLinearColor(0.02f, 0.02f, 0.02f);
		if (Name == "brass") return FLinearColor(0.55f, 0.38f, 0.1f);
		if (Name == "red") return FLinearColor(0.45f, 0.02f, 0.01f);
		if (Name == "green") return FLinearColor(0.02f, 0.35f, 0.04f);
		if (Name == "amber") return FLinearColor(0.6f, 0.28f, 0.02f);
		if (Name == "yellow") return FLinearColor(0.65f, 0.48f, 0.12f);
		if (Name == "orange") return FLinearColor(0.5f, 0.14f, 0.03f);
		// the PU-12M's equipment paints (rwd_mb3's colour photographs): the ASPD-U's and the power blocks' blue-grey, the
		// IT-45's, the ДХ's and the IT-2M's light grey, the ДХ's ivory keys
		if (Name == "bluegrey") return FLinearColor(0.16f, 0.2f, 0.24f);
		if (Name == "lightgrey") return FLinearColor(0.36f, 0.37f, 0.38f);
		if (Name == "ivory") return FLinearColor(0.7f, 0.66f, 0.52f);
		// a blue lamp lens (the cab dash's differential-lock lamp, the book's cab photographs)
		if (Name == "blue") return FLinearColor(0.03f, 0.08f, 0.4f);
		// SŁ-2M on SAM Simulator's AK photo: the hand wheels and hoods in the plates' own cream, the test jacks' copper-red
		if (Name == "cream") return FLinearColor(0.55f, 0.54f, 0.47f);
		if (Name == "copper") return FLinearColor(0.3f, 0.07f, 0.035f);
		// every screw in the Osa (the 0096 cabinet's and the panels' Metal_Steel) and the locks' matt nickel barrels
		if (Name == "steel") return FLinearColor(0.42f, 0.42f, 0.43f);
		// the screws: a muted steely brass (SAM Simulator's AK photo, sRGB 124/108/83 at its median, at half its chroma)
		if (Name == "screw") return FLinearColor(0.40f, 0.36f, 0.28f);
		if (Name == "nickel") return FLinearColor(0.5f, 0.5f, 0.49f);
		// СМЕНА ЛИТ.'s locking bar and its hinge: matt satin metal, greyer than the plates (SAM Simulator's AK photo)
		if (Name == "satin") return FLinearColor(0.45f, 0.42f, 0.35f);
		return Fallback;
	}

	// How shiny a part is, from the colour it is built with: chrome and brass are polished metal, the plates satin
	// paint, the rack matt, anything else glossy bakelite or enamel. (Roughness, Metallic.)
	FVector2D FinishFor(const FLinearColor& C)
	{
		if (C.Equals(ChromeColor) || C.Equals(LookColor("chrome", FLinearColor::Black))) return FVector2D(0.22, 1.0);
		if (C.Equals(BrassColor) || C.Equals(LookColor("brass", FLinearColor::Black))) return FVector2D(0.35, 1.0);
		if (C.Equals(LookColor("silver", FLinearColor::Black))) return FVector2D(0.16, 1.0);
		if (C.Equals(LookColor("gunmetal", FLinearColor::Black))) return FVector2D(0.3, 1.0);
		if (C.Equals(LookColor("rubber", FLinearColor::Black))) return FVector2D(0.9, 0.0);
		if (C.Equals(LookColor("copper", FLinearColor::Black))) return FVector2D(0.35, 1.0);
		if (C.Equals(LookColor("steel", FLinearColor::Black))) return FVector2D(0.45, 1.0);
		if (C.Equals(LookColor("screw", FLinearColor::Black))) return FVector2D(0.4, 1.0);
		if (C.Equals(LookColor("nickel", FLinearColor::Black))) return FVector2D(0.4, 1.0);
		if (C.Equals(LookColor("satin", FLinearColor::Black))) return FVector2D(0.6, 0.3);
		if (C.Equals(MetalColor)) return FVector2D(0.4, 0.8);
		if (C.Equals(PlateColor)) return FVector2D(0.55, 0.0);
		if (C.Equals(PanelColor)) return FVector2D(0.85, 0.0);
		if (C.Equals(CabinPaint)) return FVector2D(0.65, 0.0);
		if (C.Equals(FloorColor)) return FVector2D(0.9, 0.0);
		if (C.Equals(GlassColor)) return FVector2D(0.05, 0.0);
		return FVector2D(0.28, 0.0);
	}

	FLinearColor LampColor(const std::string& Name)
	{
		if (Name == "green") return FLinearColor(0.1f, 1.0f, 0.1f);
		if (Name == "red") return FLinearColor(1.0f, 0.05f, 0.02f);
		if (Name == "amber") return FLinearColor(1.0f, 0.55f, 0.0f);
		return FLinearColor(1.0f, 1.0f, 0.9f);
	}

	// A hinge's pivot (USimCabinComponent::BuildHinges): parts hung from it are still placed in the cabin's frame.
	const FName HingePivotTag(TEXT("SimHingePivot"));

	void Place(UStaticMeshComponent* Mesh, const FVector& Location, const FRotator& Rotation, const FVector& SizeM)
	{
		// Engine basic shapes are 1 m across, so the scale is the size in metres.
		const USceneComponent* Parent = Mesh->GetAttachParent();
		if (Parent != nullptr && Parent->ComponentHasTag(HingePivotTag))
		{
			// Given in the cabin's frame; the part hangs from a pivot that may be turned: into the pivot's frame.
			Mesh->SetRelativeTransform(FTransform(Rotation, Location, SizeM).GetRelativeTransform(Parent->GetRelativeTransform()));
			return;
		}
		Mesh->SetRelativeLocationAndRotation(Location, Rotation);
		Mesh->SetRelativeScale3D(SizeM);
	}

	// The parts library's meshes stand along +Z with "up the face" along their -Y (as imported from Blender).
	FRotator PartRotation(const FVector& Out, const FVector& UpTheFace)
	{
		return FRotationMatrix::MakeFromZY(Out, -UpTheFace).Rotator();
	}

	// Direction in the panel's face at Angle degrees clockwise from "up the face", as the operator sees it.
	FVector FaceDirection(const FSimCabinItem& Item, double AngleDeg)
	{
		const double A = FMath::DegreesToRadians(AngleDeg);
		return Item.Up * FMath::Cos(A) + Item.Right * FMath::Sin(A);
	}
}

USimCabinComponent::USimCabinComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Screen(
		TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Opaque.Widget3DPassThrough_Opaque"));
	CubeMesh = Cube.Succeeded() ? Cube.Object : nullptr;
	CylinderMesh = Cylinder.Succeeded() ? Cylinder.Object : nullptr;
	SphereMesh = Sphere.Succeeded() ? Sphere.Object : nullptr;
	ShapeMaterial = Material.Succeeded() ? Material.Object : nullptr;
	ScreenMaterial = Screen.Succeeded() ? Screen.Object : nullptr;
}

USimWorldSubsystem* USimCabinComponent::GetSim() const
{
	UWorld* World = GetWorld();
	return World != nullptr ? World->GetSubsystem<USimWorldSubsystem>() : nullptr;
}

void USimCabinComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const USimWorldSubsystem* Sim = GetSim();
	if (Sim == nullptr || Sim->GetCabinLayout() == nullptr || Sim->GetScenarioRunner() == nullptr)
	{
		return;
	}
	if (BuiltLayout != Sim->GetCabinLayout())
	{
		Build(Sim);
		bHiddenApplied = !bHidden;  // the new parts take the cabin's state
	}
	if (bHiddenApplied != bHidden)
	{
		SetHiddenInGame(bHidden, true);
		bHiddenApplied = bHidden;
	}
	Animate(Sim, DeltaTime);
	UpdateAdvisedLamp();
}

void USimCabinComponent::UpdateAdvisedLamp()
{
	FVector World;
	FVector Facing;
	FString Label;
	const bool bOn = !bHidden && !AdvisedControl.IsEmpty() && GetHighlightTarget(AdvisedControl, World, Label, Facing);
	if (bOn && AdvisedLamp == nullptr)
	{
		// A soft light a hand's breadth in front of it (no source: presentation, like the seats' fill lights).
		AdvisedLamp = NewObject<UPointLightComponent>(GetOwner());
		AdvisedLamp->SetupAttachment(this);
		AdvisedLamp->SetIntensityUnits(ELightUnits::Lumens);
		AdvisedLamp->SetIntensity(25.0f);
		AdvisedLamp->SetAttenuationRadius(60.0f);
		AdvisedLamp->SetSourceRadius(8.0f);
		AdvisedLamp->SetLightColor(FLinearColor(1.0f, 0.95f, 0.85f));
		AdvisedLamp->SetCastShadows(false);
		AdvisedLamp->LightingChannels.bChannel0 = false;  // the cabin's channel only (UseCabinLighting)
		AdvisedLamp->LightingChannels.bChannel1 = true;
		AdvisedLamp->RegisterComponent();
	}
	if (AdvisedLamp != nullptr)
	{
		AdvisedLamp->SetVisibility(bOn);
		if (bOn)
		{
			AdvisedLamp->SetWorldLocation(World + Facing.GetSafeNormal() * 20.0);
		}
	}
}

// ---------------------------------------------------------------------------------------------- building

void USimCabinComponent::UseCabinLighting(UPrimitiveComponent* Part)
{
	Part->LightingChannels.bChannel0 = false;
	Part->LightingChannels.bChannel1 = true;
}

UStaticMeshComponent* USimCabinComponent::AddMesh(UStaticMesh* Mesh, const FLinearColor& Color)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner());
	Part->SetStaticMesh(Mesh);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetupAttachment(this);
	// Only the cabin's own traces need to hit the parts.
	Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Part->SetCollisionResponseToAllChannels(ECR_Ignore);
	Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Part->SetCastShadow(false);
	UseCabinLighting(Part);
	Part->RegisterComponent();
	if (UMaterialInterface* Base = SurfaceMaterial != nullptr ? SurfaceMaterial.Get() : ShapeMaterial.Get())
	{
		UMaterialInstanceDynamic* Mid = Part->CreateDynamicMaterialInstance(0, Base);
		const FVector2D Finish = FinishFor(Color);
		Mid->SetScalarParameterValue(TEXT("Roughness"), static_cast<float>(Finish.X));
		Mid->SetScalarParameterValue(TEXT("Metallic"), static_cast<float>(Finish.Y));
	}
	Paint(Part, Color);
	return Part;
}

void USimCabinComponent::Paint(UMeshComponent* Mesh, const FLinearColor& Color) const
{
	if (Mesh == nullptr)
	{
		return;
	}
	if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color);                // basic-shape parts
		Mid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), Color);  // glowing lamp glass
	}
}

void USimCabinComponent::DestroyParts()
{
	for (FSimCabinItem& Item : Items)
	{
		for (UStaticMeshComponent* Part : {Item.Base.Get(), Item.Moving.Get(), Item.Pointer.Get(), Item.Mark.Get(), Item.Bar.Get(),
											 Item.BarHinge.Get()})
		{
			if (Part != nullptr)
			{
				Part->DestroyComponent();
			}
		}
		for (const TArray<TObjectPtr<UStaticMeshComponent>>* Parts : {&Item.FlapParts, &Item.FlapFixed, &Item.Hits})
		{
			for (UStaticMeshComponent* Part : *Parts)
			{
				if (Part != nullptr)
				{
					Part->DestroyComponent();
				}
			}
		}
	}
	for (UStaticMeshComponent* Part : PanelMeshes)
	{
		if (Part != nullptr)
		{
			Part->DestroyComponent();
		}
	}
	for (UPrimitiveComponent* Part : DecorParts)
	{
		if (Part != nullptr)
		{
			Part->DestroyComponent();
		}
	}
	DecorParts.Reset();
	ScaleLightMaterials.Reset();
	for (USimCabinDisplayComponent* Display : Displays)
	{
		if (Display != nullptr)
		{
			Display->DestroyComponent();
		}
	}
	TArray<UPointLightComponent*> Lights;
	if (GetOwner() != nullptr)
	{
		GetOwner()->GetComponents(Lights);
	}
	for (UPointLightComponent* Light : Lights)
	{
		if (Light->ComponentHasTag(CabinLightTag))
		{
			Light->DestroyComponent();
		}
	}
	for (USceneComponent* Pivot : HingePivots)
	{
		if (Pivot != nullptr)
		{
			Pivot->DestroyComponent();
		}
	}
	HingePivots.Reset();
	HingeSubsystems.Reset();
	HingeFoldedDeg.Reset();
	HingeAxes.Reset();
	HingedPanels.Reset();
	HingedShell.Reset();
	Items.Reset();
	PanelMeshes.Reset();
	Displays.Reset();
	FacedPanels.Reset();
	HighlightedItem = INDEX_NONE;
	BuiltLayout = nullptr;
}

bool USimCabinComponent::Build(const USimWorldSubsystem* Sim)
{
	DestroyParts();
	const simcore::CabinLayout* Layout = Sim->GetCabinLayout();
	if (SurfaceMaterial == nullptr)
	{
		SurfaceMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Cabin/Materials/M_CabinSurface.M_CabinSurface"),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (LabelMaterial == nullptr)
	{
		LabelMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Cabin/Materials/M_CabinLabel.M_CabinLabel"),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (CrtMaterial == nullptr)
	{
		CrtMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Cabin/Materials/M_CabinCRT.M_CabinCRT"), nullptr,
			LOAD_NoWarn | LOAD_Quiet);
	}
	if (PanelFaceMaterial == nullptr)
	{
		PanelFaceMaterial = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/SAM3D/Cabin/Materials/MI_Cabin_PanelFace.MI_Cabin_PanelFace"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (Layout == nullptr || CubeMesh == nullptr || CylinderMesh == nullptr || SphereMesh == nullptr)
	{
		return false;
	}
	for (const simcore::CabinHinge& Hinge : Layout->hinges)
	{
		for (const std::string& P : Hinge.panels) HingedPanels.Add(ToF(P));
		for (const std::string& P : Hinge.shell) HingedShell.Add(ToF(P));
	}
	auto PanelTag = [](const std::string& Id) { return FName(*(TEXT("SimPanel:") + ToF(Id))); };
	for (const simcore::CabinPanel& Panel : Layout->panels)
	{
		if (Panel.bare)
		{
			continue;  // the front of a mesh with a plate of its own (an R-123M): nothing to draw behind its controls
		}
		const FVector N = BodyDir(Panel.Normal());
		const FVector U = BodyDir(Panel.Up());
		UStaticMeshComponent* Mesh = AddMesh(CubeMesh, PanelColor);
		// The rack: 2 cm thick, its front face a block plate's depth behind the panel's plane (the plates' faces,
		// where the controls are). A panel without blocks is one plate.
		bool bHasBlocks = false;
		for (const simcore::CabinBlock& Block : Layout->blocks)
		{
			bHasBlocks = bHasBlocks || Block.panel_id == Panel.id;
		}
		const double Back = bHasBlocks ? PlateDepthCm : 0.0;
		Place(Mesh, BodyPoint(Panel.centre_m) - N * (1.0 + Back), FRotationMatrix::MakeFromXZ(N, U).Rotator(),
			FVector(0.02, Panel.width_m, Panel.height_m));
		if (!bHasBlocks)
		{
			Paint(Mesh, LookColor(Panel.color, PlateColor * 0.6f));
		}
		if (HingedPanels.Contains(ToF(Panel.id)))
		{
			Mesh->ComponentTags.Add(PanelTag(Panel.id));
		}
		PanelMeshes.Add(Mesh);
	}
	for (const simcore::CabinBlock& Block : Layout->blocks)
	{
		const simcore::CabinPanel* Owner = Layout->FindPanel(Block.panel_id);
		if (Owner != nullptr && Owner->bare)
		{
			continue;  // the panel's mesh has the blocks themselves (SP-2M2's, traced from photographs)
		}
		BuildBlock(*Layout, Block);
	}
	for (const simcore::CabinPanel& Panel : Layout->panels)
	{
		const bool bHinged = HingedPanels.Contains(ToF(Panel.id));
		const TSet<UActorComponent*> Before = bHinged ? SnapshotComponents() : TSet<UActorComponent*>();
		if (!Panel.bare && BuildPanelFace(*Layout, Panel))
		{
			FacedPanels.Add(ToF(Panel.id));
		}
		if (bHinged)
		{
			TagSince(Before, PanelTag(Panel.id));
		}
	}
	for (const simcore::CabinShellPart& Part : Layout->shell)
	{
		const bool bHinged = HingedShell.Contains(ToF(Part.id));
		const TSet<UActorComponent*> Before = bHinged ? SnapshotComponents() : TSet<UActorComponent*>();
		BuildShell(Part);
		if (bHinged)
		{
			TagSince(Before, FName(*(TEXT("SimShell:") + ToF(Part.id))));
		}
	}
	for (const simcore::CabinFixture& Fixture : Layout->fixtures)
	{
		const bool bHinged = HingedPanels.Contains(ToF(Fixture.panel_id));
		const TSet<UActorComponent*> Before = bHinged ? SnapshotComponents() : TSet<UActorComponent*>();
		BuildFixture(*Layout, Fixture);
		if (bHinged)
		{
			TagSince(Before, PanelTag(Fixture.panel_id));
		}
	}
	// A faint fill above each seat (no source: it stands in for the panels' scale lights and the light the screens
	// throw), so a console reads even with the dome lamps' shadows on it.
	for (const simcore::CabinStation& Station : Layout->stations)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(GetOwner());
		Light->SetupAttachment(this);
		Light->ComponentTags.Add(CabinLightTag);
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetIntensity(40.0f);
		Light->SetAttenuationRadius(120.0f);
		Light->SetSourceRadius(15.0f);
		Light->SetLightColor(FLinearColor(1.0f, 0.92f, 0.8f));
		Light->SetCastShadows(false);
		Light->LightingChannels.bChannel0 = false;  // the cabin's channel only (UseCabinLighting)
		Light->LightingChannels.bChannel1 = true;
		Light->RegisterComponent();
		Light->SetRelativeLocation(BodyPoint(Station.eye_m) + FVector(0.0, 0.0, 40.0));
	}
	for (int32 I = 0; I < static_cast<int32>(Layout->controls.size()); ++I)
	{
		const std::string& PanelId = Layout->controls[I].panel_id;
		const bool bHinged = HingedPanels.Contains(ToF(PanelId));
		const TSet<UActorComponent*> Before = bHinged ? SnapshotComponents() : TSet<UActorComponent*>();
		BuildControl(Sim, I);
		if (bHinged)
		{
			TagSince(Before, PanelTag(PanelId));
		}
	}
	for (int32 I = 0; I < static_cast<int32>(Layout->lamps.size()); ++I)
	{
		const std::string& PanelId = Layout->lamps[I].panel_id;
		const bool bHinged = HingedPanels.Contains(ToF(PanelId));
		const TSet<UActorComponent*> Before = bHinged ? SnapshotComponents() : TSet<UActorComponent*>();
		BuildLamp(Sim, I);
		if (bHinged)
		{
			TagSince(Before, PanelTag(PanelId));
		}
	}
	for (int32 I = 0; I < static_cast<int32>(Layout->displays.size()); ++I)
	{
		const simcore::CabinDisplay& D = Layout->displays[I];
		const simcore::CabinPanel& Panel = *Layout->FindPanel(D.panel_id);
		const bool bHinged = HingedPanels.Contains(ToF(D.panel_id));
		const TSet<UActorComponent*> Before = bHinged ? SnapshotComponents() : TSet<UActorComponent*>();
		USimCabinDisplayComponent* Display = NewObject<USimCabinDisplayComponent>(GetOwner());
		Display->SetupAttachment(this);
		Display->RegisterComponent();
		Display->Setup(Sim, I, BodyPoint(Panel.PointAt(D.u_m, D.v_m)), BodyDir(Panel.Normal()), BodyDir(Panel.Right()),
			BodyDir(Panel.Up()), CrtMaterial != nullptr ? CrtMaterial.Get() : ScreenMaterial.Get(), CubeMesh, ShapeMaterial);
		Displays.Add(Display);
		if (bHinged)
		{
			TagSince(Before, PanelTag(D.panel_id));
		}
	}
	BuildHinges(*Layout);
	BuiltLayout = Layout;
	UE_LOG(LogSAM3D, Log, TEXT("Cabin built: %d panels (%d with baked faces), %d blocks, %d fixtures, %d shell parts, %d items, %d displays"),
		PanelMeshes.Num(), FacedPanels.Num(), static_cast<int32>(Layout->blocks.size()), static_cast<int32>(Layout->fixtures.size()),
		static_cast<int32>(Layout->shell.size()), Items.Num(), Displays.Num());
	return true;
}

void USimCabinComponent::BuildControl(const USimWorldSubsystem* Sim, int32 LayoutIndex)
{
	const simcore::CabinLayout& Layout = *Sim->GetCabinLayout();
	const simcore::CabinControl& Control = Layout.controls[LayoutIndex];
	const simcore::CabinPanel& Panel = *Layout.FindPanel(Control.panel_id);

	FSimCabinItem Item;
	Item.ControlId = ToF(Control.control_id);
	Item.LayoutIndex = LayoutIndex;
	Item.Style = static_cast<uint8>(Control.style);
	Item.Location = BodyPoint(Layout.PositionOf(Control));  // on its panel, out of the face by its look's lift
	Item.Normal = BodyDir(Panel.Normal());
	Item.Right = BodyDir(Panel.Right());
	Item.Up = BodyDir(Panel.Up());

	// A fixed collar or plate behind the moving part, sized per style (diameter, depth in m).
	FVector2D Collar(0.03, 0.008);
	Item.BaseColor = MetalColor;
	Item.MovingColor = ChromeColor;
	Item.LookKind = static_cast<uint8>(Control.look.kind);
	Item.LookWidthM = Control.look.width_m;
	Item.LookHeightM = Control.look.height_m;
	Item.LeverM = Control.look.lever_m;
	switch (Control.style)
	{
	case simcore::CabinStyle::Toggle:
		Item.Moving = AddMesh(CylinderMesh, Item.MovingColor);
		break;
	case simcore::CabinStyle::Rotary:
		Collar = FVector2D(0.045, 0.006);
		Item.MovingColor = DarkColor;
		Item.Moving = AddMesh(CylinderMesh, Item.MovingColor);
		Item.Pointer = AddMesh(CubeMesh, FLinearColor::White);
		break;
	case simcore::CabinStyle::Key:
		// The lock's barrel in its look's colour (ЗАПРЕТ ПУСКА's is a silver cylinder on SAM's AK photo), brass by default.
		Collar = FVector2D(Control.look.width_m > 0.0 ? Control.look.width_m : 0.032, 0.018);
		Item.BaseColor = LookColor(Control.look.color, Item.BaseColor);
		Item.MovingColor = BrassColor;
		Item.Moving = AddMesh(CubeMesh, Item.MovingColor);
		break;
	case simcore::CabinStyle::Button:
	{
		Collar = FVector2D(0.035, 0.01);
		const bool bLaunch = Sim->GetScenarioRunner()->Console().launch_button == Control.control_id;
		Item.BaseColor = DarkColor;
		Item.MovingColor = bLaunch ? FLinearColor(0.8f, 0.02f, 0.02f) : MetalColor;
		Item.Moving = AddMesh(CylinderMesh, Item.MovingColor);
		break;
	}
	case simcore::CabinStyle::Wheel:
		Collar = FVector2D(0.04, 0.02);
		Item.BaseColor = DarkColor;
		Item.MovingColor = DarkColor;
		Item.Moving = AddMesh(CylinderMesh, Item.MovingColor);
		Item.Pointer = AddMesh(CylinderMesh, MetalColor);
		break;
	case simcore::CabinStyle::Cover:
		Item.MovingColor = CoverColor;
		Item.Moving = AddMesh(CubeMesh, Item.MovingColor);
		break;
	}
	// The layout's look: colours, and the collar scaled to the item's size (a push-button look on a switch draws as
	// a cap in a ring, see AnimateControl).
	const simcore::CabinLookKind Look = Control.look.kind;
	const bool bCapLook = Look == simcore::CabinLookKind::Button || Look == simcore::CabinLookKind::LampButton ||
						  Look == simcore::CabinLookKind::HexButton;
	if (!Control.look.color.empty())
	{
		Item.MovingColor = LookColor(Control.look.color, Item.MovingColor);
		Paint(Item.Moving, Item.MovingColor);
	}
	if (!Control.look.ring.empty() || bCapLook)
	{
		Item.BaseColor = LookColor(Control.look.ring, ChromeColor);
	}
	if (bCapLook && Control.style == simcore::CabinStyle::Toggle && Item.Moving != nullptr)
	{
		Item.Moving->SetStaticMesh(CylinderMesh);
	}
	if (Control.look.width_m > 0.0 && Control.style != simcore::CabinStyle::Wheel)
	{
		Collar.X = Control.look.width_m;
	}
	// The parts library, where it has the meshes: a toggle's nut and lever, a push-button's ring and cap, a knob,
	// a hand wheel's dish and handle (AnimateControl places them).
	UStaticMesh* PartBase = nullptr;
	double PartBaseSize = 0.0;
	const bool bJackLook = Look == simcore::CabinLookKind::Jack || Look == simcore::CabinLookKind::Socket;
	if (Control.style == simcore::CabinStyle::Toggle && bJackLook &&
		PartMesh(Look == simcore::CabinLookKind::Jack ? TEXT("SM_Jack") : TEXT("SM_Socket")))
	{
		Item.Moving->SetStaticMesh(PartMesh(Look == simcore::CabinLookKind::Jack ? TEXT("SM_Jack") : TEXT("SM_Socket")));
		Item.bParts = true;
	}
	else if (Control.style == simcore::CabinStyle::Toggle && !bCapLook && PartMesh(TEXT("SM_ToggleBase")) && PartMesh(TEXT("SM_ToggleLever")))
	{
		Item.Moving->SetStaticMesh(PartMesh(TEXT("SM_ToggleLever")));
		PartBase = PartMesh(TEXT("SM_ToggleBase"));
		PartBaseSize = Control.look.width_m > 0.0 ? Control.look.width_m : 0.016;
	}
	else if (Control.style == simcore::CabinStyle::Key && PartMesh(TEXT("SM_KeyBarrel")))
	{
		// ЗАПРЕТ ПУСКА's lock: the polished barrel sloping in to its dished top (the key turns in it).
		PartBase = PartMesh(TEXT("SM_KeyBarrel"));
		PartBaseSize = Collar.X;
		if (UStaticMesh* Keyhole = PartMesh(TEXT("SM_Keyhole")))
		{
			// the cylinder's keyway: a round head over a widening slot
			Place(AddDecor(Keyhole, LookColor("black", DarkColor)), Item.Location, PartRotation(Item.Normal, Item.Up),
				FVector(PartBaseSize));
		}
		if (UStaticMesh* Plug = PartMesh(TEXT("SM_KeyPlug")))
		{
			// the key cylinder's flat face, duller steel than the barrel
			Place(AddDecor(Plug, LookColor("steel", ChromeColor)), Item.Location, PartRotation(Item.Normal, Item.Up),
				FVector(PartBaseSize));
		}
	}
	else if (Look == simcore::CabinLookKind::HexButton && PartMesh(TEXT("SM_HexNut")) && PartMesh(TEXT("SM_HexPusher")))
	{
		// The SŁ-2M's push-buttons in a steel hex nut, their red pusher standing proud (ВЫСОКОЕ, ПОИСК, ЛУЧ, the
		// interrogator's: SAM Simulator's AK photo, OSA_CONSOLE_MAP and OSA_MANUALS call them buttons). Whatever the
		// console's style: ЛУЧ steps the beam I-II-III with each press, a rotary in the console, a button on the plate
		// (as tools/blender/sl2m_check.py draws it).
		Item.Moving->SetStaticMesh(PartMesh(TEXT("SM_HexPusher")));
		if (Item.Pointer != nullptr)
		{
			Item.Pointer->SetVisibility(false);
		}
		PartBase = PartMesh(TEXT("SM_HexNut"));
		PartBaseSize = Control.look.width_m > 0.0 ? Control.look.width_m : 0.022;
		Item.LookWidthM = PartBaseSize;
		Item.BaseColor = LookColor("steel", ChromeColor);
	}
	else if ((Control.style == simcore::CabinStyle::Button || (Control.style == simcore::CabinStyle::Toggle && bCapLook)) &&
			 PartMesh(TEXT("SM_ButtonRing")) && PartMesh(TEXT("SM_ButtonCap")))
	{
		Item.Moving->SetStaticMesh(PartMesh(TEXT("SM_ButtonCap")));
		PartBase = PartMesh(TEXT("SM_ButtonRing"));
		PartBaseSize = Control.look.width_m > 0.0 ? Control.look.width_m : 0.03;
		Item.LookWidthM = PartBaseSize;
	}
	else if (Control.style == simcore::CabinStyle::Rotary && PartMesh(TEXT("SM_KnobPointer")))
	{
		// The R-123M's T-bar knobs where the layout asks for them and the part is imported; the pointer knob otherwise.
		UStaticMesh* KnobMesh = Control.look.kind == simcore::CabinLookKind::BarKnob && PartMesh(TEXT("SM_KnobBar"))
			? PartMesh(TEXT("SM_KnobBar")) : PartMesh(TEXT("SM_KnobPointer"));
		Item.Moving->SetStaticMesh(KnobMesh);
		Item.Pointer->SetVisibility(false);
		Item.bParts = true;
	}
	else if (Control.style == simcore::CabinStyle::Wheel && KnobPart(Control.look.kind) != nullptr &&
			 PartMesh(KnobPart(Control.look.kind)))
	{
		// A potentiometer: its knob or trim, no crank.
		Item.Moving->SetStaticMesh(PartMesh(KnobPart(Control.look.kind)));
		Item.Pointer->SetVisibility(false);
		Item.bParts = true;
		if (Control.look.kind == simcore::CabinLookKind::Trim && !Control.look.ring.empty() && PartMesh(TEXT("SM_PotCup")) &&
			PartMesh(TEXT("SM_PotBushing")) && PartMesh(TEXT("SM_PotShaft")))
		{
			// A slotted potentiometer in its cup (SŁ-2M's ВЕРТ. СМЕЩ., ГОРИЗ. СМЕЩ.: samsim_panels): the cup in the ring's
			// colour, the knurled bushing in the look's colour, the steel shaft with its slot turned with the value.
			const double Cup = Control.look.width_m > 0.0 ? Control.look.width_m : 0.027;
			PartBase = PartMesh(TEXT("SM_PotCup"));
			PartBaseSize = Cup;
			Item.LookWidthM = Cup;
			Item.BaseColor = LookColor(Control.look.ring, DarkColor);
			Place(AddDecor(PartMesh(TEXT("SM_PotBushing")), Item.MovingColor), Item.Location,
				PartRotation(Item.Normal, Item.Up), FVector(Cup));
			Item.Moving->SetStaticMesh(PartMesh(TEXT("SM_PotShaft")));
			Item.MovingColor = ChromeColor;
			Paint(Item.Moving, Item.MovingColor);
		}
	}
	else if (Control.style == simcore::CabinStyle::Wheel && PartMesh(TEXT("SM_WheelDish")) && PartMesh(TEXT("SM_WheelHandle")))
	{
		// A domed wheel (the range wheel) where the layout asks for it and the part is imported; the dish otherwise.
		Item.Moving->SetStaticMesh(Control.look.kind == simcore::CabinLookKind::Dome && PartMesh(TEXT("SM_WheelDome"))
			? PartMesh(TEXT("SM_WheelDome")) : PartMesh(TEXT("SM_WheelDish")));
		Item.Pointer->SetStaticMesh(PartMesh(TEXT("SM_WheelHandle")));
		Item.bParts = true;
	}
	if (PartBase != nullptr)
	{
		Item.bParts = true;
		Item.Base = AddMesh(PartBase, Item.BaseColor);
		Place(Item.Base, Item.Location, PartRotation(Item.Normal, Item.Up), FVector(PartBaseSize));
	}
	else if (Control.style != simcore::CabinStyle::Cover &&
			 !(Item.bParts && (Control.style == simcore::CabinStyle::Rotary || bJackLook ||
							   (Control.style == simcore::CabinStyle::Wheel && KnobPart(Control.look.kind) != nullptr))))
	{
		Item.Base = AddMesh(CylinderMesh, Item.BaseColor);
		Place(Item.Base, Item.Location + Item.Normal * (50.0 * Collar.Y), FRotationMatrix::MakeFromZ(Item.Normal).Rotator(),
			FVector(Collar.X, Collar.X, Collar.Y));
	}
	if (Control.has_bar && PartMesh(TEXT("SM_LetterBar")) && PartMesh(TEXT("SM_LetterBarHinge")))
	{
		// The locking bar (СМЕНА ЛИТ.'s): its bracket fixed on the plate at the hinge, the bar swung by AnimateControl.
		const FVector Hinge = Item.Location + (Item.Right * Control.bar_hinge_u_m + Item.Up * Control.bar_hinge_v_m) * 100.0;
		Item.BarHinge = AddMesh(PartMesh(TEXT("SM_LetterBarHinge")), LookColor("satin", ChromeColor));
		Place(Item.BarHinge, Hinge, PartRotation(Item.Normal, Item.Up), FVector(Control.bar_length_m));
		Item.Bar = AddMesh(PartMesh(TEXT("SM_LetterBar")), LookColor("satin", ChromeColor));
	}
	if (Control.has_flap && !Control.flap.parts.empty() && PartMesh(*ToF(Control.flap.parts[0].part)) != nullptr)
	{
		// The real cover or lever (art/cabin_parts, full size) in place of the style's stand-in: built here, swung by
		// AnimateControl. Its first moving part is the one the cabin's traces find.
		for (UStaticMeshComponent* Part : {Item.Base.Get(), Item.Moving.Get(), Item.Pointer.Get()})
		{
			if (Part != nullptr)
			{
				Part->DestroyComponent();
			}
		}
		Item.Base = nullptr;
		Item.Moving = nullptr;
		Item.Pointer = nullptr;
		const FVector Hinge = Item.Location + (Item.Right * Control.flap.hinge_u_m + Item.Up * Control.flap.hinge_v_m) * 100.0 +
							  Item.Normal * (100.0 * Control.flap.lift_m);
		const double A = FMath::DegreesToRadians(Control.flap.axis_deg);
		const FVector Across = Item.Up * FMath::Cos(A) + Item.Right * FMath::Sin(A);
		for (const simcore::CabinFlapPart& P : Control.flap.fixed)
		{
			if (UStaticMesh* M = PartMesh(*ToF(P.part)))
			{
				UStaticMeshComponent* C = AddMesh(M, LookColor(P.color, CoverColor));
				Place(C, Hinge, PartRotation(Item.Normal, Across), FVector(1.0));
				if (Item.Base == nullptr)
				{
					Item.Base = C;
				}
				else
				{
					Item.FlapFixed.Add(C);
				}
			}
		}
		for (const simcore::CabinFlapPart& P : Control.flap.parts)
		{
			if (UStaticMesh* M = PartMesh(*ToF(P.part)))
			{
				UStaticMeshComponent* C = AddMesh(M, LookColor(P.color, CoverColor));
				if (Item.Moving == nullptr)
				{
					Item.Moving = C;
				}
				else
				{
					Item.FlapParts.Add(C);
				}
			}
		}
		Item.bParts = true;
		Item.bFlap = true;
	}
	const bool bInMesh = Look == simcore::CabinLookKind::InMesh;
	if (!bInMesh && !Control.auto_placed && !HasBakedFace(Control.panel_id))
	{
		AddLabel(Item.Location, Item.Normal, Item.Right, Item.Up,
			Control.look.width_m > 0.0 ? Control.look.width_m : (Control.style == simcore::CabinStyle::Wheel ? 0.12 : 0.03),
			ToF(Control.look.label));
	}
	const simcore::ControlDef* Def = Sim->GetScenarioRunner()->Console().panel.Find(Control.control_id);
	double MarkU = 0.0;
	double MarkV = 0.0;
	if (!bInMesh && Def != nullptr && simcore::CabinLayout::RedDot(Control, *Def, MarkU, MarkV))
	{
		// A flat red dot on the panel face (m to cm), clear of the collar.
		Item.Mark = AddMesh(CylinderMesh, RedDotColor);
		Item.Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Place(Item.Mark, Item.Location + (Item.Right * MarkU + Item.Up * MarkV) * 100.0 + Item.Normal * 0.15,
			FRotationMatrix::MakeFromZ(Item.Normal).Rotator(), FVector(0.007, 0.007, 0.002));
	}
	if (bInMesh)
	{
		// The shell's mesh has this control's part (the 0096's pairs of ВКЛ. and ОТКЛ. buttons): nothing is drawn for it.
		// What the style built goes (a hidden lever would only catch its neighbours' rays); unseen hit areas stand in, below.
		for (UStaticMeshComponent* Part : {Item.Moving.Get(), Item.Base.Get(), Item.Pointer.Get()})
		{
			if (Part != nullptr)
			{
				Part->DestroyComponent();
			}
		}
		Item.Base = nullptr;
		Item.Moving = nullptr;
		Item.Pointer = nullptr;
		Item.bHitOnly = true;
	}
	if (!Control.buttons.empty())
	{
		// One hit at each of its own buttons, setting that button's position (a pair of ВКЛ. and ОТКЛ., the five ЛУЧ).
		for (const simcore::CabinButton& B : Control.buttons)
		{
			if (FMath::Abs(B.u_m - Control.u_m) < 0.001 && FMath::Abs(B.v_m - Control.v_m) < 0.001)
			{
				Item.DrawnPosition = B.position;  // the drawn cap is this button: pressed in while the control is at its position
			}
			const double W = B.width_m > 0.0 ? B.width_m : (Control.look.width_m > 0.0 ? Control.look.width_m : 0.02);
			AddHit(Item, BodyPoint(Layout.PositionOf(Control, B)), W, W, B.position);
		}
	}
	else if (bInMesh)
	{
		const double W = Control.look.width_m > 0.0 ? Control.look.width_m : 0.02;
		AddHit(Item, Item.Location, W, Control.look.height_m > 0.0 ? Control.look.height_m : W, INDEX_NONE);
	}
	Items.Add(Item);
}

void USimCabinComponent::AddHit(FSimCabinItem& Item, const FVector& At, double WidthM, double HeightM, int32 Position)
{
	// As deep as a button stands, from the face it stands on: enough to catch a ray at a cap's side, not so deep that it
	// reaches its neighbours' (SAM3D's figure).
	const double Depth = FMath::Clamp(0.6 * FMath::Min(WidthM, HeightM), 0.006, 0.02);
	const bool bBox = !FMath::IsNearlyEqual(WidthM, HeightM);
	UStaticMeshComponent* Hit = AddMesh(bBox ? CubeMesh : CylinderMesh, FLinearColor::Black);
	Place(Hit, At + Item.Normal * (50.0 * Depth), FRotationMatrix::MakeFromZX(Item.Normal, Item.Right).Rotator(),
		FVector(WidthM, HeightM, Depth));
	Hit->SetVisibility(false);  // still in the cabin's traces (TracePick looks for an item's hits, drawn or not)
	Item.Hits.Add(Hit);
	Item.HitPositions.Add(Position);
}

void USimCabinComponent::BuildLamp(const USimWorldSubsystem* Sim, int32 LayoutIndex)
{
	const simcore::CabinLayout& Layout = *Sim->GetCabinLayout();
	const simcore::CabinLamp& Lamp = Layout.lamps[LayoutIndex];
	const simcore::CabinPanel& Panel = *Layout.FindPanel(Lamp.panel_id);

	FSimCabinItem Item;
	Item.LampId = ToF(Lamp.id);
	Item.LayoutIndex = LayoutIndex;
	Item.Location = BodyPoint(Layout.PositionOf(Lamp));  // out of the face by its look's lift
	Item.Normal = BodyDir(Panel.Normal());
	Item.Right = BodyDir(Panel.Right());
	Item.Up = BodyDir(Panel.Up());
	Item.MovingColor = LampColor(Lamp.color);
	Item.BaseColor = MetalColor;
	Item.LookKind = static_cast<uint8>(Lamp.look.kind);
	Item.Base = AddMesh(CylinderMesh, Item.BaseColor);
	const FRotator Facing = FRotationMatrix::MakeFromZ(Item.Normal).Rotator();
	const double W = Lamp.look.width_m > 0.0 ? Lamp.look.width_m : 0.022;
	const double H = Lamp.look.height_m > 0.0 ? Lamp.look.height_m : W;
	if (Lamp.look.kind == simcore::CabinLookKind::Legend)
	{
		// A legend lamp: black glass 1.2 cm proud (clear of the housings it sits in), with the letters on it, which
		// light up in the lamp's colour (Animate).
		Item.BaseColor = DarkColor;
		Item.LegendInk = LookColor(Lamp.look.ink, LegendUnlit);
		const bool bStadium = Lamp.look.shape == "stadium" && FMath::Abs(W - H) > 1e-6;
		if (FMath::Abs(W - H) > 1e-6)
		{
			// A stadium (ПУСК ГОТОВ on SAM's AK photo): the straight middle and a round end each side.
			const bool bWide = W > H;
			const double Mid = bStadium ? FMath::Abs(W - H) : 0.0;
			Item.Base->SetStaticMesh(CubeMesh);
			Place(Item.Base, Item.Location + Item.Normal * 0.6, FRotationMatrix::MakeFromXZ(Item.Normal, Item.Up).Rotator(),
				bStadium ? FVector(0.012, bWide ? Mid : W, bWide ? H : Mid) : FVector(0.012, W, H));
			if (bStadium)
			{
				const double End = FMath::Min(W, H);
				const FVector Along = (bWide ? Item.Right : Item.Up) * (100.0 * 0.5 * Mid);
				for (const double Side : {-1.0, 1.0})
				{
					UStaticMeshComponent* Cap = AddMesh(CylinderMesh, DarkColor);
					Place(Cap, Item.Location + Item.Normal * 0.6 + Along * Side, Facing, FVector(End, End, 0.012));
					Paint(Cap, DarkColor);
				}
			}
		}
		else
		{
			Place(Item.Base, Item.Location + Item.Normal * 0.6, Facing, FVector(W, W, 0.012));
		}
		Paint(Item.Base, Item.BaseColor);
		Item.Legend = AddLegend(Item.Location + Item.Normal * 1.24, Item.Normal, Item.Right, Item.Up, W, H,
			ToF(Lamp.look.label.empty() ? Lamp.label : Lamp.look.label));
		Paint(Item.Legend, Item.LegendInk);
		Items.Add(Item);
		return;
	}
	if (Lamp.look.kind == simcore::CabinLookKind::LampButton && PartMesh(TEXT("SM_ButtonRing")) && PartMesh(TEXT("SM_ButtonCap")))
	{
		// An illuminated push-button from the parts library: the glass cap in its ring.
		Item.bParts = true;
		Item.BaseColor = LookColor(Lamp.look.ring, ChromeColor);
		Item.Base->SetStaticMesh(PartMesh(TEXT("SM_ButtonRing")));
		Place(Item.Base, Item.Location, PartRotation(Item.Normal, Item.Up), FVector(W));
		Item.Moving = AddMesh(PartMesh(TEXT("SM_ButtonCap")), Item.MovingColor * 0.08f);
		Place(Item.Moving, Item.Location, PartRotation(Item.Normal, Item.Up), FVector(W));
	}
	else if (Lamp.look.kind == simcore::CabinLookKind::LampButton)
	{
		// An illuminated push-button: the glass cap in a ring.
		Item.BaseColor = LookColor(Lamp.look.ring, ChromeColor);
		Place(Item.Base, Item.Location + Item.Normal * 0.4, Facing, FVector(W, W, 0.008));
		Item.Moving = AddMesh(CylinderMesh, Item.MovingColor * 0.08f);
		Place(Item.Moving, Item.Location + Item.Normal * 1.0, Facing, FVector(W * 0.65, W * 0.65, 0.01));
	}
	else if (FMath::Abs(W - H) > 1e-6)
	{
		// A rectangular lamp window (e.g. ПУСК ГОТОВ).
		Place(Item.Base, Item.Location + Item.Normal * 0.3, Facing, FVector(W * 1.15, H * 1.4, 0.006));
		Item.Base->SetStaticMesh(CubeMesh);
		Place(Item.Base, Item.Location + Item.Normal * 0.3, FRotationMatrix::MakeFromXZ(Item.Normal, Item.Up).Rotator(),
			FVector(0.006, W * 1.15, H * 1.4));
		Item.Moving = AddMesh(CubeMesh, Item.MovingColor * 0.08f);
		Place(Item.Moving, Item.Location + Item.Normal * 0.7, FRotationMatrix::MakeFromXZ(Item.Normal, Item.Up).Rotator(),
			FVector(0.006, W, H));
	}
	else if (Lamp.look.kind == simcore::CabinLookKind::Signal && PartMesh(TEXT("SM_SignalBase")) &&
			 PartMesh(TEXT("SM_SignalCap")) && PartMesh(TEXT("SM_SignalLens")))
	{
		// A signal armature of the СЛЦ-51 kind (zapadpribor_slc51; SAM Simulator's AK photo, g084-b): a thin rubber
		// washer, the fluted cap (in the look's ring: dark metal on the SŁ-2M, black paint on the PU-303) standing about
		// 14 mm proud, the lens in it.
		Item.bParts = true;
		Item.BaseColor = LookColor("rubber", ChromeColor);
		Item.Base->SetStaticMesh(PartMesh(TEXT("SM_SignalBase")));
		Place(Item.Base, Item.Location, PartRotation(Item.Normal, Item.Up), FVector(W * 1.4));
		Place(AddDecor(PartMesh(TEXT("SM_SignalCap")), LookColor(Lamp.look.ring, ChromeColor)), Item.Location,
			PartRotation(Item.Normal, Item.Up), FVector(W * 1.4));
		Item.Moving = AddMesh(PartMesh(TEXT("SM_SignalLens")), Item.MovingColor * 0.08f);
		Place(Item.Moving, Item.Location, PartRotation(Item.Normal, Item.Up), FVector(W * 1.4));
	}
	else if (Lamp.look.kind == simcore::CabinLookKind::HexButton && PartMesh(TEXT("SM_HexNut")) && PartMesh(TEXT("SM_HexPusher")))
	{
		// A lit push-button in the SŁ-2M's steel hex nut (ЗАХ. АПЧ I): the pusher is the glass.
		Item.bParts = true;
		Item.BaseColor = LookColor("steel", ChromeColor);
		Item.Base->SetStaticMesh(PartMesh(TEXT("SM_HexNut")));
		Place(Item.Base, Item.Location, PartRotation(Item.Normal, Item.Up), FVector(W));
		Item.Moving = AddMesh(PartMesh(TEXT("SM_HexPusher")), Item.MovingColor * 0.08f);
		Place(Item.Moving, Item.Location, PartRotation(Item.Normal, Item.Up), FVector(W));
	}
	else if (PartMesh(TEXT("SM_LampBezel")) && PartMesh(TEXT("SM_LampLens")))
	{
		// A lamp from the parts library: the lens in its bezel, chrome unless the look's ring says (SŁ-2M's black holders).
		Item.bParts = true;
		Item.BaseColor = LookColor(Lamp.look.ring, ChromeColor);
		Item.Base->SetStaticMesh(PartMesh(TEXT("SM_LampBezel")));
		Place(Item.Base, Item.Location, PartRotation(Item.Normal, Item.Up), FVector(W * 1.4));
		Item.Moving = AddMesh(PartMesh(TEXT("SM_LampLens")), Item.MovingColor * 0.08f);
		Place(Item.Moving, Item.Location, PartRotation(Item.Normal, Item.Up), FVector(W * 1.4));
	}
	else
	{
		Place(Item.Base, Item.Location + Item.Normal * 0.3, Facing, FVector(W * 1.4, W * 1.4, 0.006));
		Item.Moving = AddMesh(SphereMesh, Item.MovingColor * 0.08f);
		Place(Item.Moving, Item.Location + Item.Normal * 0.8, FRotator::ZeroRotator, FVector(W));
	}
	if (!HasBakedFace(Lamp.panel_id))
	{
		const bool bWide = Item.bParts && Lamp.look.kind != simcore::CabinLookKind::HexButton;
		AddLabel(Item.Location, Item.Normal, Item.Right, Item.Up, FMath::Max(W, H) * (bWide ? 1.4 : 1.0), ToF(Lamp.look.label));
	}
	// The glass glows by itself (unlit), so lit and dark lamps read the same in sun or shade: the screens'
	// unlit material showing a white texture, tinted with the lamp's colour.
	if (ScreenMaterial != nullptr)
	{
		// A tiny white texture per lamp; the material instance keeps it alive.
		UTextureRenderTarget2D* LampTexture = UKismetRenderingLibrary::CreateRenderTarget2D(this, 4, 4, RTF_RGBA8, FLinearColor::White);
		UMaterialInstanceDynamic* Glass = UMaterialInstanceDynamic::Create(ScreenMaterial, this);
		Glass->SetTextureParameterValue(TEXT("SlateUI"), LampTexture);
		Item.Moving->SetMaterial(0, Glass);
		Paint(Item.Moving, Item.MovingColor * UnlitGlass);
	}
	Items.Add(Item);
}

UStaticMesh* USimCabinComponent::PartMesh(const TCHAR* Name)
{
	const FName Key(Name);
	if (const TObjectPtr<UStaticMesh>* Found = PartMeshes.Find(Key))
	{
		return Found->Get();
	}
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/SAM3D/Cabin/Parts/%s.%s"), Name, Name),
		nullptr, LOAD_NoWarn | LOAD_Quiet);
	PartMeshes.Add(Key, Mesh);
	return Mesh;
}

UStaticMeshComponent* USimCabinComponent::AddDecor(UStaticMesh* Mesh, const FLinearColor& Color)
{
	UStaticMeshComponent* Part = AddMesh(Mesh, Color);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetMobility(EComponentMobility::Movable);
	DecorParts.Add(Part);
	return Part;
}

UProceduralMeshComponent* USimCabinComponent::AddTextPlate(const FVector& Centre, const FVector& Normal, const FVector& Right,
	const FVector& Up, double WidthM, double HeightM, const FString& Text, const FLinearColor& Paper, bool bEngraved)
{
	static UFont* Font = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	UMaterialInterface* Material = bEngraved ? LabelMaterial.Get() : ScreenMaterial.Get();
	if (Material == nullptr || Font == nullptr)
	{
		return nullptr;
	}
	// The texture: 1 px per 0.25 mm, dark text on the plate's colour.
	const int32 Tw = FMath::Clamp(FMath::RoundToInt32(WidthM * 4000.0), 16, 512);
	const int32 Th = FMath::Clamp(FMath::RoundToInt32(HeightM * 4000.0), 8, 256);
	// Engraved text: white letters on black, the red channel masking the label material (only the letters show).
	UTextureRenderTarget2D* Target =
		UKismetRenderingLibrary::CreateRenderTarget2D(this, Tw, Th, RTF_RGBA8, bEngraved ? FLinearColor::Black : Paper);
	UCanvas* Canvas = nullptr;
	FVector2D Size;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, Target, Canvas, Size, Context);
	if (Canvas != nullptr)
	{
		TArray<FString> Lines;
		Text.ParseIntoArray(Lines, TEXT("\n"), true);
		const int32 Count = FMath::Max(1, Lines.Num());
		// Roboto's default size is about 24 px high: the lines share the height, shrunk to fit the width.
		float Scale = static_cast<float>(Size.Y) / (30.0f * Count);
		for (const FString& Line : Lines)
		{
			const FVector2D Extent = Canvas->K2_TextSize(Font, Line, FVector2D(1.0, 1.0));
			if (Extent.X > 0.0)
			{
				Scale = FMath::Min(Scale, static_cast<float>(0.95 * Size.X / Extent.X));
			}
		}
		const bool bLightInk = bEngraved || Paper.GetLuminance() < 0.2f;
		for (int32 I = 0; I < Lines.Num(); ++I)
		{
			const FVector2D At(0.5 * Size.X, Size.Y * (I + 0.5) / Count);
			Canvas->K2_DrawText(Font, Lines[I], At, FVector2D(Scale, Scale),
				bLightInk ? FLinearColor::White : FLinearColor(0.02f, 0.02f, 0.02f), 0.0f, FLinearColor::Transparent,
				FVector2D::ZeroVector, true, true);
		}
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);

	// The quad, 1.3 mm out, texture (0,0) at the reader's top left; both windings.
	UProceduralMeshComponent* Quad = NewObject<UProceduralMeshComponent>(GetOwner());
	Quad->SetupAttachment(this);
	Quad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Quad->SetCastShadow(false);
	UseCabinLighting(Quad);
	Quad->RegisterComponent();
	const FVector Hr = Right * (50.0 * WidthM);
	const FVector Hu = Up * (50.0 * HeightM);
	const TArray<FVector> Vertices = {Centre - Hr + Hu, Centre + Hr + Hu, Centre - Hr - Hu, Centre + Hr - Hu};
	const TArray<FVector2D> Uv = {FVector2D(0, 0), FVector2D(1, 0), FVector2D(0, 1), FVector2D(1, 1)};
	const TArray<int32> Triangles = {0, 1, 2, 2, 1, 3, 0, 2, 1, 2, 3, 1};
	const TArray<FVector> Normals = {Normal, Normal, Normal, Normal};
	Quad->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, Uv, {}, {}, false);
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Material, this);
	Mid->SetTextureParameterValue(bEngraved ? TEXT("Text") : TEXT("SlateUI"), Target);
	Mid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor::White);
	Mid->SetVectorParameterValue(TEXT("BackColor"), bEngraved ? FLinearColor(0.0f, 0.0f, 0.0f, 0.0f) : Paper);
	Mid->SetScalarParameterValue(TEXT("OpacityFromTexture"), 1.0f);
	Quad->SetMaterial(0, Mid);
	DecorParts.Add(Quad);
	return Quad;
}

UProceduralMeshComponent* USimCabinComponent::AddLegend(const FVector& Centre, const FVector& Normal, const FVector& Right,
	const FVector& Up, double WidthM, double HeightM, const FString& Text)
{
	// On a round cap a long label with a space goes on two lines, broken at the space nearest its middle (УЗКИЙ / ЛУЧ,
	// ЦЕЛЬ В / ЗОНЕ); a wide cap keeps it on one (ПУСК ГОТОВ), as on SAM Simulator's AK photo. The letters keep inside
	// the glass: a round cap's text area is a rectangle inside its circle.
	const bool bRound = FMath::Abs(WidthM - HeightM) < 1e-6;
	FString Shown = Text;
	if (bRound && Text.Len() > 6)
	{
		int32 Best = INDEX_NONE;
		for (int32 I = 0; I < Text.Len(); ++I)
		{
			if (Text[I] == TEXT(' ') && (Best == INDEX_NONE || FMath::Abs(2 * I - Text.Len()) < FMath::Abs(2 * Best - Text.Len())))
			{
				Best = I;
			}
		}
		if (Best != INDEX_NONE)
		{
			Shown = Text.Left(Best) + TEXT("\n") + Text.Mid(Best + 1);
		}
	}
	// White letters on the smoked glass (not black: a black square would show inside the round cap's dark rim).
	return AddTextPlate(Centre, Normal, Right, Up, bRound ? 0.74 * WidthM : 0.9 * WidthM, bRound ? 0.5 * WidthM : 0.7 * HeightM,
		Shown, LegendGlass);
}

void USimCabinComponent::AddLabel(const FVector& Centre, const FVector& Normal, const FVector& Right, const FVector& Up,
	double ItemHeightM, const FString& Text)
{
	if (Text.IsEmpty())
	{
		return;
	}
	// Letters about 4 mm high (as engraved on the samsim_panels photos), 4 mm above the item.
	constexpr double LetterM = 0.004;
	const double WidthM = FMath::Min(0.11, 0.0026 * Text.Len() + 0.004);
	AddTextPlate(Centre + Up * (100.0 * (0.5 * ItemHeightM + 0.004 + 0.5 * LetterM)) + Normal * 0.05, Normal, Right, Up, WidthM,
		LetterM * 1.4, Text, FLinearColor::Transparent, true);
}

void USimCabinComponent::BuildShell(const simcore::CabinShellPart& Part)
{
	const FVector Centre = BodyPoint(Part.centre_m);
	if (Part.kind == simcore::CabinShellKind::Light)
	{
		// An interior lamp reaching as far as the part's size: an incandescent bulb's warm white, or a blackout lamp's
		// blue. It casts shadows (the racks, seats and crew shade each other), softened by the size of the lamp's frosted dome
		// (SM_DomeLamp, 18 cm across): the whole dome glows.
		UPointLightComponent* Light = NewObject<UPointLightComponent>(GetOwner());
		Light->SetupAttachment(this);
		Light->ComponentTags.Add(CabinLightTag);
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetIntensity(Part.lumens > 0.0 ? static_cast<float>(Part.lumens) : 400.0f);
		Light->SetAttenuationRadius(static_cast<float>(100.0 * Part.size_m.x));
		Light->SetSourceRadius(8.0f);
		Light->SetSoftSourceRadius(10.0f);
		Light->SetLightColor(Part.color == "blue" ? FLinearColor(0.25f, 0.45f, 1.0f) : FLinearColor(1.0f, 0.82f, 0.62f));
		Light->SetCastShadows(Part.color != "blue");
		Light->LightingChannels.bChannel0 = false;  // the cabin's channel only (UseCabinLighting)
		Light->LightingChannels.bChannel1 = true;
		Light->RegisterComponent();
		Light->SetRelativeLocation(Centre);
		return;
	}
	if (Part.kind == simcore::CabinShellKind::Mesh)
	{
		// A modelled part (art/cabin_interior, imported to /Game/SAM3D/Cabin/Interior with its own materials): its
		// origin is the centre of its bounding box, turned about the vertical by the part's yaw (clockwise from forward,
		// as Unreal's yaw from +X). Without the mesh, a box of its size stands in for it.
		const FString Name = ToF(Part.mesh);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/SAM3D/Cabin/Interior/%s.%s"), *Name, *Name),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
		const FRotator Yaw(0.0, FMath::RadiansToDegrees(Part.yaw_rad), 0.0);
		if (Mesh == nullptr)
		{
			UE_LOG(LogSAM3D, Warning, TEXT("Cabin: mesh %s isn't imported (tools/ue_import_cabin_interior.py); a box stands in"), *Name);
			UStaticMeshComponent* Box = AddDecor(CubeMesh, CabinPaint);
			Place(Box, Centre, Yaw, FVector(Part.size_m.y, Part.size_m.x, Part.size_m.z));
			return;
		}
		UStaticMeshComponent* Part3D = NewObject<UStaticMeshComponent>(GetOwner());
		Part3D->SetStaticMesh(Mesh);
		Part3D->SetMobility(EComponentMobility::Movable);
		Part3D->SetupAttachment(this);
		Part3D->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// The shell and furniture shade the cabin lamps' light and block the sky's (Lumen) outside the windows.
		Part3D->SetCastShadow(true);
		UseCabinLighting(Part3D);
		Part3D->RegisterComponent();
		Part3D->SetRelativeLocationAndRotation(Centre, Yaw);
		DecorParts.Add(Part3D);
		// The PPI's azimuth scale (its ticks and figures on the housing's cone, Paint_Scale) is lit by ОСВЕЩ. ШКАЛЫ:
		// its slots become dynamic instances whose emissive Animate sets.
		for (int32 Slot = 0; Slot < Part3D->GetNumMaterials(); ++Slot)
		{
			const UMaterialInterface* Mat = Part3D->GetMaterial(Slot);
			if (Mat != nullptr && Mat->GetName() == TEXT("MI_Cabin_Paint_Scale"))
			{
				ScaleLightMaterials.Add(Part3D->CreateDynamicMaterialInstance(Slot));
			}
		}
		return;
	}
	FLinearColor Color = LookColor(Part.color, CabinPaint);
	if (Part.color == "paint" || Part.color.empty()) Color = CabinPaint;
	if (Part.color == "floor") Color = FloorColor;
	if (Part.kind == simcore::CabinShellKind::Glass) Color = GlassColor;
	if (Part.color == "white") Color = PlateColor;  // racks: the same cream plates as the console
	UStaticMeshComponent* Box = AddDecor(CubeMesh, Color);
	// Body frame (x right, y forward, z up) to this component (X forward, Y right, Z up); a cube is 1 m across.
	Place(Box, Centre, FRotator::ZeroRotator, FVector(Part.size_m.y, Part.size_m.x, Part.size_m.z));
}

UProceduralMeshComponent* USimCabinComponent::AddFaceQuad(const FVector& Centre, const FVector& Normal, const FVector& Right,
	const FVector& Up, double WidthM, double HeightM, const FVector2D& UvMin, const FVector2D& UvMax, UMaterialInterface* Material)
{
	UProceduralMeshComponent* Quad = NewObject<UProceduralMeshComponent>(GetOwner());
	Quad->SetupAttachment(this);
	Quad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Quad->SetCastShadow(false);
	UseCabinLighting(Quad);
	Quad->RegisterComponent();
	const FVector C = Centre + Normal * 0.02;
	const FVector Hr = Right * (50.0 * WidthM);
	const FVector Hu = Up * (50.0 * HeightM);
	// Texture (0, 0) at the reader's top left; both windings, like the text plates (the back one is culled). Tangents
	// along the reader's right, so the material's detail normal map lies the right way.
	const TArray<FVector> Vertices = {C - Hr + Hu, C + Hr + Hu, C - Hr - Hu, C + Hr - Hu};
	const TArray<FVector2D> Uv = {FVector2D(UvMin.X, UvMin.Y), FVector2D(UvMax.X, UvMin.Y), FVector2D(UvMin.X, UvMax.Y),
		FVector2D(UvMax.X, UvMax.Y)};
	const TArray<int32> Triangles = {0, 1, 2, 2, 1, 3, 0, 2, 1, 2, 3, 1};
	const TArray<FVector> Normals = {Normal, Normal, Normal, Normal};
	const FProcMeshTangent Tangent(Right, false);
	Quad->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, Uv, {}, {Tangent, Tangent, Tangent, Tangent}, false);
	Quad->SetMaterial(0, Material);
	DecorParts.Add(Quad);
	return Quad;
}

bool USimCabinComponent::BuildPanelFace(const simcore::CabinLayout& Layout, const simcore::CabinPanel& Panel)
{
	if (PanelFaceMaterial == nullptr)
	{
		return false;
	}
	const FString Name = TEXT("T_Panel_") + ToF(Panel.id);
	UTexture* Face = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/SAM3D/Cabin/Textures/%s.%s"), *Name, *Name),
		nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Face == nullptr)
	{
		return false;
	}
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(PanelFaceMaterial, this);
	Mid->SetTextureParameterValue(TEXT("BaseTexture"), Face);
	const FVector N = BodyDir(Panel.Normal());
	const FVector R = BodyDir(Panel.Right());
	const FVector U = BodyDir(Panel.Up());
	// Panel (u, v) to the texture: u right from the left edge, v down from the top edge, both 0..1.
	auto ToUv = [&](double Um, double Vm)
	{
		return FVector2D((Um + 0.5 * Panel.width_m) / Panel.width_m, (0.5 * Panel.height_m - Vm) / Panel.height_m);
	};
	bool bAny = false;
	for (const simcore::CabinBlock& Block : Layout.blocks)
	{
		if (Block.panel_id != Panel.id)
		{
			continue;
		}
		// Over the plate's face (the plates are 4 mm smaller than their outline, BuildBlock).
		const double W = Block.width_m - 0.004;
		const double H = Block.height_m - 0.004;
		AddFaceQuad(BodyPoint(Panel.PointAt(Block.u_m, Block.v_m)), N, R, U, W, H,
			ToUv(Block.u_m - 0.5 * W, Block.v_m + 0.5 * H), ToUv(Block.u_m + 0.5 * W, Block.v_m - 0.5 * H), Mid);
		bAny = true;
	}
	if (!bAny)
	{
		// A panel without blocks is one plate: the whole face.
		AddFaceQuad(BodyPoint(Panel.centre_m), N, R, U, Panel.width_m, Panel.height_m, FVector2D(0.0, 0.0), FVector2D(1.0, 1.0), Mid);
	}
	return true;
}

void USimCabinComponent::BuildBlock(const simcore::CabinLayout& Layout, const simcore::CabinBlock& Block)
{
	const simcore::CabinPanel& Panel = *Layout.FindPanel(Block.panel_id);
	const FVector N = BodyDir(Panel.Normal());
	const FVector U = BodyDir(Panel.Up());
	// The plate's front face on the panel's plane, a little smaller than its outline so neighbours show a gap.
	UStaticMeshComponent* Plate = AddDecor(CubeMesh, LookColor(Block.color, PlateColor));
	Place(Plate, BodyPoint(Panel.PointAt(Block.u_m, Block.v_m)) - N * (0.5 * PlateDepthCm),
		FRotationMatrix::MakeFromXZ(N, U).Rotator(), FVector(0.01 * PlateDepthCm, Block.width_m - 0.004, Block.height_m - 0.004));
	// Fixing screws 1 cm in from the corners, and along the long edges (decoration, not from the photos).
	if (UStaticMesh* Screw = PartMesh(TEXT("SM_Screw")))
	{
		const double Hw = 0.5 * Block.width_m - 0.01;
		const double Hh = 0.5 * Block.height_m - 0.01;
		TArray<FVector2D> At = {FVector2D(-Hw, -Hh), FVector2D(Hw, -Hh), FVector2D(-Hw, Hh), FVector2D(Hw, Hh)};
		if (Block.width_m > 0.3 && Block.height_m > 0.08)
		{
			At.Add(FVector2D(0.0, -Hh));
			At.Add(FVector2D(0.0, Hh));
		}
		for (const FVector2D& P : At)
		{
			Place(AddDecor(Screw, LookColor("screw", ChromeColor)), BodyPoint(Panel.PointAt(Block.u_m + P.X, Block.v_m + P.Y)),
				PartRotation(N, U), FVector(0.007));
		}
	}
}

void USimCabinComponent::BuildFixture(const simcore::CabinLayout& Layout, const simcore::CabinFixture& Fixture)
{
	using simcore::CabinLookKind;
	if (!Fixture.mesh.empty())
	{
		return;  // the shell's mesh draws it (SŁ-2M's mounts in SM_RackSL2M, tools/blender/sl2m_housings.py)
	}
	const simcore::CabinPanel& Panel = *Layout.FindPanel(Fixture.panel_id);
	const simcore::CabinLook& Look = Fixture.look;
	const FVector N = BodyDir(Panel.Normal());
	const FVector R = BodyDir(Panel.Right());
	const FVector U = BodyDir(Panel.Up());
	const FVector L = BodyPoint(Panel.PointAt(Fixture.u_m, Fixture.v_m));
	const FRotator Round = FRotationMatrix::MakeFromZX(N, U).Rotator();  // cylinders: axis out of the face
	const FRotator Flat = FRotationMatrix::MakeFromXZ(N, U).Rotator();   // cubes: X out of the face, Z up it
	const double W = Look.width_m;
	const double H = Look.height_m;
	const FLinearColor Color = LookColor(Look.color, DarkColor);
	// A cylinder standing out of the face: diameter (m) across, depth (cm) out, scaled to an ellipse for w != h.
	auto Disc = [&](double Dw, double Dh, double DepthCm, const FLinearColor& C, double BaseCm = 0.0)
	{
		UStaticMeshComponent* M = AddDecor(CylinderMesh, C);
		// The rotation puts the cylinder's X up the face: X takes the height, Y the width.
		Place(M, L + N * (BaseCm + 0.5 * DepthCm), Round, FVector(Dh, Dw, 0.01 * DepthCm));
		return M;
	};
	auto Box = [&](const FVector& At, double Bw, double Bh, double DepthCm, const FLinearColor& C, double BaseCm = 0.0)
	{
		UStaticMeshComponent* M = AddDecor(CubeMesh, C);
		Place(M, At + N * (BaseCm + 0.5 * DepthCm), Flat, FVector(0.01 * DepthCm, Bw, Bh));
		return M;
	};
	// The engraved label above the item (nameplates and legend lamps show their own text; big surrounds and diagrams
	// have none). A baked panel face has the labels and the printed diagrams in it.
	const bool bFaced = HasBakedFace(Fixture.panel_id);
	// Words engraved on a raised bezel's front (0094-5's ГО, 1ДЕЛ 1-00, АЗИМУТ ССЦ under its dials, SAM's AK photo) stand on
	// the bezel, not in the plate's baked face behind it.
	if (Look.kind == CabinLookKind::Text || Look.kind == CabinLookKind::Frame)
	{
		for (const simcore::CabinFixture& B : Layout.fixtures)
		{
			if (B.panel_id == Fixture.panel_id && B.look.kind == CabinLookKind::Bezel && B.mesh.empty() &&
				FMath::Abs(Fixture.u_m - B.u_m) <= 0.5 * B.look.width_m && FMath::Abs(Fixture.v_m - B.v_m) <= 0.5 * B.look.height_m)
			{
				if (Look.kind == CabinLookKind::Frame)
				{
					// a rule printed on the bezel (the brackets either side of 0094-5's captions): a dark line on its front
					Box(L, FMath::Max(W, 0.0003), FMath::Max(H, 0.0003), 0.01, FLinearColor(0.012f, 0.012f, 0.01f), 1.05);
					return;
				}
				// as large as the photo's: about 4 mm capitals, АЗИМУТ ССЦ 45 mm long (3.2 mm a letter, counted in letters, not bytes)
				const double Th = H > 0.0 ? H : 0.0035;
				const FString Words = ToF(Look.label);
				AddTextPlate(L + N * 1.05, N, R, U, W > H ? W : FMath::Min(0.11, 0.0032 * static_cast<double>(Words.Len()) + 0.004),
					Th * 1.7, Words, FLinearColor::Transparent, true);
				return;
			}
		}
	}
	if (bFaced && (Look.kind == CabinLookKind::Diagram || Look.kind == CabinLookKind::Text ||
				   Look.kind == CabinLookKind::Scale || Look.kind == CabinLookKind::Frame))
	{
		return;
	}
	if (Look.kind == CabinLookKind::Scale || Look.kind == CabinLookKind::Frame)
	{
		return;  // printed: only a baked face has them
	}
	if (Look.kind == CabinLookKind::Text)
	{
		const double Th = H > 0.0 ? H : 0.0035;
		AddTextPlate(L + N * 0.05, N, R, U, W > H ? W : FMath::Min(0.11, 0.0013 * static_cast<double>(Look.label.size()) + 0.004), Th * 1.4,
			ToF(Look.label), FLinearColor::Transparent, true);
		return;
	}
	if (!bFaced && Look.kind != CabinLookKind::Nameplate && Look.kind != CabinLookKind::Bezel &&
		Look.kind != CabinLookKind::Diagram && Look.kind != CabinLookKind::Window && Look.kind != CabinLookKind::Legend)
	{
		AddLabel(L, N, R, U, Look.kind == CabinLookKind::Oval ? H : FMath::Max(W, H), ToF(Look.label));
	}
	// The parts library first (art/cabin_parts); engine shapes below where a part isn't imported.
	auto Part = [&](const TCHAR* Name, double Size, const FLinearColor& C)
	{
		UStaticMesh* M = PartMesh(Name);
		if (M != nullptr)
		{
			Place(AddDecor(M, C), L, PartRotation(N, U), FVector(Size));
		}
		return M != nullptr;
	};
	bool bDone = false;
	switch (Look.kind)
	{
	case CabinLookKind::Knob: bDone = Part(TEXT("SM_Knob"), W, Color); break;
	case CabinLookKind::PointerKnob: bDone = Part(TEXT("SM_KnobPointer"), W, Color); break;
	case CabinLookKind::BarKnob: bDone = Part(TEXT("SM_KnobBar"), W, Color); break;
	case CabinLookKind::Trim: bDone = Part(TEXT("SM_Trim"), W, Color); break;
	case CabinLookKind::Jack: bDone = Part(TEXT("SM_Jack"), W, Color); break;
	case CabinLookKind::Socket: bDone = Part(TEXT("SM_Socket"), W, Color); break;
	case CabinLookKind::Latch:
	{
		// The plate (the block's paint, SAM Simulator's AK photo: a hexagonal cream plate with two steel screws), the
		// lock's matt nickel barrel in it and its black core; turned `angle_deg` anticlockwise where the photo lays a
		// lock on its side.
		const double A = FMath::DegreesToRadians(Look.angle_deg);
		const FVector Ut = U * FMath::Cos(A) - R * FMath::Sin(A);
		auto Turned = [&](const TCHAR* Name, const FLinearColor& C)
		{
			UStaticMesh* M = PartMesh(Name);
			if (M != nullptr)
			{
				Place(AddDecor(M, C), L, PartRotation(N, Ut), FVector(W));
			}
			return M != nullptr;
		};
		Turned(TEXT("SM_LatchPlate"), LookColor("cream", ChromeColor));
		Turned(TEXT("SM_LatchScrews"), LookColor("screw", ChromeColor));
		Turned(TEXT("SM_LatchCore"), DarkColor);
		bDone = Turned(TEXT("SM_Latch"), LookColor("nickel", ChromeColor));
		break;
	}
	case CabinLookKind::Lamp:
		bDone = PartMesh(TEXT("SM_LampLens")) != nullptr && Part(TEXT("SM_LampBezel"), 1.4 * W, LookColor(Look.ring, ChromeColor)) &&
				Part(TEXT("SM_LampLens"), 1.4 * W, Color * 0.5f);
		break;
	case CabinLookKind::Signal:
		bDone = PartMesh(TEXT("SM_SignalCap")) != nullptr && PartMesh(TEXT("SM_SignalLens")) != nullptr &&
				Part(TEXT("SM_SignalBase"), 1.4 * W, LookColor("rubber", ChromeColor)) &&
				Part(TEXT("SM_SignalCap"), 1.4 * W, LookColor(Look.ring, ChromeColor)) && Part(TEXT("SM_SignalLens"), 1.4 * W, Color * 0.5f);
		break;
	case CabinLookKind::HexButton:
		bDone = PartMesh(TEXT("SM_HexPusher")) != nullptr && Part(TEXT("SM_HexNut"), W, LookColor("steel", ChromeColor)) &&
				Part(TEXT("SM_HexPusher"), W, Color);
		break;
	case CabinLookKind::LampButton:
	case CabinLookKind::Button:
		bDone = PartMesh(TEXT("SM_ButtonCap")) != nullptr && Part(TEXT("SM_ButtonRing"), W, LookColor(Look.ring, ChromeColor)) &&
				Part(TEXT("SM_ButtonCap"), W, Color);
		break;
	case CabinLookKind::Toggle:
		if (PartMesh(TEXT("SM_ToggleLever")) != nullptr && Part(TEXT("SM_ToggleBase"), W, ChromeColor))
		{
			// Shown thrown up the face (on: the 0096's repair toggles stand in their working position, ВКЛЮЧЕНО, g097-a),
			// as long as a control's (3 cm) or, on a small bushing, about 15 mm off the plate (g097-a).
			const double A = FMath::DegreesToRadians(35.0);
			const FVector Lever = N * FMath::Cos(A) + U * FMath::Sin(A);
			Place(AddDecor(PartMesh(TEXT("SM_ToggleLever")), ChromeColor), L + N * (42.0 * W),
				FRotationMatrix::MakeFromZX(Lever, R).Rotator(), FVector(FMath::Min(0.03, 1.2 * W)));
			bDone = true;
		}
		break;
	default:
		break;
	}
	if (bDone)
	{
		return;
	}
	switch (Look.kind)
	{
	case CabinLookKind::Knob:
		Disc(W, W, FMath::Min(2.0, 60.0 * W), Color);
		break;
	case CabinLookKind::PointerKnob:
	case CabinLookKind::BarKnob:
		Disc(W, W, FMath::Min(2.0, 60.0 * W), Color);
		Box(L + U * (25.0 * W), 0.003, 0.45 * W, 0.2, FLinearColor::White, FMath::Min(2.0, 60.0 * W));
		break;
	case CabinLookKind::Trim:
		Disc(W, W, 0.4, Color);
		Box(L, 0.75 * W, 0.002, 0.1, DarkColor, 0.4);
		break;
	case CabinLookKind::Toggle:
	{
		Disc(W, W, 0.6, ChromeColor);
		// Shown thrown up the face (on).
		const FVector Lever = (N * FMath::Cos(FMath::DegreesToRadians(35.0)) + U * FMath::Sin(FMath::DegreesToRadians(35.0)));
		UStaticMeshComponent* M = AddDecor(CylinderMesh, ChromeColor);
		Place(M, L + N * 0.6 + Lever * 1.6, FRotationMatrix::MakeFromZ(Lever).Rotator(), FVector(0.007, 0.007, 0.032));
		break;
	}
	case CabinLookKind::Lever:
		Box(L, W, H, 0.6, Color);
		break;
	case CabinLookKind::Lamp:
	case CabinLookKind::Signal:
		Disc(W * 1.4, W * 1.4, 0.4, MetalColor);
		Disc(W, W, 0.6, Color * 0.5f, 0.4);
		break;
	case CabinLookKind::LampButton:
	case CabinLookKind::Button:
	case CabinLookKind::HexButton:
		Disc(W, W, 0.8, LookColor(Look.ring, ChromeColor));
		Disc(0.65 * W, 0.65 * W, 0.8, Color, 0.8);
		break;
	case CabinLookKind::Jack:
		Disc(W, W, 0.6, Color);
		Disc(0.4 * W, 0.4 * W, 0.1, DarkColor, 0.6);
		break;
	case CabinLookKind::Socket:
		Disc(W, W, 1.0, Color);
		Disc(0.45 * W, 0.45 * W, 0.1, DarkColor, 1.0);
		break;
	case CabinLookKind::Latch:
		Disc(W, W, 0.8, ChromeColor);
		Box(L, 0.25 * W, 0.6 * W, 0.4, DarkColor, 0.8);
		break;
	case CabinLookKind::Nameplate:
		if (Look.color == "black")
		{
			// a dark plate, light letters (0094-5's)
			Box(L, W, H, 0.15, DarkColor);
			AddTextPlate(L + N * 0.2, N, R, U, W, H, ToF(Look.label), FLinearColor(0.02f, 0.02f, 0.02f));
			break;
		}
		// SAM Simulator's AK photo: black letters inside a black rule, 1 mm in from the plate's edge
		Box(L, W, H, 0.15, FLinearColor(0.02f, 0.02f, 0.02f));
		AddTextPlate(L + N * 0.2, N, R, U, FMath::Max(0.004, W - 0.0016), FMath::Max(0.003, H - 0.0016), ToF(Look.label),
			FLinearColor(0.8f, 0.79f, 0.72f));
		break;
	case CabinLookKind::Bezel:
		Box(L, W, H, 1.0, Color);
		break;
	case CabinLookKind::Window:
		Box(L, W, H, 0.8, Color);
		break;
	case CabinLookKind::Oval:
		// A low mount: the buttons and lamps on it stand out of it.
		Disc(W, H, 0.3, Color);
		break;
	case CabinLookKind::Legend:
		// Black glass 1.2 cm proud with its letters, never lit (the lamps the console doesn't model).
		if (FMath::Abs(W - H) > 1e-6)
		{
			Box(L, W, H, 1.2, DarkColor);
		}
		else
		{
			Disc(W, W, 1.2, DarkColor);
		}
		Paint(AddLegend(L + N * 1.24, N, R, U, W, H, ToF(Look.label)), LookColor(Look.ink, LegendUnlit));
		break;
	case CabinLookKind::Gauge:
	{
		// A dark rim, a light face (the look's colour, white by default) and a needle at rest, round or square.
		const FLinearColor Face = LookColor(Look.color.empty() ? std::string("white") : Look.color, DarkColor);
		// The vehicle's instruments have black faces with white markings and a chrome rim (rwd_mb3 9a33_31, 9a33_32).
		const bool bBlackFace = Look.color == "black";
		const FLinearColor Rim = bBlackFace ? ChromeColor * 0.5f : DarkColor;
		if (bFaced)
		{
			// The dial (face, scale, needle, hub) is printed in the panel's baked face (tools/cabin_textures.py):
			// only the rim stands proud, open in the middle.
			if (FMath::Abs(W - H) > 1e-6)
			{
				const double T = 0.08 * FMath::Min(W, H);
				Box(L + U * (50.0 * (H - T)), W, T, 0.8, Rim);
				Box(L - U * (50.0 * (H - T)), W, T, 0.8, Rim);
				Box(L + R * (50.0 * (W - T)), T, H, 0.8, Rim);
				Box(L - R * (50.0 * (W - T)), T, H, 0.8, Rim);
			}
			else if (!Part(TEXT("SM_GaugeBezel"), W, Rim))
			{
				Disc(W, W, 0.4, Rim);
			}
			else
			{
				Part(TEXT("SM_MeterHousing"), 1.16 * W, DarkColor);
			}
			bDone = true;
			break;
		}
		if (FMath::Abs(W - H) > 1e-6)
		{
			Box(L, W, H, 1.0, Rim);
			Box(L, 0.84 * W, 0.84 * H, 0.2, Face, 1.0);
		}
		else
		{
			Disc(W, W, 1.0, Rim);
			Disc(0.84 * W, 0.84 * W, 0.2, Face, 1.0);
		}
		Box(L + U * (12.0 * H) - R * (8.0 * W), 0.0025, 0.36 * H, 0.1, bBlackFace ? FLinearColor(0.75f, 0.75f, 0.7f) : DarkColor, 1.2);
		break;
	}
	case CabinLookKind::Screw:
	{
		// A slotted cheese head 1.5 mm proud, dull brass, its slot dark, turned by where it is (SAM's AK photo:
		// the screws holding SŁ-2M's block plates lie every way).
		const FLinearColor Head = LookColor(Look.color.empty() ? std::string("screw") : Look.color, DarkColor);
		Disc(W, W, 0.15, Head);
		const bool bAcross = FMath::Frac(1000.0 * (Fixture.u_m + Fixture.v_m)) < 0.5;
		Box(L, bAcross ? 0.8 * W : 0.15 * W, bAcross ? 0.15 * W : 0.8 * W, 0.02, DarkColor, 0.15);
		break;
	}
	case CabinLookKind::Diagram:
	{
		// A printed outline: four thin lines.
		const FLinearColor Ink(0.25f, 0.2f, 0.08f);
		Box(L + U * (50.0 * H), W, 0.0015, 0.05, Ink);
		Box(L - U * (50.0 * H), W, 0.0015, 0.05, Ink);
		Box(L + R * (50.0 * W), 0.0015, H, 0.05, Ink);
		Box(L - R * (50.0 * W), 0.0015, H, 0.05, Ink);
		break;
	}
	case CabinLookKind::Default:
		break;
	}
}

TSet<UActorComponent*> USimCabinComponent::SnapshotComponents() const
{
	TSet<UActorComponent*> Out;
	if (const AActor* Owner = GetOwner())
	{
		for (UActorComponent* C : Owner->GetComponents())
		{
			Out.Add(C);
		}
	}
	return Out;
}

void USimCabinComponent::TagSince(const TSet<UActorComponent*>& Before, const FName& Tag)
{
	if (const AActor* Owner = GetOwner())
	{
		for (UActorComponent* C : Owner->GetComponents())
		{
			if (!Before.Contains(C))
			{
				C->ComponentTags.AddUnique(Tag);
			}
		}
	}
}

void USimCabinComponent::BuildHinges(const simcore::CabinLayout& Layout)
{
	// Each hinge: a pivot at its axis, everything its panels and shell parts were built into hung from it (as built:
	// open), so that turning the pivot swings them together.
	for (const simcore::CabinHinge& Hinge : Layout.hinges)
	{
		USceneComponent* Pivot = NewObject<USceneComponent>(GetOwner());
		Pivot->SetupAttachment(this);
		Pivot->ComponentTags.Add(HingePivotTag);
		Pivot->SetMobility(EComponentMobility::Movable);
		Pivot->RegisterComponent();
		Pivot->SetRelativeLocation(BodyPoint(Hinge.pivot_m));
		TSet<FName> Tags;
		for (const std::string& P : Hinge.panels) Tags.Add(FName(*(TEXT("SimPanel:") + ToF(P))));
		for (const std::string& P : Hinge.shell) Tags.Add(FName(*(TEXT("SimShell:") + ToF(P))));
		int32 Hung = 0;
		for (UActorComponent* C : GetOwner()->GetComponents())
		{
			USceneComponent* S = Cast<USceneComponent>(C);
			if (S == nullptr || S == Pivot)
			{
				continue;
			}
			for (const FName& T : S->ComponentTags)
			{
				if (Tags.Contains(T))
				{
					S->AttachToComponent(Pivot, FAttachmentTransformRules::KeepWorldTransform);
					++Hung;
					break;
				}
			}
		}
		HingePivots.Add(Pivot);
		HingeSubsystems.Add(ToF(Hinge.subsystem));
		HingeFoldedDeg.Add(FMath::RadiansToDegrees(Hinge.folded_rad));
		HingeAxes.Add(BodyDir(Hinge.axis).GetSafeNormal());
		UE_LOG(LogSAM3D, Log, TEXT("Cabin: hinge %s swings %d parts"), *ToF(Hinge.id), Hung);
	}
}

// ---------------------------------------------------------------------------------------------- animation

void USimCabinComponent::Animate(const USimWorldSubsystem* Sim, float DeltaTime)
{
	const simcore::CabinLayout& Layout = *Sim->GetCabinLayout();
	simcore::ConsoleData& Console = Sim->GetScenarioRunner()->Console();
	// The hinges: folded at the subsystem's off, as built at its ready, swinging in between about the hinge's axis
	// (clockwise seen from its tip: an upright one turns as Unreal's yaw; the body frame to Unreal's swaps x and y, so the
	// body's left-handed turn is Unreal's FQuat), eased so the board slows into its latch.
	for (int32 H = 0; H < HingePivots.Num(); ++H)
	{
		if (HingePivots[H] == nullptr)
		{
			continue;
		}
		const std::string Sub = TCHAR_TO_UTF8(*HingeSubsystems[H]);
		const double Open = Console.equipment.Has(Sub) ? FMath::Clamp(Console.equipment.Progress(Sub), 0.0, 1.0) : 1.0;
		const double Eased = Open * Open * (3.0 - 2.0 * Open);
		HingePivots[H]->SetRelativeRotation(FQuat(HingeAxes[H], FMath::DegreesToRadians(HingeFoldedDeg[H] * (1.0 - Eased))));
	}
	if (ScaleLightMaterials.Num() > 0)
	{
		// ОСВЕЩЕНИЕ ШКАЛЫ (voenizdat_osa_1991 p49-50): the scale's lamps light its ticks and figures, warm, from dark to
		// full with the knob, while the scope is on.
		double Light = 0.0;
		for (const simcore::CabinDisplay& D : Layout.displays)
		{
			if (!D.picture.scale_light.empty() && simcore::CabinLayout::DisplayOn(D, Console.panel, Console.equipment))
			{
				Light = FMath::Max(Light, simcore::ScopePictureOf(D, Console.panel).scale_light);
			}
		}
		const FLinearColor Glow = FLinearColor(1.0f, 0.78f, 0.5f) * static_cast<float>(0.8 * Light);
		for (UMaterialInstanceDynamic* Mid : ScaleLightMaterials)
		{
			if (Mid != nullptr)
			{
				Mid->SetVectorParameterValue(TEXT("EmissiveColor"), Glow);
			}
		}
	}
	for (int32 I = 0; I < Items.Num(); ++I)
	{
		FSimCabinItem& Item = Items[I];
		const bool bHighlighted = I == HighlightedItem;
		if (!Item.LampId.IsEmpty())
		{
			const simcore::CabinLamp& LampDef = Layout.lamps[Item.LayoutIndex];
			// A flashing lamp (an overheated missile gyro) alternates twice a second while its condition holds.
			const bool bFlashing = simcore::CabinLayout::LampFlashing(LampDef, Console.panel, Console.equipment);
			const bool bLit = bFlashing ? FMath::Fmod(GetWorld()->GetTimeSeconds() * 2.0, 1.0) < 0.5
			                            : simcore::CabinLayout::LampLit(LampDef, Console.panel, Console.equipment);
			// The lamps are small incandescent bulbs behind coloured glass: the filament takes a few hundredths of a second
			// to come up and a little longer to go out, glowing orange as it dims (SAM3D's figures).
			const float Tau = bLit ? 0.035f : 0.09f;
			Item.Glow += ((bLit ? 1.0f : 0.0f) - Item.Glow) * (1.0f - FMath::Exp(-DeltaTime / Tau));
			const FLinearColor Lit = FMath::Lerp(Item.MovingColor * FLinearColor(1.0f, 0.45f, 0.2f), Item.MovingColor, Item.Glow) * Item.Glow;
			if (Item.Legend != nullptr)
			{
				const FLinearColor Letters = FMath::Lerp(Item.LegendInk, Item.MovingColor, Item.Glow);
				Paint(Item.Legend, bHighlighted ? FMath::Lerp(Letters, HighlightColor, 0.4f) : Letters);
			}
			const FLinearColor Glass = Item.MovingColor * UnlitGlass + Lit * (1.0f - UnlitGlass);
			Paint(Item.Moving, bHighlighted ? FMath::Lerp(Glass, HighlightColor, 0.4f) : Glass);
			Paint(Item.Base, bHighlighted ? HighlightColor : Item.BaseColor);
			continue;
		}
		Item.PressedFor = FMath::Max(0.0f, Item.PressedFor - DeltaTime);
		AnimateControl(Sim, Item);
		// The drill master's next control (or the lesson's) pulses green (the pointer's highlight wins while it is on it).
		const bool bAdvised = !bHighlighted && !AdvisedControl.IsEmpty() && Item.ControlId == AdvisedControl;
		const float Pulse = bAdvised ? 0.35f + 0.3f * FMath::Sin(GetWorld()->GetTimeSeconds() * 6.0f) : 0.0f;
		const FLinearColor AdviceColor(0.2f, 1.0f, 0.35f);
		Paint(Item.Base, bHighlighted ? FMath::Lerp(Item.BaseColor, HighlightColor, 0.6f)
		                              : bAdvised ? FMath::Lerp(Item.BaseColor, AdviceColor, Pulse) : Item.BaseColor);
		Paint(Item.Moving, bHighlighted ? FMath::Lerp(Item.MovingColor, HighlightColor, 0.6f)
		                                : bAdvised ? FMath::Lerp(Item.MovingColor, AdviceColor, Pulse) : Item.MovingColor);
	}
}

void USimCabinComponent::AnimateControl(const USimWorldSubsystem* Sim, FSimCabinItem& Item)
{
	if (Item.bHitOnly)
	{
		return;  // the shell's mesh draws it; its hits stand still
	}
	const simcore::CabinLayout& Layout = *Sim->GetCabinLayout();
	const simcore::CabinControl& Control = Layout.controls[Item.LayoutIndex];
	const simcore::ControlPanel& Panel = Sim->GetScenarioRunner()->Console().panel;
	const simcore::ControlDef* Def = Panel.Find(Control.control_id);
	if (Def == nullptr)
	{
		return;
	}
	const int32 Position = Panel.Get(Control.control_id);
	const FVector& L = Item.Location;
	const FVector& N = Item.Normal;
	if (Item.Bar != nullptr)
	{
		// The locking bar on its hinge (an axis up the face, LETTER_BAR_AXIS_Z of its length out of the plate,
		// tools/blender/build_cabin_parts.py): along the plate to the right over the knob while shut, swung 170 degrees out
		// and round to the left once opened (SAM Simulator's osa050-052).
		const double Swing = FMath::DegreesToRadians(Control.BarOpen(Position) ? 170.0 : 0.0);
		const FVector Out = N * FMath::Cos(Swing) - Item.Right * FMath::Sin(Swing);  // the bar's length, the part's +X, follows
		const FVector Axis = L + (Item.Right * Control.bar_hinge_u_m + Item.Up * Control.bar_hinge_v_m) * 100.0 +
							 N * (100.0 * Control.bar_length_m * 16.0 / 46.0);
		Place(Item.Bar, Axis, PartRotation(Out, Item.Up), FVector(Control.bar_length_m));
	}
	if (Item.bFlap && Item.Moving != nullptr)
	{
		// The hinged part (simcore::CabinFlap): a lid lifted out of the face about its hinge line, or a lever turned in it.
		const FVector Hinge = L + (Item.Right * Control.flap.hinge_u_m + Item.Up * Control.flap.hinge_v_m) * 100.0 +
							  N * (100.0 * Control.flap.lift_m);
		const double A = FMath::DegreesToRadians(Control.flap.axis_deg);
		const FVector Y0 = Item.Up * FMath::Cos(A) + Item.Right * FMath::Sin(A);
		const FVector X0 = Item.Right * FMath::Cos(A) - Item.Up * FMath::Sin(A);
		const double T = FMath::DegreesToRadians(Control.flap.AngleDeg(Position));
		FVector Y = Y0;
		FVector Z = N;
		if (Control.flap.in_plane)
		{
			Y = Y0 * FMath::Cos(T) - X0 * FMath::Sin(T);
		}
		else
		{
			Y = Y0 * FMath::Cos(T) + N * FMath::Sin(T);
			Z = N * FMath::Cos(T) - Y0 * FMath::Sin(T);
		}
		Place(Item.Moving, Hinge, PartRotation(Z, Y), FVector(1.0));
		for (UStaticMeshComponent* Part : Item.FlapParts)
		{
			Place(Part, Hinge, PartRotation(Z, Y), FVector(1.0));
		}
		return;
	}
	if (Item.bParts && AnimatePart(Panel, Control, *Def, Position, Item))
	{
		return;
	}
	switch (Control.style)
	{
	case simcore::CabinStyle::Toggle:
	{
		if (Item.LookKind == static_cast<uint8>(simcore::CabinLookKind::Button) ||
			Item.LookKind == static_cast<uint8>(simcore::CabinLookKind::LampButton) ||
			Item.LookKind == static_cast<uint8>(simcore::CabinLookKind::HexButton))
		{
			// Drawn as a push-button (e.g. ВЫСОКОЕ ВКЛ.): the cap sits pressed in while the switch is on.
			const double D = (Item.LookWidthM > 0.0 ? Item.LookWidthM : 0.025) * 0.65;
			Place(Item.Moving, L + N * (Position >= 1 ? 1.0 : 1.6), FRotationMatrix::MakeFromZ(N).Rotator(), FVector(D, D, 0.012));
			break;
		}
		// Lever thrown 35 degrees up the face for position 1 ("on"), down for 0.
		const double Face = simcore::CabinLayout::ControlAngleDeg(Control, Def->positions, Position);
		const double A = FMath::DegreesToRadians(Face < 90.0 ? 35.0 : -35.0);
		const FVector Lever = N * FMath::Cos(A) + Item.Up * FMath::Sin(A);
		Place(Item.Moving, L + N * 0.8 + Lever * 1.75, FRotationMatrix::MakeFromZ(Lever).Rotator(), FVector(0.008, 0.008, 0.035));
		break;
	}
	case simcore::CabinStyle::Rotary:
	{
		// Positions spread symmetrically about "up", at most 30 degrees apart.
		const FVector Dir = FaceDirection(Item, simcore::CabinLayout::ControlAngleDeg(Control, Def->positions, Position));
		const double D = Item.LookWidthM > 0.0 ? Item.LookWidthM : 0.03;
		Place(Item.Moving, L + N * 1.0, FRotationMatrix::MakeFromZX(N, Dir).Rotator(), FVector(D, D, 0.02));
		Place(Item.Pointer, L + N * 2.05 + Dir * (30.0 * D), FRotationMatrix::MakeFromXZ(Dir, N).Rotator(),
			FVector(0.47 * D, 0.003, 0.002));
		break;
	}
	case simcore::CabinStyle::Key:
	{
		// No key in position 0; inserted upright; turned a quarter turn clockwise.
		Item.Moving->SetVisibility(Position >= 1);
		const FVector Dir = Position >= 2 ? Item.Right : Item.Up;
		Place(Item.Moving, L + N * 2.0, FRotationMatrix::MakeFromZX(N, Dir).Rotator(), FVector(0.025, 0.005, 0.03));
		break;
	}
	case simcore::CabinStyle::Button:
	{
		const bool bPressed = Position == Item.DrawnPosition || Item.PressedFor > 0.0f;
		const double D = Item.LookWidthM > 0.0 ? 0.65 * Item.LookWidthM : 0.025;
		Place(Item.Moving, L + N * (bPressed ? 1.0 : 1.6), FRotationMatrix::MakeFromZ(N).Rotator(), FVector(D, D, 0.012));
		break;
	}
	case simcore::CabinStyle::Wheel:
	{
		const FVector Dir = FaceDirection(Item, simcore::CabinLayout::WheelAngleDeg(Control, *Def, Panel.GetValue(Control.control_id)));
		const double D = Item.LookWidthM > 0.0 ? Item.LookWidthM : 0.12;
		Place(Item.Moving, L + N * 2.0, FRotationMatrix::MakeFromZX(N, Dir).Rotator(), FVector(D, D, 0.012));
		Place(Item.Pointer, L + N * 4.0 + Dir * (42.0 * D), FRotationMatrix::MakeFromZ(N).Rotator(), FVector(0.012, 0.012, 0.04));
		break;
	}
	case simcore::CabinStyle::Cover:
	{
		// A flap hinged along its top edge, out from the panel by 1.2 times its width (4.5 cm when it has no size of its own,
		// 50 x 70 mm); it swings up 110 degrees when open. Sized to what it guards (PlaceGuards), it hides only that.
		const double W = Item.LookWidthM > 0.0 ? Item.LookWidthM : 0.05;
		const double H = Item.LookHeightM > 0.0 ? Item.LookHeightM : (Item.LookWidthM > 0.0 ? W : 0.07);
		const double Out = Item.LookWidthM > 0.0 ? 120.0 * W : 4.5;
		const double Phi = FMath::DegreesToRadians(Position >= 1 ? 110.0 : 0.0);
		const FVector Hinge = L + Item.Up * (50.0 * H) + N * Out;
		const FVector Down = -Item.Up * FMath::Cos(Phi) + N * FMath::Sin(Phi);
		const FVector FlapNormal = N * FMath::Cos(Phi) + Item.Up * FMath::Sin(Phi);
		Place(Item.Moving, Hinge + Down * (50.0 * H), FRotationMatrix::MakeFromZX(FlapNormal, Item.Right).Rotator(), FVector(W, H, 0.004));
		break;
	}
	}
}

bool USimCabinComponent::AnimatePart(const simcore::ControlPanel& Panel, const simcore::CabinControl& Control,
	const simcore::ControlDef& Def, int32 Position, FSimCabinItem& Item)
{
	const FVector& L = Item.Location;
	const FVector& N = Item.Normal;
	const bool bCap = Item.LookKind == static_cast<uint8>(simcore::CabinLookKind::Button) ||
					  Item.LookKind == static_cast<uint8>(simcore::CabinLookKind::LampButton) ||
					  Item.LookKind == static_cast<uint8>(simcore::CabinLookKind::HexButton);
	switch (Control.style)
	{
	case simcore::CabinStyle::Toggle:
		if (Item.LookKind == static_cast<uint8>(simcore::CabinLookKind::Jack) ||
			Item.LookKind == static_cast<uint8>(simcore::CabinLookKind::Socket))
		{
			// a jack: it doesn't move (the plug is the crewman's)
			Place(Item.Moving, L, PartRotation(N, Item.Up), FVector(Item.LookWidthM > 0.0 ? Item.LookWidthM : 0.016));
			return true;
		}
		if (!bCap)
		{
			// The lever from the bushing's top, thrown 35 degrees up the face for "on", down for "off"; 3 cm long unless
			// its look says (lever_m).
			const double Face = simcore::CabinLayout::ControlAngleDeg(Control, Def.positions, Position);
			const double A = FMath::DegreesToRadians(Face < 90.0 ? 35.0 : -35.0);
			const FVector Lever = N * FMath::Cos(A) + Item.Up * FMath::Sin(A);
			const double Bushing = 100.0 * 0.42 * (Item.LookWidthM > 0.0 ? Item.LookWidthM : 0.016);
			Place(Item.Moving, L + N * Bushing, FRotationMatrix::MakeFromZX(Lever, Item.Right).Rotator(),
				FVector(Item.LeverM > 0.0 ? Item.LeverM : 0.03));
			return true;
		}
		[[fallthrough]];
	case simcore::CabinStyle::Button:
	{
		// The cap in its ring, pushed in while pressed (or, for a switch drawn as a button, while at the drawn button's position).
		const bool bPressed = Position == Item.DrawnPosition || Item.PressedFor > 0.0f;
		const double W = Item.LookWidthM > 0.0 ? Item.LookWidthM : 0.03;
		Place(Item.Moving, L - N * (bPressed ? 10.0 * W : 0.0), PartRotation(N, Item.Up), FVector(W));
		return true;
	}
	case simcore::CabinStyle::Rotary:
	{
		const FVector Dir = FaceDirection(Item, simcore::CabinLayout::ControlAngleDeg(Control, Def.positions, Position));
		const double D = Item.LookWidthM > 0.0 ? Item.LookWidthM : 0.026;
		Place(Item.Moving, L, PartRotation(N, Dir), FVector(D));
		return true;
	}
	case simcore::CabinStyle::Wheel:
	{
		// A potentiometer between its stops (CabinLayout::WheelAngleDeg), a hand wheel round and round.
		const FVector Dir = FaceDirection(Item, simcore::CabinLayout::WheelAngleDeg(Control, Def, Panel.GetValue(Control.control_id)));
		if (KnobPart(static_cast<simcore::CabinLookKind>(Item.LookKind)) != nullptr)
		{
			// A potentiometer's knob on the plate, turned with its value.
			Place(Item.Moving, L, PartRotation(N, Dir), FVector(Item.LookWidthM > 0.0 ? Item.LookWidthM : 0.026));
			return true;
		}
		const double D = Item.LookWidthM > 0.0 ? Item.LookWidthM : 0.12;
		Place(Item.Moving, L + N * 0.5, PartRotation(N, Dir), FVector(D));
		// The crank handle on the rim (the dish's) or the flank (the dome's), 0.4 of the wheel across from its axis: 4.5 cm
		// long, longer on a wheel over 11 cm (the range wheel's 5.4 cm), so a hand has room round the cap.
		Place(Item.Pointer, L + N * (0.5 + 100.0 * 0.21 * D) + Dir * (100.0 * 0.4 * D), PartRotation(N, Dir),
			FVector(FMath::Max(0.045, 0.4 * D)));
		return true;
	}
	default:
		return false;
	}
}

// ---------------------------------------------------------------------------------------------- interaction

int32 USimCabinComponent::GetNumStations() const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	return Layout != nullptr ? static_cast<int32>(Layout->stations.size()) : 0;
}

FString USimCabinComponent::GetStationId(int32 Station) const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	if (Layout == nullptr || Station < 0 || Station >= static_cast<int32>(Layout->stations.size()))
	{
		return FString();
	}
	return ToF(Layout->stations[Station].id);
}

bool USimCabinComponent::GetStationView(int32 Station, FVector& OutLocation, FRotator& OutRotation, FString& OutLabel) const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	if (Layout == nullptr || Station < 0 || Station >= static_cast<int32>(Layout->stations.size()))
	{
		return false;
	}
	const simcore::CabinStation& S = Layout->stations[Station];
	OutLocation = BodyPoint(S.eye_m);
	// Body-frame yaw is clockwise from forward, as Unreal's yaw is from +X.
	OutRotation = FRotator(FMath::RadiansToDegrees(S.pitch_rad), FMath::RadiansToDegrees(S.yaw_rad), 0.0);
	OutLabel = ToF(S.label);
	return true;
}

int32 USimCabinComponent::GetNumDisplays() const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	return Layout != nullptr ? static_cast<int32>(Layout->displays.size()) : 0;
}

bool USimCabinComponent::GetDisplayView(int32 Display, int32& OutStation, FVector& OutCentre, FString& OutLabel) const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	if (Layout == nullptr || Display < 0 || Display >= static_cast<int32>(Layout->displays.size()))
	{
		return false;
	}
	const simcore::CabinDisplay& D = Layout->displays[Display];
	const simcore::CabinPanel& Panel = *Layout->FindPanel(D.panel_id);
	OutStation = INDEX_NONE;
	for (int32 I = 0; I < static_cast<int32>(Layout->stations.size()); ++I)
	{
		if (Layout->stations[I].id == Panel.station)
		{
			OutStation = I;
		}
	}
	OutCentre = BodyPoint(Panel.PointAt(D.u_m, D.v_m));
	OutLabel = ToF(D.label);
	return OutStation != INDEX_NONE;
}

int32 USimCabinComponent::TraceItem(const FVector& WorldStart, const FVector& WorldEnd) const
{
	int32 Position = INDEX_NONE;
	const int32 Direct = TracePick(WorldStart, WorldEnd, false, Position);
	return Direct != INDEX_NONE ? Direct : TracePick(WorldStart, WorldEnd, true, Position);
}

namespace
{
	/** The parts of an item the cabin's traces look at, with the position each sets (INDEX_NONE a plain click): its hits
	 *  if it has any (drawn by nothing; none while the whole cabin is hidden), else what is drawn of it. */
	struct FTracedPart
	{
		UStaticMeshComponent* Part = nullptr;  // LineTraceComponent isn't const
		int32 Position = INDEX_NONE;
	};

	void TracedParts(const FSimCabinItem& It, bool bCabinHidden, TArray<FTracedPart, TInlineAllocator<8>>& Out)
	{
		Out.Reset();
		if (It.Hits.Num() > 0)
		{
			for (int32 K = 0; K < It.Hits.Num() && !bCabinHidden; ++K)
			{
				if (It.Hits[K] != nullptr)
				{
					Out.Add({It.Hits[K].Get(), It.HitPositions.IsValidIndex(K) ? It.HitPositions[K] : INDEX_NONE});
				}
			}
			return;
		}
		for (UStaticMeshComponent* Part : {It.Base.Get(), It.Moving.Get(), It.Pointer.Get()})
		{
			if (Part != nullptr && Part->IsVisible())
			{
				Out.Add({Part, INDEX_NONE});
			}
		}
	}
}

bool USimCabinComponent::HasButton(int32 Item, int32 Position) const
{
	return Position != INDEX_NONE && Items.IsValidIndex(Item) && Items[Item].HitPositions.Contains(Position);
}

int32 USimCabinComponent::TracePick(const FVector& WorldStart, const FVector& WorldEnd, bool bNearMiss, int32& OutPosition) const
{
	OutPosition = INDEX_NONE;
	TArray<FTracedPart, TInlineAllocator<8>> Parts;
	if (!bNearMiss)
	{
		// The nearest hit. A lamp's lens on a control's button, or standing just in front of it, gives way to the control:
		// a click is for what can be worked (СЭП АВАР. ОТКЛ. is pressed on its lamp).
		FCollisionQueryParams Params(SCENE_QUERY_STAT(SimCabinTrace), false);
		double ControlDistance = TNumericLimits<double>::Max();
		double LampDistance = TNumericLimits<double>::Max();
		int32 Control = INDEX_NONE;
		int32 ControlPosition = INDEX_NONE;
		const UStaticMeshComponent* ControlPart = nullptr;
		int32 Lamp = INDEX_NONE;
		for (int32 I = 0; I < Items.Num(); ++I)
		{
			const bool bLamp = !Items[I].LampId.IsEmpty();
			TracedParts(Items[I], bHidden, Parts);
			for (const FTracedPart& P : Parts)
			{
				FHitResult Hit;
				if (!P.Part->LineTraceComponent(Hit, WorldStart, WorldEnd, Params))
				{
					continue;
				}
				if (bLamp && Hit.Distance < LampDistance)
				{
					LampDistance = Hit.Distance;
					Lamp = I;
				}
				else if (!bLamp && Hit.Distance < ControlDistance)
				{
					ControlDistance = Hit.Distance;
					Control = I;
					ControlPosition = P.Position;
					ControlPart = P.Part;
				}
			}
		}
		if (Control != INDEX_NONE && (Lamp == INDEX_NONE || ControlDistance <= LampDistance + LampGiveWayCm))
		{
			const int32 Guard = ShutGuardOver(Control, ControlPart);
			if (Guard != INDEX_NONE)
			{
				return Guard;
			}
			OutPosition = ControlPosition;
			return Control;
		}
		return Lamp;
	}
	// Missed by a hair: a small control is hard to put the cross on exactly (the chest switch's lever is a few millimetres
	// across at arm's length: the owner's campaign, 3 Dec 2026, could not click it). The small part whose centre the line
	// passes nearest, within its own size and about a degree, is taken; the hover names it before the click. Lamps are
	// not: a lamp near the cross would take a click meant for the switch beside it.
	const FVector Line = WorldEnd - WorldStart;
	const double Length = Line.Size();
	const FVector Dir = Length > 0.0 ? Line / Length : FVector::ForwardVector;
	double BestScore = 1.0;
	int32 Best = INDEX_NONE;
	const UStaticMeshComponent* BestPart = nullptr;
	for (int32 I = 0; I < Items.Num(); ++I)
	{
		if (!Items[I].LampId.IsEmpty())
		{
			continue;
		}
		TracedParts(Items[I], bHidden, Parts);
		for (const FTracedPart& P : Parts)
		{
			if (P.Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision || P.Part->Bounds.SphereRadius > SmallPartCm)
			{
				continue;
			}
			const FVector ToCentre = P.Part->Bounds.Origin - WorldStart;
			const double Along = FVector::DotProduct(ToCentre, Dir);
			if (Along <= 0.0 || Along > Length)
			{
				continue;
			}
			const double Off = (ToCentre - Dir * Along).Size();
			const double Score = Off / (P.Part->Bounds.SphereRadius + Along * PickSlackRad);
			if (Score < BestScore)
			{
				BestScore = Score;
				Best = I;
				BestPart = P.Part;
				OutPosition = P.Position;
			}
		}
	}
	const int32 Guard = ShutGuardOver(Best, BestPart);
	if (Guard != INDEX_NONE)
	{
		OutPosition = INDEX_NONE;
		return Guard;
	}
	return Best;
}

int32 USimCabinComponent::ShutGuardOver(int32 Item, const UStaticMeshComponent* Hit) const
{
	// A shut guard over the button the line found takes the click: the hand meets the cover (ПЕРЕДАТЧИК ВКЛ. under its
	// teardrop), and a button's unseen hit stands proud of the face, in front of the cover's own part. Only for a hit
	// (placed in the cabin's frame); a drawn control's shut cover stands in front of it and is found by the line itself.
	const USimWorldSubsystem* Sim = GetSim();
	if (Hit == nullptr || !Items.IsValidIndex(Item) || Items[Item].Hits.Num() == 0 || Sim == nullptr ||
		Sim->GetScenarioRunner() == nullptr)
	{
		return INDEX_NONE;
	}
	const int32 Guard = GetItemGuard(Item);
	if (Guard == INDEX_NONE || Sim->GetScenarioRunner()->Console().panel.Get(ToStd(Items[Guard].ControlId)) >= 1)
	{
		return INDEX_NONE;  // none, or open
	}
	// Over this button: the cover's place within the button's half-width, across the panel (the ОТКЛ. beside it is free).
	const FVector Off = Items[Guard].Location - Hit->GetRelativeLocation();
	const FVector Across = Off - Items[Item].Normal * FVector::DotProduct(Off, Items[Item].Normal);
	return Across.Size() <= 50.0 * Hit->GetRelativeScale3D().X ? Guard : INDEX_NONE;
}

bool USimCabinComponent::TraceBoard(const FVector& WorldStart, const FVector& WorldEnd, FVector2D& OutUvM, double& OutDistanceCm,
	double& OutEastM, double& OutNorthM, double& OutMetresPerBoardM) const
{
	for (const USimCabinDisplayComponent* Display : Displays)
	{
		if (Display != nullptr && Display->GetKind() == simcore::CabinDisplayKind::PlotBoard &&
			Display->RayHit(WorldStart, WorldEnd, OutUvM, OutDistanceCm))
		{
			return Display->BoardGround(OutUvM, OutEastM, OutNorthM, OutMetresPerBoardM);
		}
	}
	return false;
}

bool USimCabinComponent::TraceDocument(const FVector& WorldStart, const FVector& WorldEnd, const FString& Document,
	double& OutDistanceCm) const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	if (Layout == nullptr)
	{
		return false;
	}
	const std::string Want = TCHAR_TO_UTF8(*Document);
	for (const USimCabinDisplayComponent* Display : Displays)
	{
		const int32 I = Display != nullptr ? Display->GetLayoutIndex() : INDEX_NONE;
		FVector2D Uv;
		if (I >= 0 && I < static_cast<int32>(Layout->displays.size()) && Layout->displays[I].kind == simcore::CabinDisplayKind::Document &&
			Layout->displays[I].document == Want && Display->RayHit(WorldStart, WorldEnd, Uv, OutDistanceCm))
		{
			return true;
		}
	}
	return false;
}

bool USimCabinComponent::IsWheel(int32 Item) const
{
	return Items.IsValidIndex(Item) && Items[Item].LampId.IsEmpty() &&
		   Items[Item].Style == static_cast<uint8>(simcore::CabinStyle::Wheel);
}

namespace
{
	// The vehicle's frame (cm, X forward) to the cabin layout's body frame (m, x right, y forward): BodyPoint's inverse.
	simcore::Vec3 ToBody(const FVector& V) { return simcore::Vec3{V.Y / 100.0, V.X / 100.0, V.Z / 100.0}; }
}

bool USimCabinComponent::CanWalk() const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	return Layout != nullptr && !Layout->walk.empty();
}

bool USimCabinComponent::GetStandUpPoint(int32 Station, FVector& OutEye) const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	simcore::Vec3 Up;
	if (Layout == nullptr || Station < 0 || Station >= static_cast<int32>(Layout->stations.size()) ||
		!Layout->StandUpFrom(Layout->stations[Station], Up))
	{
		return false;
	}
	OutEye = BodyPoint(Up);
	return true;
}

FVector USimCabinComponent::WalkStep(const FVector& From, const FVector& To) const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	return Layout != nullptr ? BodyPoint(Layout->WalkStep(ToBody(From), ToBody(To))) : From;
}

int32 USimCabinComponent::SeatNear(const FVector& Eye, double RadiusCm) const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	const simcore::CabinStation* Seat = Layout != nullptr ? Layout->SeatNear(ToBody(Eye), RadiusCm / 100.0) : nullptr;
	return Seat != nullptr ? static_cast<int32>(Seat - Layout->stations.data()) : INDEX_NONE;
}

FString USimCabinComponent::GetWheelWatch(int32 Item) const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	if (!IsWheel(Item) || Layout == nullptr || Items[Item].LayoutIndex < 0 ||
		Items[Item].LayoutIndex >= static_cast<int32>(Layout->controls.size()))
	{
		return FString();
	}
	return ToF(Layout->controls[Items[Item].LayoutIndex].watch);
}

FString USimCabinComponent::GetItemStation(int32 Item) const
{
	const USimWorldSubsystem* Sim = GetSim();
	if (!Items.IsValidIndex(Item) || Items[Item].ControlId.IsEmpty() || Sim == nullptr || Sim->GetScenarioRunner() == nullptr)
	{
		return FString();
	}
	const simcore::ControlDef* Def = Sim->GetScenarioRunner()->Console().panel.Find(ToStd(Items[Item].ControlId));
	return Def != nullptr ? ToF(Def->station) : FString();
}

int32 USimCabinComponent::FindItem(const FString& ControlOrLampId) const
{
	if (ControlOrLampId.IsEmpty())
	{
		return INDEX_NONE;
	}
	for (int32 I = 0; I < Items.Num(); ++I)
	{
		if (Items[I].ControlId == ControlOrLampId || Items[I].LampId == ControlOrLampId)
		{
			return I;
		}
	}
	return INDEX_NONE;
}

bool USimCabinComponent::GetHighlightTarget(const FString& Id, FVector& OutWorld, FString& OutLabel, FVector& OutFacing) const
{
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	if (Layout == nullptr || Id.IsEmpty())
	{
		return false;
	}
	const FTransform& T = GetComponentTransform();
	const int32 Item = FindItem(Id);
	if (Item != INDEX_NONE)
	{
		const FSimCabinItem& It = Items[Item];
		// The middle of what is drawn of it: a guard's flap stands out in front of its button, a lock's lever beside its
		// wheel. Aimed at its place on the panel, the cross would find whatever is in front.
		FBox Drawn(ForceInit);
		for (const UStaticMeshComponent* Part : {It.Base.Get(), It.Moving.Get(), It.Pointer.Get()})
		{
			if (Part != nullptr && Part->IsVisible())
			{
				Drawn += Part->Bounds.GetBox();
			}
		}
		// A control worked by its own buttons is shown by the one to press: the advised position's, else the first that
		// would change it (an in_mesh control without buttons by its hit).
		if (It.Hits.Num() > 0)
		{
			auto* Runner = Sim->GetScenarioRunner();
			const int32 Now = Runner != nullptr ? Runner->Console().panel.Get(ToStd(It.ControlId)) : INDEX_NONE;
			int32 Pick = INDEX_NONE;
			for (int32 K = 0; K < It.Hits.Num() && Pick == INDEX_NONE; ++K)
			{
				if (Id == AdvisedControl && AdvisedPosition != INDEX_NONE && It.HitPositions[K] == AdvisedPosition)
				{
					Pick = K;
				}
			}
			for (int32 K = 0; K < It.Hits.Num() && Pick == INDEX_NONE; ++K)
			{
				if (It.HitPositions[K] == INDEX_NONE || It.HitPositions[K] != Now)
				{
					Pick = K;
				}
			}
			if (Pick != INDEX_NONE && It.Hits[Pick] != nullptr)
			{
				Drawn = It.Hits[Pick]->Bounds.GetBox();
			}
		}
		OutWorld = Drawn.IsValid ? Drawn.GetCenter() : T.TransformPosition(It.Location);
		OutFacing = T.TransformVectorNoScale(It.Normal);
		const simcore::ControlDef* Def = !It.ControlId.IsEmpty() && Sim->GetScenarioRunner() != nullptr
			? Sim->GetScenarioRunner()->Console().panel.Find(ToStd(It.ControlId)) : nullptr;
		OutLabel = Def != nullptr ? ToF(Def->label)
			: (!It.LampId.IsEmpty() && It.LayoutIndex >= 0 && It.LayoutIndex < static_cast<int32>(Layout->lamps.size())
				? ToF(Layout->lamps[It.LayoutIndex].label) : Id);
		return true;
	}
	const std::string Want = ToStd(Id);
	for (const simcore::CabinDisplay& D : Layout->displays)
	{
		if (D.id != Want)
		{
			continue;
		}
		const simcore::CabinPanel* Panel = Layout->FindPanel(D.panel_id);
		if (Panel == nullptr)
		{
			return false;
		}
		OutWorld = T.TransformPosition(BodyPoint(Panel->PointAt(D.u_m, D.v_m)));
		OutFacing = T.TransformVectorNoScale(BodyDir(Panel->Normal()));
		OutLabel = ToF(D.label);
		return true;
	}
	if (const simcore::CabinPanel* Panel = Layout->FindPanel(Want))
	{
		OutWorld = T.TransformPosition(BodyPoint(Panel->centre_m));
		OutFacing = T.TransformVectorNoScale(BodyDir(Panel->Normal()));
		OutLabel = ToF(Panel->label);
		return true;
	}
	return false;
}

int32 USimCabinComponent::GetItemGuard(int32 Item) const
{
	const USimWorldSubsystem* Sim = GetSim();
	if (!Items.IsValidIndex(Item) || Items[Item].ControlId.IsEmpty() || Sim == nullptr || Sim->GetScenarioRunner() == nullptr)
	{
		return INDEX_NONE;
	}
	const simcore::ControlDef* Def = Sim->GetScenarioRunner()->Console().panel.Find(ToStd(Items[Item].ControlId));
	return Def != nullptr && !Def->guard_id.empty() ? FindItem(ToF(Def->guard_id)) : INDEX_NONE;
}

FString USimCabinComponent::DescribeItem(int32 Item) const
{
	const USimWorldSubsystem* Sim = GetSim();
	if (!Items.IsValidIndex(Item) || Sim == nullptr || Sim->GetCabinLayout() == nullptr || Sim->GetScenarioRunner() == nullptr)
	{
		return FString();
	}
	const FSimCabinItem& It = Items[Item];
	const simcore::CabinLayout& Layout = *Sim->GetCabinLayout();
	simcore::ConsoleData& Console = Sim->GetScenarioRunner()->Console();
	if (!It.LampId.IsEmpty())
	{
		const simcore::CabinLamp& Lamp = Layout.lamps[It.LayoutIndex];
		const bool bLit = simcore::CabinLayout::LampLit(Lamp, Console.panel, Console.equipment);
		return FString::Printf(TEXT("%s  (lamp: %s)"), *ToF(Lamp.label), bLit ? TEXT("lit") : TEXT("off"));
	}
	const simcore::ControlDef* Def = Console.panel.Find(ToStd(It.ControlId));
	if (Def == nullptr)
	{
		return It.ControlId;
	}
	FString State;
	if (Def->kind == simcore::ControlKind::Continuous)
	{
		State = FString::Printf(TEXT("%.1f  (drag or scroll to turn)"), Console.panel.GetValue(Def->id));
	}
	else if (Def->kind == simcore::ControlKind::Momentary)
	{
		State = TEXT("push-button");
	}
	else
	{
		const int32 Position = Console.panel.Get(Def->id);
		State = Position >= 0 && Position < static_cast<int32>(Def->position_labels.size())
					? ToF(Def->position_labels[Position])
					: FString::Printf(TEXT("position %d"), Position);
	}
	FString Guard;
	if (!Def->guard_id.empty() && Console.panel.Get(Def->guard_id) < 1)
	{
		const simcore::ControlDef* GuardDef = Console.panel.Find(Def->guard_id);
		const FString GuardName = GuardDef != nullptr ? ToF(GuardDef->label) : ToF(Def->guard_id);
		Guard = Def->kind == simcore::ControlKind::Continuous ? FString::Printf(TEXT("  [closed: %s; right-click to release]"), *GuardName)
															  : FString::Printf(TEXT("  [closed: %s]"), *GuardName);
	}
	return FString::Printf(TEXT("%s: %s%s"), *ToF(Def->label), *State, *Guard);
}

FString USimCabinComponent::DescribeItemAt(int32 Item, int32 Position) const
{
	const FString Text = DescribeItem(Item);
	const USimWorldSubsystem* Sim = GetSim();
	const simcore::CabinLayout* Layout = Sim != nullptr ? Sim->GetCabinLayout() : nullptr;
	if (!HasButton(Item, Position) || Layout == nullptr || Items[Item].LayoutIndex < 0 ||
		Items[Item].LayoutIndex >= static_cast<int32>(Layout->controls.size()))
	{
		return Text;
	}
	const simcore::CabinButton* B = Layout->controls[Items[Item].LayoutIndex].ButtonFor(Position);
	return B != nullptr ? FString::Printf(TEXT("%s  [%s button]"), *Text, *ToF(B->label)) : Text;
}

ESimPlayerActionResult USimCabinComponent::ClickItem(int32 Item, int32 Direction)
{
	return ClickItemAt(Item, Direction, INDEX_NONE);
}

ESimPlayerActionResult USimCabinComponent::ClickItemAt(int32 Item, int32 Direction, int32 Position)
{
	USimWorldSubsystem* Sim = GetSim();
	if (!Items.IsValidIndex(Item) || Items[Item].ControlId.IsEmpty() || IsWheel(Item) || Sim == nullptr ||
		Sim->GetScenarioRunner() == nullptr)
	{
		return ESimPlayerActionResult::Invalid;
	}
	FSimCabinItem& It = Items[Item];
	const simcore::ControlPanel& Panel = Sim->GetScenarioRunner()->Console().panel;
	const simcore::ControlDef* Def = Panel.Find(ToStd(It.ControlId));
	if (Def == nullptr)
	{
		return ESimPlayerActionResult::Invalid;
	}
	const int32 Asked = HasButton(Item, Position) ? Position : INDEX_NONE;
	if (Asked != INDEX_NONE && Panel.Get(Def->id) == Asked)
	{
		return ESimPlayerActionResult::Moved;  // ВКЛ. pressed again with it on: nothing changes, nothing to judge
	}
	const int32 Target = simcore::CabinClickTarget(*Def, Panel.Get(Def->id), Direction, Asked);
	const ESimPlayerActionResult Result = Sim->PlayerSetControl(It.ControlId, Target);
	if (Def->kind == simcore::ControlKind::Momentary && Result != ESimPlayerActionResult::Blocked &&
		Result != ESimPlayerActionResult::NotYet && Result != ESimPlayerActionResult::Invalid)
	{
		It.PressedFor = 0.15f;
	}
	return Result;
}

bool USimCabinComponent::IsSpringLever(int32 Item) const
{
	const USimWorldSubsystem* Sim = GetSim();
	if (!Items.IsValidIndex(Item) || Items[Item].ControlId.IsEmpty() || Sim == nullptr || Sim->GetScenarioRunner() == nullptr)
	{
		return false;
	}
	const simcore::ControlDef* Def = Sim->GetScenarioRunner()->Console().panel.Find(ToStd(Items[Item].ControlId));
	return Def != nullptr && Def->springs_back;
}

void USimCabinComponent::LetGoItem(int32 Item)
{
	USimWorldSubsystem* Sim = GetSim();
	if (!IsSpringLever(Item))
	{
		return;
	}
	const simcore::ControlPanel& Panel = Sim->GetScenarioRunner()->Console().panel;
	const simcore::ControlDef* Def = Panel.Find(ToStd(Items[Item].ControlId));
	if (Panel.Get(Def->id) != Def->initial)
	{
		Sim->PlayerSetControl(Items[Item].ControlId, Def->initial);  // through the same door as the hand that moved it
	}
}

bool USimCabinComponent::TurnWheel(int32 Item, double Turns)
{
	USimWorldSubsystem* Sim = GetSim();
	if (!IsWheel(Item) || Sim == nullptr || Sim->GetCabinLayout() == nullptr)
	{
		return false;
	}
	const simcore::CabinControl& Control = Sim->GetCabinLayout()->controls[Items[Item].LayoutIndex];
	const double Value = Sim->GetWheelValue(Items[Item].ControlId) + Turns * Control.units_per_turn;
	return Sim->PlayerTurnWheel(Items[Item].ControlId, Value);
}
