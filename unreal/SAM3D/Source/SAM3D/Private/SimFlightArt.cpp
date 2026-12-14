#include "SimFlightArt.h"
#include "SimEditorScripting.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "ProceduralMeshComponent.h"

namespace SimFlightArt
{
	// Main and tail discs in the imported coordinate frame, centimetres.
	struct FRotor
	{
		FName Name;
		FVector Hub, Tail;
		double Tilt;
	};
	static const FRotor Rotors[] = {
		{TEXT("SM_SF_Mi24"), {167,63,147}, {-754,11,159}, .064},
		{TEXT("SM_SF_Mi8"), {416,-46,162}, {-753,-103,158}, .035},
		{TEXT("SM_SF_Mi2"), {286,-3,126}, {-478,30,81}, .08},
		{TEXT("SM_SF_AH1"), {229,0,164}, {-550,56,53}, 0},
		{TEXT("SM_SF_UH1"), {280,0,200}, {-525,-36,154}, .03},
		{TEXT("SM_SF_Alouette3"), {199,-47,96}, {-417,-68,15}, 0}
	};

	// Half span and trailing edge X,Z at 40% and 94% of half span. Coordinates
	// sampled from each flight mesh, in metres. Tail height and inner span limit keep the moving tail clear of the exhausts.
	struct FWing
	{
		FName Name;
		double Span, X0, Z0, X1, Z1, TailHeight, TailRoot;
	};
	static const FWing Wings[] = {
		{TEXT("SM_SF_MiG21"),3.54,-3.1,-.5,-3.1,-.5,-0.37,0.18},
		{TEXT("SM_SF_MiG23MLD"),3.77,-4.5,.5,-6.45,.3,0.21,0.16},
		{TEXT("SM_SF_MiG27"),7.04,-2.9,.5,-3,.3,0.51,0.14},
		{TEXT("SM_SF_MiG25"),6.6,-6.3,.1,-6.9,-.1,-0.52,0.29},
		{TEXT("SM_SF_Su24"),8.1,-4.4,.5,-4.4,.5,0.4,0.18},
		{TEXT("SM_SF_Su25"),7.2,-2.3,0,-2.3,-.1,0.18,0.14},
		{TEXT("SM_SF_Su17"),5,-3.9,-.3,-6.75,-.4,-0.23,0.18},
		{TEXT("SM_SF_Yak28P"),5.8,-3.1,-.3,-6.2,-.75,1.02,0.14},
		{TEXT("SM_SF_An2"),9.05,.8,1.2,.7,1.4,1.33,0.15},
		{TEXT("SM_SF_L39"),5,-1.8,-.5,-1.4,-.4,0.45,0.17},
		{TEXT("SM_SF_An24"),14.8,.3,1.1,.6,.9,2.1,0.15},
		{TEXT("SM_SF_Il18"),18.72,-.9,.1,.4,.9,1.2,0.14},
		{TEXT("SM_SF_A50"),25.1,-1,.5,-5.2,-.3,8.87,0.13},
		{TEXT("SM_SF_F4"),5.9,-4.1,-.2,-4.9,.1,-0.21,0.24},
		{TEXT("SM_SF_F16"),4.58,-3.5,0,-3.5,0,-0.25,0.2},
		{TEXT("SM_SF_F111"),9.4,-3.8,.4,-4.1,.1,0.15,0.17},
		{TEXT("SM_SF_Tornado"),6.9,-2.15,.2,-3.1,-.1,-0.28,0.19},
		{TEXT("SM_SF_A10"),8.84,-1.8,.3,-1.5,.8,0.45,0.15},
		{TEXT("SM_SF_F15"),6.62,-5.3,.1,-5.6,0,-0.27,0.27},
		{TEXT("SM_SF_E3"),22.3,-3.5,-2.3,-9.5,-1,-0.05,0.14},
		{TEXT("SM_SF_KC135R"),22.2,-1.7,-.6,-7.2,.8,1.68,0.14},
		{TEXT("SM_SF_J35"),4.7,-5.2,-.4,-5.2,-.4}
	};

