#include "SimPositionWork.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Colours: dug earth, a faded olive net, grey-brown poles (SAM3D's).
	const FLinearColor EarthColor(0.16f, 0.12f, 0.075f);
	const FLinearColor NetColor(0.07f, 0.085f, 0.04f);
	const FLinearColor PoleColor(0.12f, 0.1f, 0.08f);
	constexpr double ParapetHeightM = 1.6;   // the parapet's crest above the ground
	constexpr double ParapetBaseM = 3.0;     // its base, across
	constexpr double ClearanceM = 1.5;       // room round the vehicle inside the emplacement
	constexpr double NetHeightM = 4.2;       // the net's poles: over the turret and the search antenna stowed
	constexpr double NetSagM = 0.6;          // how far it sags between the poles
}

ASimPositionWork::ASimPositionWork()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Cube = CubeMesh.Object;
	}
}

UStaticMeshComponent* ASimPositionWork::AddBox(const FVector& SizeM, const FVector& CentreM, const FRotator& Rotation,
	const FLinearColor& Color, float Roughness, TArray<TObjectPtr<UStaticMeshComponent>>& Into)
{
	UStaticMeshComponent* Box = NewObject<UStaticMeshComponent>(this);
	Box->SetupAttachment(Root);
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Cube != nullptr)
	{
		Box->SetStaticMesh(Cube);  // 100 cm a side, centred
	}
	Box->RegisterComponent();
	Box->SetRelativeLocationAndRotation(CentreM * 100.0, Rotation);
	Box->SetRelativeScale3D(SizeM);
	if (Surface != nullptr)
	{
		UMaterialInstanceDynamic* M = Box->CreateDynamicMaterialInstance(0, Surface);
		M->SetVectorParameterValue(TEXT("Color"), Color);
		M->SetScalarParameterValue(TEXT("Roughness"), Roughness);
	}
	Into.Add(Box);
	return Box;
}

