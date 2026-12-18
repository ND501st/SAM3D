#include "SimFieldGround.h"
#include "SimWorldSubsystem.h"
#include "SAM3D.h"

namespace
{
	// Clip only intersecting source triangles in site space. Interpolate all texture
	// channels so the lip stays continuous with the undisturbed ground.
	struct FCorner
	{
		FProcMeshVertex V;
		FVector2D P;
	};
	using FPolygon = TArray<FCorner,TInlineAllocator<10>>;
	FCorner Intersect(const FCorner& A, const FCorner& B, double T)
	{
		FCorner C = A;
		C.P = FMath::Lerp(A.P,B.P,T);
		C.V.Position = FMath::Lerp(A.V.Position,B.V.Position,T);
		C.V.Normal = FMath::Lerp(A.V.Normal,B.V.Normal,T).GetSafeNormal();
		C.V.UV0 = FMath::Lerp(A.V.UV0,B.V.UV0,T);
		C.V.UV1 = FMath::Lerp(A.V.UV1,B.V.UV1,T);
		C.V.UV2 = FMath::Lerp(A.V.UV2,B.V.UV2,T);
		C.V.UV3 = FMath::Lerp(A.V.UV3,B.V.UV3,T);
		C.V.Color = FMath::Lerp(FLinearColor(A.V.Color),FLinearColor(B.V.Color),float(T)).ToFColor(true);
		return C;
	}
	void Split(const FPolygon& In, int32 Axis, double Sign, double Limit, FPolygon& Keep, FPolygon& Rest)
	{
		if (In.IsEmpty()) return;
		const FCorner* Last = &In.Last();
		double D = Sign*Last->P[Axis]-Limit;
		for (const FCorner& C : In)
		{
			const double E = Sign*C.P[Axis]-Limit;
			if ((D < 0. && E > 0.) || (D > 0. && E < 0.))
			{
				const FCorner Mid = Intersect(*Last,C,D/(D-E));
				Keep.Add(Mid);
				Rest.Add(Mid);
			}
			if (E <= 0.) Keep.Add(C);
			if (E >= 0.) Rest.Add(C);
			D = E;
			Last = &C;
		}
	}
	void Emit(FProcMeshSection& S, const FPolygon& Poly)
	{
		if (Poly.Num() < 3) return;
		const int32 First = S.ProcVertexBuffer.Num();
		for (const auto& C : Poly)
		{
			S.ProcVertexBuffer.Add(C.V);
			S.SectionLocalBox += C.V.Position;
		}
		for (int32 I=2; I<Poly.Num(); ++I)
		{
			const FVector N = FVector::CrossProduct(Poly[I-1].V.Position-Poly[0].V.Position,Poly[I].V.Position-Poly[0].V.Position);
			if (N.SizeSquared() < .0001) continue;
			S.ProcIndexBuffer.Add(First);
			S.ProcIndexBuffer.Add(First+I-1);
			S.ProcIndexBuffer.Add(First+I);
		}
	}
	void Lower(FProcMeshSection& S, FPolygon& In, const FVector& Down)
	{
		if (In.Num()<3) return;
		FPolygon Floor = In;
		for (auto& V : Floor)
		{
			V.V.Position += Down*FMath::Clamp((V.P.Y-4.)/3.5,0.,1.);
			V.V.Color = FColor(94,72,49);
		}
		Emit(S,Floor);
		for (int32 I=0; I<In.Num(); ++I)
		{
			const int32 J=(I+1)%In.Num();
			const auto& A=In[I].P;
			const auto& B=In[J].P;
			if (!((FMath::Abs(FMath::Abs(A.X)-1.65)<1.e-5 && FMath::Abs(A.X-B.X)<1.e-5)
				|| (FMath::Abs(A.Y-11.)<1.e-5 && FMath::Abs(B.Y-11.)<1.e-5))) continue;
			FPolygon Wall{In[I],In[J],Floor[J],Floor[I]};
			const FVector Normal=FVector::CrossProduct(Down,In[J].V.Position-In[I].V.Position).GetSafeNormal();
			for (auto& V : Wall) V.V.Normal=Normal;
			Emit(S,Wall);
			FPolygon Reverse{Wall[3],Wall[2],Wall[1],Wall[0]};
			for (auto& V : Reverse) V.V.Normal=-Normal;
			Emit(S,Reverse);
		}
	}
	bool Excavate(const FProcMeshSection& Base, FProcMeshSection& Out, const FTransform& Xf, const simcore::FieldSite& Site)
	{
		Out = Base;
		Out.ProcIndexBuffer.Reset();
		const FVector Down = Xf.InverseTransformVector(FVector(0.,0.,-100.*Site.Depth()));
		const auto& Idx = Base.ProcIndexBuffer;
		const auto& Vert = Base.ProcVertexBuffer;
		bool bChanged=false;
		for (int32 I=0; I+2<Idx.Num(); I+=3)
		{
			FPolygon In;
			FBox2D Bounds(ForceInit);
			for (int32 K=0; K<3; ++K)
			{
				const auto& V=Vert[Idx[I+K]];
				const auto P=Site.frame.ToBody(USimWorldSubsystem::UnrealToEnu(Xf.TransformPosition(V.Position)));
				Bounds+=FVector2D(P.x,P.y);
				In.Add(FCorner{V,FVector2D(P.x,P.y)});
			}
			if (Bounds.Max.X<=-1.65 || Bounds.Min.X>=1.65 || Bounds.Max.Y<=4. || Bounds.Min.Y>=11.)
			{
				Out.ProcIndexBuffer.Append(Idx.GetData()+I,3);
				continue;
			}
			const double Edge[]={1.65,1.65,-4.,11.};
			for (int32 Side=0; Side<4; ++Side)
			{
				FPolygon Kept,Outside;
				Split(In,Side/2,Side%2 ? 1. : -1.,Edge[Side],Kept,Outside);
				Emit(Out,Outside);
				In=MoveTemp(Kept);
			}
			if (In.Num()<3) continue;
			bChanged=true;
			FPolygon Ramp,Floor;
			Split(In,1,1.,7.5,Ramp,Floor);
			Lower(Out,Ramp,Down);
			Lower(Out,Floor,Down);
		}
		return bChanged;
	}
}