	// Weld UV seams for island classification alone. The render buffers keep the seams.
	struct FIslands
	{
		TArray<int32> Parent;
		TMap<int32,FBox> Boxes;
		int32 Root(int32 I)
		{
			while (Parent[I] != I) { Parent[I] = Parent[Parent[I]]; I = Parent[I]; }
			return I;
		}
		FIslands(const FStaticMeshLODResources& Lod)
		{
			const auto& Positions = Lod.VertexBuffers.PositionVertexBuffer;
			TMap<FIntVector,int32> Seen;
			for (uint32 I=0; I<Positions.GetNumVertices(); ++I)
			{
				const FVector P(Positions.VertexPosition(I));
				const FIntVector Key = FIntVector(FMath::RoundToInt(P.X*100.),FMath::RoundToInt(P.Y*100.),FMath::RoundToInt(P.Z*100.));
				Parent.Add(Seen.FindOrAdd(Key, static_cast<int32>(I)));
			}
			const auto Indices = Lod.IndexBuffer.GetArrayView();
			for (int32 I=0; I<Indices.Num(); I+=3)
			{
				const int32 A = Root(Indices[I]);
				Parent[Root(Indices[I+1])] = A;
				Parent[Root(Indices[I+2])] = A;
			}
			for (int32 I=0; I<Parent.Num(); ++I)
			{
				Boxes.FindOrAdd(Root(I),FBox(ForceInit)) += FVector(Positions.VertexPosition(I));
			}
		}
	};
}

