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
	using FStand=simcore::FieldRecord::Stand;
	// Clip the input triangle to the region on which a particular affine face
	// is the lowest of the five depth limits. This keeps the diagonal seams exact
	// even where the whole excavation lies inside a single coarse triangle.
	double LimitAt(int32 Face,const FVector2D& P)
	{
		switch (Face)
		{
		case 0: return (FStand::half_width+P.X)/FStand::side;
		case 1: return (FStand::half_width-P.X)/FStand::side;
		case 2: return (FStand::half_length+P.Y)/FStand::ramp;
		case 3: return (FStand::half_length-P.Y)/FStand::ramp;
		default: return 1.;
		}
	}
	void DriveFaces(FProcMeshSection& S,const FPolygon& In,const FVector& Down)
	{
		for (int32 Face=0;Face<5;++Face)
		{
			FPolygon Patch=In;
			for (int32 Other=0;Other<5 && Patch.Num()>=3;++Other)
			{
				if (Face==Other) continue;
				FPolygon Next;
				const FCorner* Last=&Patch.Last();
				double D=LimitAt(Face,Last->P)-LimitAt(Other,Last->P);
				for (const auto& C:Patch)
				{
					const double E=LimitAt(Face,C.P)-LimitAt(Other,C.P);
					if ((D<0. && E>0.) || (D>0. && E<0.)) Next.Add(Intersect(*Last,C,D/(D-E)));
					if (E<=0.) Next.Add(C);
					Last=&C;
					D=E;
				}
				Patch=MoveTemp(Next);
			}
			if (Patch.Num()<3) continue;
			for (auto& V:Patch)
			{
				V.V.Position+=Down*FMath::Clamp(LimitAt(Face,V.P),0.,1.);
				V.V.Color=Face==4 ? FColor(89,71,50) : FColor(110,91,62);
			}
			for (int32 J=2;J<Patch.Num();++J)
			{
				FVector Normal=FVector::CrossProduct(Patch[J-1].V.Position-Patch[0].V.Position,
					Patch[J].V.Position-Patch[0].V.Position).GetSafeNormal();
				if (Normal.IsNearlyZero()) continue;
				if (FVector::DotProduct(Normal,Down)>0.) Normal=-Normal;
				for (auto& V:Patch) V.V.Normal=Normal;
				break;
			}
			Emit(S,Patch);
		}
	}
	bool Excavate(const FProcMeshSection& Base, FProcMeshSection& Out, const FTransform& Xf, const simcore::FieldSite& Site,const FStand* Bay)
	{
		Out = Base;
		Out.ProcIndexBuffer.Reset();
		const auto Frame=Bay ? Bay->Frame() : Site.frame;
		const double Width=Bay ? FStand::half_width : 1.65;
		const double Start=Bay ? -FStand::half_length : 4.;
		const double End=Bay ? FStand::half_length : 11.;
		const FVector Down = Xf.InverseTransformVector(FVector(0.,0.,-100.*(Bay ? Bay->Depth() : Site.Depth())));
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
				const auto P=Frame.ToBody(USimWorldSubsystem::UnrealToEnu(Xf.TransformPosition(V.Position)));
				Bounds+=FVector2D(P.x,P.y);
				In.Add(FCorner{V,FVector2D(P.x,P.y)});
			}
			if (Bounds.Max.X<=-Width || Bounds.Min.X>=Width || Bounds.Max.Y<=Start || Bounds.Min.Y>=End)
			{
				Out.ProcIndexBuffer.Append(Idx.GetData()+I,3);
				continue;
			}
			const double Edge[]={Width,Width,-Start,End};
			for (int32 Side=0; Side<4; ++Side)
			{
				FPolygon Kept,Outside;
				Split(In,Side/2,Side%2 ? 1. : -1.,Edge[Side],Kept,Outside);
				Emit(Out,Outside);
				In=MoveTemp(Kept);
			}
			if (In.Num()<3) continue;
			bChanged=true;
			if (Bay) { DriveFaces(Out,In,Down); continue; }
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
	const auto At=USimWorldSubsystem::UnrealToEnu(Where);
	for (const auto& Bay:Stands)
	{
		if ((Bay.point-At).HorizontalLength()>18.) continue;
		const auto B=Bay.Frame().ToBody(At);
		const double Z=Bay.Floor(B.x,B.y);
		if (Z<0.) return 100.*Z;
	}
	if (!Level) return 0.;
	const auto P=Site.frame.ToBody(At);
	return 100.*Site.Floor(P.x,P.y);
}

void FSimFieldGround::Sync(const simcore::FieldSite& Next,const TArray<TObjectPtr<UProceduralMeshComponent>>& Ground,
	const TArray<FStand>& Bays)
{
	const int32 Stage=Next.marked ? FMath::FloorToInt32(Next.Depth()*12./1.85+1.e-6) : 0;
	bool bNew=Level!=Stage || Stands.Num()!=Bays.Num() ||
		(Stage && ((Site.frame.origin-Next.frame.origin).HorizontalLength()>.01 || Site.frame.heading_rad!=Next.frame.heading_rad));
	for (int32 I=0;!bNew && I<Bays.Num();++I)
	{
		const auto& A=Stands[I];
		const auto& B=Bays[I];
		bNew=A.heading!=B.heading || A.Depth()!=B.Depth() || (A.point-B.point).HorizontalLength()>.01;
	}
	if (!bNew) return;
	// Always compose against pristine mesh sections. Multiple cuts may share a tile.
	for (const auto& T:Tiles) if (T.Mesh.IsValid()) T.Mesh->SetProcMeshSection(0,T.Original);
	Tiles.Reset();
	Level=Stage;
	Site=Next;
	Stands=Bays;
	if (Stage) Site.dig_s=120.+1380.*Stage/12.;
	for (UProceduralMeshComponent* Mesh:Ground)
	{
		if (!Mesh) continue;
		const FBox Box=Mesh->Bounds.GetBox();
		const auto* Original=Mesh->GetProcMeshSection(0);
		if (!Original) continue;
		FProcMeshSection Current;
		bool bTouched=false;
		auto Apply=[&](const FStand* Bay)
		{
			const FVector At=USimWorldSubsystem::EnuToUnreal(Bay ? Bay->point : Site.Point(1));
			const double Radius=Bay ? 1800. : 900.;
			if (At.X<Box.Min.X-Radius || At.X>Box.Max.X+Radius || At.Y<Box.Min.Y-Radius || At.Y>Box.Max.Y+Radius) return;
			FProcMeshSection Cut;
			if (!Excavate(bTouched ? Current : *Original,Cut,Mesh->GetComponentTransform(),Site,Bay)) return;
			Current=MoveTemp(Cut);
			bTouched=true;
		};
		if (Stage) Apply(nullptr);
		for (const auto& Bay:Stands) Apply(&Bay);
		if (!bTouched) continue;
		Tiles.Add(FTile{Mesh,*Original});
		Mesh->SetProcMeshSection(0,Current);
	}
	UE_LOG(LogSAM3D,Log,TEXT("Field ground   %d tiles   step %d/12   %d ramps"),Tiles.Num(),Stage,Stands.Num());
}
