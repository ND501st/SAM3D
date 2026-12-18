#pragma once
#include "Components/StaticMeshComponent.h"
#include "SimBasicModels.h"

// Attached EOV-4421, an original procedural stand-in. Local +X points to
// the bonnet. The truck backs in and the power unit sits behind the cab.
// This is visual articulation only. Time, fuel and work live in FieldParty.
struct FSimFieldPlant
{
	using Shape = simcore::scenery::Shape;
	static void Build(USceneComponent* Root)
	{
		const TCHAR* Green=TEXT("#484F32");
		const TCHAR* Shade=TEXT("#303724");
		const TCHAR* Edge=TEXT("#6A714A");
		const TCHAR* Tyre=TEXT("#212220");
		const TCHAR* Glass=TEXT("#23333B");
		const TCHAR* Steel=TEXT("#5A5951");
		const TCHAR* Chrome=TEXT("#979484");
		auto Piece=[Root](FVector At,FVector Size,const TCHAR* Paint,FRotator R=FRotator::ZeroRotator,Shape Form=Shape::Box)
		{
			auto* C=NewObject<UStaticMeshComponent>(Root->GetOwner());
			C->SetupAttachment(Root);
			C->SetStaticMesh(FSimBasicModels::ShapeMesh(Form));
			C->SetMaterial(0,FSimBasicModels::ColourMaterial(FString(Paint)));
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetGenerateOverlapEvents(false);
			C->SetRelativeLocationAndRotation(At*100.,R);
			C->SetRelativeScale3D(Size);
			C->RegisterComponent();
			return C;
		};
		// Separate axle hubs, tread blocks, fuel tank, steps, mudguards and side mirrors.
		Piece({0,0,.98},{7.9,.95,.32},Shade);
		Piece({-1.52,0,1.33},{4.92,2.56,.24},Green);
		for (double X : {-2.98,-1.52,2.58})
		{
			Piece({X,0,.62},{.25,2.25,.25},Tyre);
			for (double Side : {-1.,1.})
			{
				const FVector Hub(X,Side*1.04,.65);
				const FRotator Axle(0.,0.,90.);
				Piece(Hub,{1.27,1.27,.5},Tyre,Axle,Shape::Cylinder);
				Piece(Hub+FVector(0.,Side*.25,0.),{.71,.71,.08},Green,Axle,Shape::Cylinder);
				Piece(Hub+FVector(0.,Side*.30,0.),{.37,.37,.12},Shade,Axle,Shape::Cylinder);
				for (int32 K=0; K<22; ++K)
				{
					const double T=K*2.*UE_PI/22.;
					Piece(Hub+FVector(.64*FMath::Sin(T),0.,.64*FMath::Cos(T)),{.10,.515,.054},
						TEXT("#282925"), FRotator(-K*360./22.,K%2 ? 12. : -12.,0.));
				}
			}
		}
		Piece({2.93,0,1.72},{1.94,1.28,.91},Green);
		Piece({2.93,0,2.19},{2.01,1.35,.08},Edge);
		Piece({3.925,0,1.72},{.07,1.21,.82},Tyre);
		for (int32 I=-7; I<=7; ++I) Piece({3.97,I*.076,1.72},{.035,.027,.79},Edge);
		Piece({4.,0,.91},{.27,2.66,.31},Shade);
		Piece({1.29,0,1.64},{1.49,2.17,.94},Green);
		Piece({1.29,0,2.44},{1.38,2.07,.72},Glass);
		Piece({1.29,0,2.84},{1.56,2.24,.12},Green);
		Piece({2.,0,2.42},{.065,.054,.74},Green);
		for (double Side : {-1.,1.})
		{
			Piece({2.88,.98*Side,1.41},{1.9,.72,.13},Green);
			Piece({3.76,.96*Side,1.60},{.20,.32,.30},Shade);
			Piece({3.89,.96*Side,1.61},{.22,.22,.06},TEXT("#D6CAB0"),FRotator(90.,0.,0.),Shape::Cylinder);
			Piece({-.45,.85*Side,.93},{1.1,.52,.53},Green);
			Piece({1.21,1.13*Side,.91},{1.4,.44,.08},Steel);
			for (double X : {.62,1.96}) Piece({X,Side*1.04,2.43},{.09,.09,.75},Green);
			Piece({1.21,Side*1.09,1.73},{1.15,.05,.71},Shade);
			Piece({1.21,Side*1.12,1.73},{1.09,.02,.64},Green);
			Piece({.87,Side*1.14,1.93},{.17,.05,.04},Steel);
			Piece({1.94,Side*1.27,2.59},{.04,.53,.035},Shade);
			Piece({1.92,Side*1.51,2.48},{.09,.14,.29},Tyre);
			Piece({-3.79,Side*1.15,1.09},{.20,.26,.87},Shade);
			Piece({-3.91,Side*1.15,1.09},{.065,.28,.18},Steel);
			Piece({-3.93,Side*1.15,1.47},{.06,.28,.06},Steel);
			Piece({-3.79,Side*1.15,.43},{.14,.15,.56},Chrome)->ComponentTags.Add(TEXT("Ram"));
			Piece({-3.79,Side*1.15,.08},{.55,.44,.12},Steel)->ComponentTags.Add(TEXT("Foot"));
			Piece({-3.99,Side*1.02,1.36},{.06,.22,.10},TEXT("#80361D"));
		}
		Piece({-2.,0,1.53},{1.89,1.89,.25},Tyre,FRotator::ZeroRotator,Shape::Cylinder);
		Piece({-1.49,0,1.83},{3.75,2.38,.43},Green);
		Piece({-.86,-.18,2.36},{2.28,1.97,.93},Green);
		for(int32 I=0; I<10; ++I) Piece({-1.55+.106*I,-1.174,2.38},{.048,.032,.58},Shade);
		Piece({-2.74, .77,2.52},{1.43,.92,1.71},Green);
		for (double Side : {-1.,1.}) Piece({-2.74,.77+.464*Side,2.82},{1.22,.022,.86},Glass);
		Piece({-3.462,.77,2.81},{.035,.81,.98},Shade);
		Piece({-3.482,.77,2.81},{.018,.744,.91},Glass);
		Piece({-3.51,.77,3.33},{.18,.98,.045},Shade);
		Piece({-3.503,.77,2.58},{.018,.78,.042},Green);
		Piece({-3.505,.67,2.86},{.016,.018,.61},Tyre,FRotator(0,0,-25.));
		Piece({-3.497,.73,2.43},{.06,.071,.07},Shade);
		for (double Y : {.416,1.123})
		{
			Piece({-3.53,Y,2.16},{.031,.031,.41},Steel);
			for (double Z : {1.96,2.345}) Piece({-3.475,Y,Z},{.13,.038,.038},Shade);
		}
		Piece({-3.51,.755,2.0},{.108,.52,.048},Shade);
		Piece({-3.495,.77,1.81},{.15,.62,.06},Steel);
		for (double Y : {-1.05,-.86,-.67,-.48,-.29,-.10,.09,.28,.47,.66,.85,1.04})
			Piece({-3.39,Y,1.84},{.046,.09,.078},Shade);
		for (double Y : {-.53,.18})
		{
			Piece({-2.69,Y,2.24},{.59,.075,.64},Shade);
			Piece({-2.69,Y,2.37},{.21,.145,.21},Steel,FRotator(0.,0.,90.),Shape::Cylinder);
		}
		Piece({-2.74,.77,3.41},{1.55,1.,.08},Edge);
		// Boom, dipper and two nested hydraulic cylinders, driven from the same joint positions.
		for (int32 I=0;I<10;++I)
		{
			auto* C=Piece({0,0,0},{1,1,1},I==0 || I==1 ? Green : I==3 || I==5 ? Chrome : Steel,
				FRotator::ZeroRotator,I>=2 && I<6 ? Shape::Cylinder : Shape::Box);
			C->ComponentTags.Add(TEXT("EOVJoint"));
		}
	}