FSimFlightArt::FSimFlightArt(UStaticMeshComponent* Source) : Original(Source)
{
	using namespace SimFlightArt;
	UStaticMesh* Asset = Source->GetStaticMesh();
	if (!Asset || !Asset->GetRenderData() || Asset->GetRenderData()->LODResources.IsEmpty()) return;
#if !WITH_EDITOR
	if (!Asset->bAllowCPUAccess) return;
#endif
	const FName Name = Asset->GetFName();
	const FRotor* Rotor = nullptr;
	const FWing* Wing = nullptr;
	for (const auto& R : Rotors) if (R.Name == Name) Rotor = &R;
	for (const auto& W : Wings) if (W.Name == Name) Wing = &W;
	if (!Rotor && !Wing) return;
	bDelta = Name == TEXT("SM_SF_J35");
	const auto& Lod = Asset->GetRenderData()->LODResources[0];
	const auto& Buffers = Lod.VertexBuffers;
	if (!Buffers.PositionVertexBuffer.GetNumVertices() || !Lod.IndexBuffer.GetNumIndices()) return;
	const auto Indices = Lod.IndexBuffer.GetArrayView();
	TArray<UProceduralMeshComponent*> Parts;
	auto MakePart = [&]()
	{
		auto* Part = NewObject<UProceduralMeshComponent>(Source);
		Part->SetupAttachment(Source);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetGenerateOverlapEvents(false);
		Parts.Add(Part);
		return Part;
	};
	Body = MakePart();
	auto SpinPart = [&](FVector Pivot, FVector Axis, double Rate)
	{
		Spinners.Add(FMoving{MakePart(), Pivot, Axis.GetSafeNormal(), Rate});
	};
	if (Rotor)
	{
		SpinPart(Rotor->Hub, FVector(Rotor->Tilt,0,1), 20);
		SpinPart(Rotor->Tail, FVector::RightVector, -69);
		if (Name == TEXT("SM_SF_Mi24")) SpinPart({660,61,-166}, FVector::ForwardVector, 0);
		if (Name == TEXT("SM_SF_AH1")) SpinPart({655,-1,-150}, FVector::ForwardVector, 0);
	}
	else if (Name == TEXT("SM_SF_An2")) SpinPart({599,0,-18}, FVector::ForwardVector, 58);
	else if (Name == TEXT("SM_SF_An24") || Name == TEXT("SM_SF_Il18"))
	{
		for (int32 Side : {-1,1})
		{
			if (Name == TEXT("SM_SF_An24")) SpinPart({617,393.*Side,85},FVector::ForwardVector,57);
			else
			{
				SpinPart({721,449.*Side,61},FVector::ForwardVector,54);
				SpinPart({631,910.*Side,94},FVector::ForwardVector,54);
			}
		}
	}
	TArray<int32> Group;
	Group.Init(0, Buffers.PositionVertexBuffer.GetNumVertices());
	if (!Spinners.IsEmpty())
	{
		FIslands Islands(Lod);
		for (int32 I=0; I<Group.Num(); ++I)
		{
			const FBox& B = Islands.Boxes.FindChecked(Islands.Root(I));
			const FVector Size = B.GetSize(), C = B.GetCenter();
			if (Rotor)
			{
				if (Size.GetMax()>300 && Size.Z<110 && B.Min.Z>45 && FMath::Abs(C.Z-Rotor->Hub.Z)<40) Group[I]=1;
				else if (Size.Y<25 && Size.GetMax()>45 && FMath::Abs(C.Y-Rotor->Tail.Y)<9 &&
					FMath::Abs(C.X-Rotor->Tail.X)<115 && FMath::Abs(C.Z-Rotor->Tail.Z)<115) Group[I]=2;
				else if (Spinners.Num()==3 && B.Min.X>650 && FMath::Abs(C.Y-Spinners[2].Pivot.Y)<10 &&
					FMath::Abs(C.Z-Spinners[2].Pivot.Z)<9 && Size.Z<20) Group[I]=3;
			}
			else if (Size.X<40 && Size.GetMax()>95)
			{
				for (int32 K=0; K<Spinners.Num(); ++K)
				{
					const FVector D = C-Spinners[K].Pivot;
					if (FMath::Abs(D.X)<18 && D.Size()<170) Group[I]=K+1;
				}
			}
		}
	}
	const double Half = Asset->GetBoundingBox().GetExtent().X;
	for (const auto& Section : Lod.Sections)
	{
		for (int32 K=0; K<Parts.Num(); ++K)
		{
			FSkin Skin;
			TArray<int32> Faces;
			TArray<FVector> Normals;
			TArray<FVector2D> UV;
			TArray<FProcMeshTangent> Tangents;
			TArray<FColor> Colours;
			TMap<uint32,int32> Remap;
			for (uint32 T=0; T<Section.NumTriangles; ++T)
			{
				const uint32 Base = Section.FirstIndex + T*3;
				if (Group[Indices[Base]] != K) continue;
				for (uint32 J=Base; J<Base+3; ++J)
				{
					const uint32 I = Indices[J];
					if (const int32* Old = Remap.Find(I)) { Faces.Add(*Old); continue; }
					const FVector P(Buffers.PositionVertexBuffer.VertexPosition(I));
					const int32 V = Skin.Points.Add(P);
					Remap.Add(I,V);
					Faces.Add(V);
					const auto& VB = Buffers.StaticMeshVertexBuffer;
					const FVector N(VB.VertexTangentZ(I)), X(VB.VertexTangentX(I)), Y(VB.VertexTangentY(I));
					Normals.Add(N);
					Tangents.Emplace(X, ((N ^ X) | Y)<0);
					UV.Add(VB.GetNumTexCoords() ? FVector2D(VB.GetVertexUV(I,0)) : FVector2D::ZeroVector);
					if (Buffers.ColorVertexBuffer.GetNumVertices()) Colours.Add(Buffers.ColorVertexBuffer.VertexColor(I));
					if (!Wing || K) continue;
					const double Span = Wing->Span*100, Side = FMath::Abs(P.Y)/Span;
					const double Alpha = (Side-.4)/.54;
					const double Edge = 100*FMath::Lerp(Wing->X0,Wing->X1,Alpha);
					const double Height = 100*FMath::Lerp(Wing->Z0,Wing->Z1,Alpha);
					const double Hinge = Edge + FMath::Clamp(.078*Span,32.,135.);
					if (Side>.33 && Side<=1.005 && P.X<Hinge && P.X>Edge-.055*Span && FMath::Abs(P.Z-Height)<.035*Span+9)
					{
						const int32 Control = Side<.65 ? 0 : (P.Y<0 ? 1 : 2);
						Skin.Bends.Add({V,P,{Hinge,P.Y,Height},FVector::RightVector,N,Control});
					}
					else if (Name != TEXT("SM_SF_J35") && P.X<-.77*Half && Side>Wing->TailRoot && Side<.64 &&
						FMath::Abs(P.Z-100*Wing->TailHeight)<.018*Span+9)
						Skin.Bends.Add({V,P,{-.77*Half,P.Y,P.Z},FVector::RightVector,N,3});
					else if (P.X<-.74*Half && P.Z>.16*Half && Side<.38)
						Skin.Bends.Add({V,P,{-.74*Half,P.Y,P.Z},FVector::UpVector,N,4});
				}
			}
			if (Faces.IsEmpty()) continue;
			auto* Part = Parts[K];
			Skin.Section = Part->GetNumSections();
			Part->CreateMeshSection(Skin.Section,Skin.Points,Faces,Normals,UV,Colours,Tangents,false);
			Part->SetMaterial(Skin.Section,Source->GetMaterial(Section.MaterialIndex));
			if (!Skin.Bends.IsEmpty())
			{
				Skin.Normals = MoveTemp(Normals);
				Skins.Add(MoveTemp(Skin));
			}
		}
	}
	if (Source->IsRegistered()) for (auto* Part : Parts) Part->RegisterComponent();
	Source->SetVisibility(false,false);
}