void ASimPositionWork::Build(bool bEmplacement, bool bNets, double LengthM, double WidthM)
{
	if (Surface == nullptr)
	{
		Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Cabin/Materials/M_CabinSurface.M_CabinSurface"), nullptr,
			LOAD_NoWarn | LOAD_Quiet);
	}
	// The yard is an authored exception to the closed settlement meshes.
	// +X is along the drive, +Y is right, matching Farmstead::Walk.
	const bool bBarn=ActorHasTag(FName(TEXT("FarmBarn")));
	const bool bFull=ActorHasTag(FName(TEXT("FarmFull")));
	const bool bDesk=ActorHasTag(FName(TEXT("FarmDesk")));
	if (bBarn || bFull || bDesk || ActorHasTag(FName(TEXT("FarmHouse"))))
	{
		const FLinearColor Plaster(.53f,.44f,.31f), Beam(.14f,.081f,.037f), Tile(.26f,.073f,.038f);
		const FLinearColor Slate(.09f,.115f,.095f), Straw(.4f,.263f,.088f), StationeryTint(.63f,.57f,.41f);
		auto Part=[&](double X,double Y,double Z,double L,double W,double H,const FLinearColor& Tone,double Tilt=0.)
		{
			AddBox(FVector(L,W,H),FVector(X,Y,Z),FRotator(0.,0.,Tilt),Tone,.91f,Earth);
		};
		const double L=bBarn ? 10. : 4.;
		const double W=bBarn ? 5. : 3.5;
		const double H=bBarn ? 6.4 : 2.85;
		const double Gap=bBarn ? 3.5 : 1.15;
		for (double Sign:{-1.,1.})
		{
			// Split walls around the office windows. The broad barn has two open ends.
			if (bBarn) Part(0.,Sign*W,(H-.6)*.5,2.*L,.20,H+.6,Beam);
			else
			{
				Part(0.,Sign*W,.36,2.*L,.2,1.62,Plaster);
				Part(0.,Sign*W,2.55,2.*L,.2,.6,Plaster);
				Part(0.,Sign*W,1.71,3.4,.2,1.1,Plaster);
				for (double End:{-1.,1.})
				{
					Part(3.62*End,Sign*W,1.71,.76,.2,1.1,Plaster);
					Part(2.48*End,Sign*W,1.71,.06,.21,1.1,Beam);
					Part(2.48*End,Sign*W,1.16,1.7,.35,.08,Beam);
				}
			}
			for (int32 N=-2;N<=2;++N)
				Part(N*L*.49,Sign*(W-.13),H*.5,.19,.24,H+.15,Beam);
			for (double End:{-1.,1.})
			{
				if (!bBarn && End>0.) continue;
				Part(End*L,Sign*(W+Gap)*.5,(H-.45)*.5,.24,W-Gap,H+.45,bBarn ? Beam : Plaster);
				Part(End*L,Sign*Gap,H*.5,.3,.18,H,Beam);
			}
			Part(0.,Sign*W*.52,H+W*.235,2.*L+.9,1.19*W,.18,bBarn ? Slate : Tile,Sign*25.);
		}
		if (!bBarn) Part(L,0.,(H-.45)*.5,.21,2.*W,H+.45,Plaster);
		for (double End:{-1.,1.})
		{
			Part(End*L,0.,H-.28,.28,2.*W,.56,Beam);
			for (int32 Course=0;Course<10;++Course)
				Part(End*L,0.,H+W*.046*(Course+.5),.2,W*(1.9-.2*Course),W*.048,Beam);
		}
		Part(0.,0.,H+W*.464,2.*L+1.,.25,.23,bBarn ? Slate : Tile);
		if (bBarn)
		{
			for (int32 I=-2;I<=2;++I)
			{
				Part(4.6*I,0.,H-.25,.24,10.,.36,Beam);
				for (double Side:{-1.,1.})
				{
					const double X=2.25*I,Y=Side*4.25;
					Part(X,Y,.43,2.1,1.02,1.1,Straw);
					for (double Cord:{-.65,.65}) Part(X+Cord,Y,.43,.05,1.06,1.16,Beam);
				}
			}
		}
		else
		{
			Part(3.,0.,.82,1.,2.45,.1,Beam);
			for (double X:{2.6,3.4}) for (double Y:{-1.,1.}) Part(X,Y,.33,.085,.085,1.,Beam);
			for (double X:{-1.2,1.2}) Part(X,3.,.9,.11,.65,2.3,Beam);
			for (int32 I=0;I<4;++I) Part(0.,3.,.33+.5*I,2.55,.7,.07,Beam);
			Part(0.,-2.97,.45,2.72,.76,.12,Beam);
			for (double X:{-1.1,1.1}) Part(X,-2.97,.11,.14,.66,.72,Beam);
			if (bDesk || bFull)
			{
				Part(3.,0.,.88,.71,1.22,.02,StationeryTint);
				Part(3.,.13,.896,.72,.025,.016,Slate);
				Part(3.,-.9,1.01,.42,.37,.28,NetColor);
				Part(3.,-.9,1.18,.11,.43,.08,Slate);
			}
			if (bFull) for (int32 I=0;I<3;++I) for (double X:{-.59,.59})
			{
				Part(X,3.,.56+.5*I,1.,.58,.37,NetColor);
				Part(X,2.7,.56+.5*I,.24,.02,.13,StationeryTint);
			}
		}
		return;
	}
	const double HalfL = 0.5 * LengthM + ClearanceM;
	double HalfW = 0.5 * WidthM + ClearanceM;
	if (bEmplacement)
	{
		// The parapet: a bank of earth along each side and across the front (+X, the vehicle's front), sloped on both
		// faces. Field stands leave both ramp mouths clear. Static scenery has a front bank.
		int32 Design=0,Stage=3;
		for (const FName& Tag:Tags)
		{
			const FString Key=Tag.ToString();
			if (!Key.StartsWith(TEXT("Field_"))) continue;
			Design=FCString::Atoi(*Key.Mid(6,1));
			Stage=FCString::Atoi(*Key.Right(1));
		}
		if (Design) HalfW=4.5;
		const double HeightM=(Design==1 ? .49 : Design==2 ? .78 : ParapetHeightM)*(.4+.2*Stage);
		const double BaseM=Design==1 ? 1.65 : Design==2 ? 2.1 : ParapetBaseM;
		const double Slope = FMath::RadiansToDegrees(FMath::Atan2(HeightM, 0.5 * BaseM));
		const double Face = FMath::Sqrt(HeightM * HeightM + 0.25 * BaseM * BaseM);
		auto Bank = [&](const FVector& Centre, double Yaw, double Length)
		{
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				// Each face: a slab tilted about the bank's long axis, its foot on the ground.
				const FVector Out = FRotator(0.0, Yaw + 90.0, 0.0).Vector() * (Side * 0.25 * BaseM);
				AddBox(FVector(Length, Face, 0.3), Centre + Out + FVector(0.0, 0.0, 0.5 * HeightM),
					FRotator(0.0, Yaw, Side * Slope), EarthColor, 0.95f, Earth);
			}
		};
		Bank(FVector(0.0, HalfW + 0.5 * BaseM, 0.0), 0.0, 2.0 * HalfL + BaseM);
		Bank(FVector(0.0, -HalfW - 0.5 * BaseM, 0.0), 0.0, 2.0 * HalfL + BaseM);
		if (!Design) Bank(FVector(HalfL + 0.5 * BaseM, 0.0, 0.0), 90.0, 2.0 * HalfW);
		if (Design==4 && Stage>=2)
		{
			// The inner facing and retaining posts distinguish the last two courses.
			for (double Side : {-1.,1.})
			{
				for (int32 Row=0; Row<Stage+1; ++Row)
					AddBox(FVector(HalfL*1.93,.12,.22),FVector(0.,Side*HalfW,.14+Row*.235),
						FRotator::ZeroRotator,FLinearColor(.145f,.093f,.046f),.94f,Earth);
				for (int32 Post=-2; Post<=2; ++Post)
					AddBox(FVector(.13,.13,1.04),FVector(HalfL*Post*.45,Side*(HalfW-.12),.52),
						FRotator::ZeroRotator,PoleColor,.92f,Earth);
			}
		}
	}
	if (bNets)
	{
		// Four poles at the corners and a net between them, sagging to the middle; both windings, so it shows from
		// above and below.
		for (int32 I = 0; I < 4; ++I)
		{
			const double X = (I & 1) ? HalfL : -HalfL;
			const double Y = (I & 2) ? HalfW : -HalfW;
			AddBox(FVector(0.08, 0.08, NetHeightM), FVector(X, Y, 0.5 * NetHeightM), FRotator::ZeroRotator, PoleColor, 0.9f, Poles);
		}
		Net = NewObject<UProceduralMeshComponent>(this);
		Net->SetupAttachment(Root);
		Net->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Net->SetCastShadow(true);
		Net->RegisterComponent();
		constexpr int32 N = 12;
		TArray<FVector> V;
		TArray<int32> T;
		TArray<FVector2D> Uv;
		for (int32 J = 0; J <= N; ++J)
		{
			for (int32 I = 0; I <= N; ++I)
			{
				const double U = static_cast<double>(I) / N;
				const double W = static_cast<double>(J) / N;
				const double Sag = NetSagM * FMath::Sin(UE_DOUBLE_PI * U) * FMath::Sin(UE_DOUBLE_PI * W);
				// Ragged edges: the net hangs down past the poles a little.
				const double Edge = (I == 0 || I == N || J == 0 || J == N) ? 0.9 : 0.0;
				V.Add(FVector((-HalfL - 0.6 + U * (2.0 * HalfL + 1.2)) * 100.0, (-HalfW - 0.6 + W * (2.0 * HalfW + 1.2)) * 100.0,
					(NetHeightM - Sag - Edge) * 100.0));
				Uv.Add(FVector2D(U, W));
			}
		}
		for (int32 J = 0; J < N; ++J)
		{
			for (int32 I = 0; I < N; ++I)
			{
				const int32 A = J * (N + 1) + I;
				const int32 B = A + 1;
				const int32 C = A + (N + 1);
				const int32 D = C + 1;
				T.Append({A, C, B, B, C, D, A, B, C, B, D, C});
			}
		}
		Net->CreateMeshSection_LinearColor(0, V, T, {}, Uv, {}, {}, false);
		if (Surface != nullptr)
		{
			UMaterialInstanceDynamic* M = Net->CreateDynamicMaterialInstance(0, Surface);
			M->SetVectorParameterValue(TEXT("Color"), NetColor);
			M->SetScalarParameterValue(TEXT("Roughness"), 1.0f);
		}
	}
	SetNets(bNets);
}

void ASimPositionWork::SetNets(bool bOn)
{
	bNetsShown = bOn && Net != nullptr;
	if (Net != nullptr)
	{
		Net->SetVisibility(bOn);
	}
	for (UStaticMeshComponent* P : Poles)
	{
		if (P != nullptr)
		{
			P->SetVisibility(bOn);
		}
	}
}