	static void Pose(USceneComponent* Root,const simcore::FieldSite& S,double Grade,bool bParked)
	{
		const double T=FMath::Max(0.,S.plant_s-S.setup_s)*2.*UE_PI/16.;
		const double Reach=(bParked ? FMath::Clamp(S.plant_s/S.setup_s,0.,1.) : 0.)*
			FMath::Clamp((1500.-S.dig_s)/55.,0.,1.);
		const FVector A(-2.65,-.32,2.17);
		const FVector C(-4.35-Reach*(1.36-.36*FMath::Cos(T)),A.Y,
			FMath::Lerp(1.62,Grade+.35-S.Depth()+1.1*(1.-FMath::Sin(T)),Reach));
		// Fixed-length links. Solve the elbow from the bucket pin instead of
		// stretching the dipper to follow a sinusoidal stroke.
		const FVector AC=C-A;
		const double Length=AC.Size();
		const FVector Along=AC/Length;
		const FVector Above(Along.Z,0.,-Along.X);
		const double Elbow=(2.62*2.62-2.48*2.48+Length*Length)/(2.*Length);
		const FVector B=A+Along*Elbow+Above*FMath::Sqrt(FMath::Max(0.,2.62*2.62-Elbow*Elbow));
		const FVector J=A+(B-A)*.63+FVector(.1,0,.22);
		const FVector K=B+(C-B)*.36+FVector(-.2,0,.18);
		TArray<USceneComponent*,TInlineAllocator<10>> Parts;
		for (USceneComponent* Child : Root->GetAttachChildren())
		{
			if (Child->ComponentHasTag(TEXT("EOVJoint"))) Parts.Add(Child);
			else if (Child->ComponentHasTag(TEXT("Ram")) || Child->ComponentHasTag(TEXT("Foot")))
			{
				const double Down=bParked ? FMath::Min(S.plant_s/18.,1.) : 0.;
				FVector P=Child->GetRelativeLocation();
				P.Z=Child->ComponentHasTag(TEXT("Ram")) ? 92.-49.*Down : 57.-49.*Down;
				Child->SetRelativeLocation(P);
			}
		}
		if (Parts.Num()!=10) return;
		auto Bar=[&](int32 I,FVector From,FVector To,double Width,double Height)
		{
			const FVector D=To-From;
			Parts[I]->SetRelativeLocationAndRotation((From+To)*50.,FRotationMatrix::MakeFromZY(D,FVector::RightVector).Rotator());
			Parts[I]->SetRelativeScale3D({Height,Width,D.Size()});
		};
		Bar(0,A,B,.35,.44);
		Bar(1,B,C,.28,.32);
		const FVector Mount=A+FVector(-.61,0.,-.42);
		Bar(2,Mount,FMath::Lerp(Mount,J,.6),.17,.17);
		Bar(3,FMath::Lerp(Mount,J,.6),J,.095,.095);
		Bar(4,J,FMath::Lerp(J,K,.58),.13,.13);
		Bar(5,FMath::Lerp(J,K,.58),K,.08,.08);
		const FVector Lip=C+FVector(.48,0.,-.36);
		Bar(6,C,C+FVector(-.22,0.,-.43),.85,.08);
		Bar(7,C+FVector(-.22,0.,-.43),Lip,.86,.08);
		for (int32 I=0;I<2;++I)
		{
			const FVector Rim(0.,I==0 ? -.41 : .41,0.);
			Bar(8+I,C+Rim+FVector(-.05,0.,-.12),Lip+Rim,.05,.31);
		}
	}
};