double FSimFieldGround::Offset(const FVector& Where) const
{
	if (Tiles.IsEmpty()) return 0.;
	const auto P=Site.frame.ToBody(USimWorldSubsystem::UnrealToEnu(Where));
	return 100.*Site.Floor(P.x,P.y);
}

void FSimFieldGround::Sync(const simcore::FieldSite& Next, const TArray<TObjectPtr<UProceduralMeshComponent>>& Ground)
{
	const int32 Stage = Next.marked ? FMath::FloorToInt32(Next.Depth()*12./1.85+1.e-6) : 0;
	const bool bNew = (Site.frame.origin-Next.frame.origin).HorizontalLength()>.01 ||
		Site.frame.heading_rad!=Next.frame.heading_rad;
	if (!bNew && Level==Stage) return;
	if (bNew || !Stage)
	{
		for (const auto& T : Tiles) if (T.Mesh.IsValid()) T.Mesh->SetProcMeshSection(0,T.Original);
		Tiles.Reset();
	}
	Site=Next;
	Level=Stage;
	if (!Stage) return;
	Site.dig_s=120.+1380.*Stage/12.;
	if (Tiles.IsEmpty())
	{
		const FVector At = USimWorldSubsystem::EnuToUnreal(Site.Point(1));
		for (UProceduralMeshComponent* Mesh : Ground)
		{
			if (!Mesh) continue;
			const FBox Box=Mesh->Bounds.GetBox().ExpandBy(560.);
			if (At.X<Box.Min.X || At.X>Box.Max.X || At.Y<Box.Min.Y || At.Y>Box.Max.Y) continue;
			const auto* Original=Mesh->GetProcMeshSection(0);
			FProcMeshSection Cut;
			if (!Original || !Excavate(*Original,Cut,Mesh->GetComponentTransform(),Site)) continue;
			Tiles.Add(FTile{Mesh,*Original});
			Mesh->SetProcMeshSection(0,Cut);
		}
	}
	else for (const auto& T : Tiles) if (auto* Mesh=T.Mesh.Get())
	{
		FProcMeshSection Cut;
		if (Excavate(T.Original,Cut,Mesh->GetComponentTransform(),Site)) Mesh->SetProcMeshSection(0,Cut);
	}
	UE_LOG(LogSAM3D,Log,TEXT("Field ground   %d tiles   step %d/12"),Tiles.Num(),Stage);
}