FSimFlightArt::~FSimFlightArt()
{
	if (Original.IsValid()) Original->SetVisibility(true,false);
	if (Body.IsValid()) Body->DestroyComponent();
	for (const auto& S : Spinners) if (S.Mesh.IsValid()) S.Mesh->DestroyComponent();
}

void FSimFlightArt::Update(double Time, double Speed, FRotator Pose, bool bFiring)
{
	if (!Body.IsValid()) return;
	const double Dt = Time-LastTime;
	if (LastTime>=0 && Dt>=0 && Dt<1./60.) return;
	const bool bReset = LastTime<0 || Dt<=0 || Dt>.5;
	const double Blend = bReset ? 1. : 1.-FMath::Exp(-6.*Dt);
	const FRotator Delta = (Pose-LastPose).GetNormalized();
	LastPose=Pose;
	LastTime=Time;
	Turn = FMath::Lerp(Turn,bReset ? 0. : FMath::Clamp(Delta.Yaw/Dt/18.,-1.,1.),Blend);
	Pitch = FMath::Lerp(Pitch,bReset ? 0. : FMath::Clamp(Delta.Pitch/Dt/12.,-1.,1.),Blend);
	Flap = FMath::Lerp(Flap,FMath::Clamp((122.-Speed)/55.,0.,1.),Blend*.5);
	if (bFiring && !bReset) Spin=FMath::Fmod(Spin+Dt*38.,2.*PI);
	for (const auto& S : Spinners)
	{
		if (!S.Mesh.IsValid()) continue;
		const FQuat Q(S.Axis,S.Rate==0 ? Spin : FMath::Fmod(Time*S.Rate,2.*PI));
		S.Mesh->SetRelativeLocationAndRotation(S.Pivot-Q.RotateVector(S.Pivot),Q);
	}
	const FVector Controls(Turn,Pitch,Flap);
	if (Controls.Equals(LastControls,.002)) return;
	LastControls = Controls;
	const double Elevon = bDelta ? .14*Pitch : 0.;
	const double Angles[] = {-.32*Flap+Elevon, -.17*Turn+Elevon, .17*Turn+Elevon, .17*Pitch, -.15*Turn};
	for (FSkin& Skin : Skins)
	{
		for (const auto& B : Skin.Bends)
		{
			const FQuat Rotation(B.Axis,Angles[B.Control]);
			Skin.Points[B.Index] = B.Hinge + Rotation.RotateVector(B.Position-B.Hinge);
			Skin.Normals[B.Index] = Rotation.RotateVector(B.RestNormal);
		}
		Body->UpdateMeshSection(Skin.Section,Skin.Points,Skin.Normals, {}, {}, {});
	}
}


FString USimEditorScripting::CheckFlightArt(UStaticMesh* Mesh)
{
#if WITH_EDITOR
	if (!Mesh || !Mesh->GetRenderData()) return TEXT("Missing render data");
	auto* Source = NewObject<UStaticMeshComponent>();
	Source->SetStaticMesh(Mesh);
	FSimFlightArt Art(Source);
	if (!Art.Body.IsValid()) return TEXT("No body");
	Art.Update(1., 200., FRotator::ZeroRotator, false);
	Art.Update(1.1, 70., FRotator(2,3,0), true);
	int32 Counts[5] = {};
	for (const auto& Skin : Art.Skins)
		for (const auto& Bend : Skin.Bends)
			if (!Skin.Points[Bend.Index].Equals(Bend.Position,.001)) ++Counts[Bend.Control];
	auto Triangles = [](UProceduralMeshComponent* Part)
	{
		int32 Total = 0;
		for (int32 I=0; I<Part->GetNumSections(); ++I)
			Total += Part->GetProcMeshSection(I)->ProcIndexBuffer.Num()/3;
		return Total;
	};
	int32 Total = Triangles(Art.Body.Get());
	FString Result = FString::Printf(TEXT("controls=%d,%d,%d,%d,%d spin="),Counts[0],Counts[1],Counts[2],Counts[3],Counts[4]);
	for (const auto& S : Art.Spinners)
	{
		const int32 N = Triangles(S.Mesh.Get());
		Total += N;
		Result += FString::Printf(TEXT("%d,"), S.Mesh->GetRelativeRotation().IsNearlyZero() ? 0 : N);
	}
	return Result + FString::Printf(TEXT(" faces=%d/%d"),Total,Mesh->GetRenderData()->LODResources[0].GetNumTriangles());
#else
	return FString();
#endif
}
