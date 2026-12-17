#include "SimFleetBody.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "UObject/UObjectIterator.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "SimRuntimeMesh.h"
#include "SAM3D.h"

namespace FleetArt
{
struct FPart
{
    UStaticMesh* Mesh = nullptr; // FSimRuntimeMesh roots its cached meshes.
    FVector Centre = FVector::ZeroVector;
    double Radius = 0;
    int32 Kind = 0;
    int32 Parent = INDEX_NONE;
    TArray<FVector> Path;
    FVector Edge = FVector::ZeroVector;
};

// Each inset is also part of the static model, so an incomplete export remains visible.
struct FInset
{
    int32 Kind=0, Parent=0;
    float Pivot[3]{};
    TArray<FVector> Path;
    uint32 Ranges[3][6]{};
};

bool ReadInsets(const FString& File, const TArray<uint8>& Metadata, int32 BaseCount, TArray<FInset>& Insets)
{
    if (!FPaths::FileExists(File)) return true;
    TArray<uint8> Data;
    if (!FFileHelper::LoadFileToArray(Data,*File) || Data.Num()<16 || Data.Num()>65536) return false;
    FMemoryReader R(Data);
    uint32 Magic=0, Digest=0, Count=0, Check=0;
    R << Magic << Digest << Count << Check;
    if (Magic!=0x31475453 || Digest!=FCrc::MemCrc32(Metadata.GetData(),Metadata.Num()) ||
        Count>48 || Check!=FCrc::MemCrc32(Data.GetData()+16,Data.Num()-16)) return false;
    for (uint32 I=0; I<Count; ++I)
    {
        if (R.Tell()+96>R.TotalSize()) return false;
        auto& A=Insets.AddDefaulted_GetRef();
        int32 Size=0;
        R << A.Kind << A.Parent;
        R.Serialize(A.Pivot,sizeof(A.Pivot));
        R << Size;
        R.Serialize(A.Ranges,sizeof(A.Ranges));
        if (A.Parent<0 || A.Parent>=BaseCount || (A.Kind!=4 && A.Kind!=5) ||
            (A.Kind==4 ? Size<8 || Size>512 : Size!=0) || R.Tell()+12LL*Size>R.TotalSize()) return false;
        for (int32 K=0; K<Size; ++K)
        {
            float X,Y,Z;
            R << X << Y << Z;
            const FVector Point=FVector(X,Y,Z)*100.;
            if (Point.ContainsNaN()) return false;
            A.Path.Add(Point);
        }
    }
    return !R.IsError() && R.AtEnd();
};

struct FSource
{
    TArray<uint8> Bytes;
    struct FLevel { int64 Start = 0, Faces = 0; uint32 N = 0, T = 0; };
    FLevel Levels[3];

    bool Open(const FString& File, uint32 Digest)
    {
        if (!FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.Num() < 36 ||
            FCrc::MemCrc32(Bytes.GetData(), Bytes.Num()) != Digest) return false;
        FMemoryReader R(Bytes);
        uint32 Magic=0, Boxes=0, Count=0;
        R << Magic << Boxes << Count;
        if (Magic != 0x324d4e50 || Boxes != 0 || Count != 3) return false;
        for (auto& L : Levels)
        {
            if (R.Tell()+8 > R.TotalSize()) return false;
            R << L.N << L.T;
            if (L.N > 1000000 || L.T > 1000000 || !L.N || !L.T) return false;
            L.Start = R.Tell();
            L.Faces = L.Start + 48LL*L.N;
            const int64 End = L.Faces + 12LL*L.T;
            if (End > R.TotalSize()) return false;
            R.Seek(End);
        }
        return !R.IsError() && R.AtEnd();
    }
};

// All offsets address the unmodified PNM2 buffers. Stale indices fall back to the single mesh.
bool Load(const FString& Key, UMaterialInterface* Material, TArray<FPart>& Pieces)
{
    const FString Stem = FPaths::ProjectDir() / TEXT("../../build/placement/runtime") / Key;
    TArray<uint8> Metadata;
    if (!FFileHelper::LoadFileToArray(Metadata, *(Stem+TEXT(".motion"))) || Metadata.Num()<16) return false;
    FMemoryReader R(Metadata);
    uint32 Magic=0, BodyCRC=0, ExtraCRC=0, Count=0;
    R << Magic << BodyCRC << ExtraCRC << Count;
    if (Magic!=0x31474952 || Count<2 || Count>96 || Metadata.Num()!=16+int32(Count)*80) return false;
    FSource Input[2];
    if (!Input[0].Open(Stem+TEXT(".mesh"), BodyCRC)) return false;
    if (ExtraCRC && !Input[1].Open(Stem+TEXT("_turn.mesh"), ExtraCRC)) return false;
    TArray<FInset> Insets;
    if (!ReadInsets(Stem+TEXT(".stage"),Metadata,Count,Insets)) return false;
    for (int32 I=0; I<int32(Count)+Insets.Num(); ++I)
    {
        int32 Type=0, Stream=0, Axis=0, Index=0;
        float P[4]{};
        const FInset* Extra=I<int32(Count) ? nullptr : &Insets[I-Count];
        if (Extra)
        {
            Type=Extra->Kind;
            FMemory::Memcpy(P,Extra->Pivot,sizeof(Extra->Pivot));
        }
        else
        {
            R << Type << Stream << Axis << Index;
            R.Serialize(P,sizeof(P));
            if (R.IsError() || Stream<0 || Stream>1 || Type<0 || Type>3 || Index!=I ||
                (!I && Type) || Axis!=(Type==0 ? -1 : Type==1 ? 1 : 2)) return false;
        }
        for (float Value : P) if (!FMath::IsFinite(Value)) return false;
        if (Type==1 && P[3]<.01f) return false;
        auto& Source = Input[Stream];
        auto& Entry = Pieces.AddDefaulted_GetRef();
        Entry.Kind = Type;
        if (Extra)
        {
            Entry.Parent=Extra->Parent;
            Entry.Path=Extra->Path;
        }
        Entry.Centre = FVector(P[0],P[1],P[2])*100.;
        Entry.Radius = P[3]*100.;
        TArray<simcore::scenery::TriMesh> MeshLevels;
        TArray<TArray<FVector3f>> UVs;
        for (const auto& L : Source.Levels)
        {
            uint32 V=0,N=0,F=0,T=0;
            const int32 Lod=MeshLevels.Num();
            if (Extra)
            {
                const uint32* Slice=Extra->Ranges[Lod];
                V=Slice[0]; N=Slice[1]; F=Slice[2]; T=Slice[3];
            }
            else R << V << N << F << T;
            if (R.IsError() || !N || !T || N>L.N || V>L.N-N || T>L.T || F>L.T-T) return false;
            auto& Mesh = MeshLevels.AddDefaulted_GetRef();
            auto& UV = UVs.AddDefaulted_GetRef();
            Mesh.positions.reserve(N);
            Mesh.normals.reserve(N);
            Mesh.colours.reserve(N);
            UV.Reserve(N);
            const uint8* Ptr=Source.Bytes.GetData()+L.Start+48LL*V;
            for (uint32 J=0; J<N; ++J,Ptr+=48)
            {
                float A[12];
                FMemory::Memcpy(A,Ptr,48);
                Mesh.positions.push_back({A[0]-P[0],A[1]-P[1],A[2]-P[2]});
                Mesh.normals.push_back({A[3],A[4],A[5]});
                Mesh.colours.push_back({A[6],A[7],A[8]});
                UV.Add(FVector3f(A[9],A[10],A[11]));
            }
            Mesh.indices.resize(T*3);
            FMemory::Memcpy(Mesh.indices.data(), Source.Bytes.GetData()+L.Faces+12LL*F, 12LL*T);
            for (auto& Idx : Mesh.indices)
            {
                if (Idx<V || Idx>=V+N) return false;
                Idx-=V;
            }
            // Remove the duplicate triangles from the parent, last range first.
            uint32 End=T;
            for (int32 K=Insets.Num()-1; K>=0; --K)
            {
                const auto& A=Insets[K];
                if (A.Parent!=I) continue;
                const uint32* Slice=A.Ranges[Lod];
                const uint32 First=Slice[4], Num=Slice[5];
                if (!Num || Num>End || First>End-Num || Slice[2]<F+First ||
                    Slice[2]+uint64(Slice[3])>F+First+Num || Stream) return false;
                Mesh.indices.erase(Mesh.indices.begin()+First*3,Mesh.indices.begin()+(First+Num)*3);
                End=First;
            }
            if (Mesh.indices.empty()) return false;
            if (!Lod && (Type==3 || Type==5))
            {
                // A local paint anchor on the leading edge of the rendered silhouette.
                double Front=-1.e9;
                for (auto Idx : Mesh.indices) Front=FMath::Max(Front,double(Mesh.positions[Idx].x));
                int32 Samples=0;
                for (auto Idx : Mesh.indices)
                {
                    const auto& Q=Mesh.positions[Idx];
                    if (Q.x<Front-.012) continue;
                    Entry.Edge+=FVector(Q.x,Q.y,Q.z);
                    ++Samples;
                }
                Entry.Edge*=100./FMath::Max(1,Samples);
            }
        }
        const float Scale = Type==1 ? .18f : I ? .55f : 1.f;
        const float Screens[]={1.f,.105f*Scale,.027f*Scale};
        FString Name=TEXT("Pannonia_")+Key;
        if (I) Name+=FString::Printf(TEXT("_Joint%02d"),I);
        if (!Insets.IsEmpty()) Name+=TEXT("_Stage");
        Entry.Mesh=FSimRuntimeMesh::Build(MeshLevels,Name,Material,MakeArrayView(Screens),NAME_None,&UVs);
        if (!Entry.Mesh) return false;
    }
    return !R.IsError() && R.AtEnd();
}
}

USimFleetBody::USimFleetBody()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=true;
    PrimaryComponentTick.TickGroup=TG_PostPhysics;
}

int32 USimFleetBody::Attach(const FString& Key, USceneComponent* Parent, UMaterialInterface* Material,
    TArray<UStaticMeshComponent*>* Out, double ExistingSpin, bool bReview)
{
    AActor* Host=Parent->GetOwner();
    if (!Host || !Material) return 0;
    static TMap<FString,TArray<FleetArt::FPart>> Cache;
    auto* Set=Cache.Find(Key);
    if (!Set)
    {
        TArray<FleetArt::FPart> Geometry;
        if (!FleetArt::Load(Key,Material,Geometry)) return 0;
        Set=&Cache.Add(Key,MoveTemp(Geometry));
    }
    USimFleetBody* Main=NewObject<USimFleetBody>(Host);
    Main->Spin=ExistingSpin;
    // Local sockets from the artwork. The quad in pavilion.orchard has staggered rows,
    // so averaging all leading vertices would put its effect between the tubes.
    for (const auto& Info : *Set)
    {
        if (Info.Kind!=3) continue;
        if (Key==TEXT("fleet_zsu_23_4"))
        {
            for (double Sign : {-1.,1.})
            {
                Main->LocalTips.Add(FVector(330.3,7.9*Sign,276.3)-Info.Centre);
                Main->LocalTips.Add(FVector(328.4,7.9*Sign,293.7)-Info.Centre);
            }
        }
        else if (Key==TEXT("fleet_zu23"))
        {
            for (double Side : {-15.5,15.5})
                Main->LocalTips.Add(FVector(Info.Edge.X,Side,Info.Edge.Z));
        }
        else Main->LocalTips.Add(Info.Edge);
        Main->ArtworkPitch=Info.Edge.Rotation().Pitch;
        break;
    }
    Main->bDisplay=bReview;
    Main->bCargo=Key.EndsWith(TEXT("_transloader"));
    TArray<UStaticMeshComponent*> Drawn;
    for (int32 I=0; I<Set->Num(); ++I)
    {
        const auto& Info=(*Set)[I];
        UStaticMeshComponent* C=Main;
        if (Info.Kind==4) C=NewObject<UInstancedStaticMeshComponent>(Host);
        else if (I) C=NewObject<UStaticMeshComponent>(Host);
        Drawn.Add(C);
        C->SetStaticMesh(Info.Mesh);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        const bool bChild=Info.Parent!=INDEX_NONE;
        C->SetupAttachment(bChild ? Drawn[Info.Parent] : Parent);
        C->SetRelativeLocation(bChild ? Info.Centre-(*Set)[Info.Parent].Centre : Info.Centre);
        C->RegisterComponent();
        if (Out) Out->Add(C);
        if (Info.Kind)
        {
            FJoint& J=Main->Joints.AddDefaulted_GetRef();
            J.Part=C; J.Centre=Info.Centre; J.Radius=Info.Radius; J.Kind=Info.Kind;
            if (Info.Kind==1)
            {
                Main->Front=FMath::Max(Main->Front,J.Centre.X);
                Main->Rear=FMath::Min(Main->Rear,J.Centre.X);
            }
            Main->bTracked |= Info.Kind==4;
            J.Path=Info.Path;
            J.Edge=Info.Edge;
            if (J.Kind==4)
            {
                J.Radius=FVector::Distance(J.Path.Last(),J.Path[0]);
                Links(J);
            }
        }
    }
    if (Main->HasSteering())
    {
        // Use the centre of the fixed axles as the virtual rear pivot. The front
        // two axles of an eight-wheeler steer, each over its own radius.
        Main->SteerFrom=Main->Rear+.6*(Main->Front-Main->Rear);
        double Sum=0.;
        int32 Fixed=0;
        for (const FJoint& J : Main->Joints)
        {
            if (J.Kind==1 && J.Centre.X<=Main->SteerFrom) { Sum+=J.Centre.X; ++Fixed; }
        }
        if (Fixed) Main->Rear=Sum/Fixed;
    }
    Main->AddTickPrerequisiteActor(Host);
    Main->SetComponentTickEnabled(!bReview && !Main->Joints.IsEmpty());
    return Set->Num();
}


void USimFleetBody::TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(Delta,TickType,TickFunction);
    Advance(Delta);
}

#if WITH_DEV_AUTOMATION_TESTS
// Read the animated components themselves. Using the axle vector avoids Euler flips when the wheel rolls.
FVector USimFleetBody::ReadFrontWheels() const
{
    FVector Sample=FVector::ZeroVector;
    for (const FJoint& J : Joints)
    {
        if (J.Kind!=1 || FMath::Abs(J.Centre.X-Front)>1. || !J.Part.IsValid()) continue;
        const FQuat Q=J.Part->GetRelativeTransform().GetRotation();
        const FVector Axle=Q.RotateVector(FVector::RightVector);
        const double Turn=FMath::Atan2(-Axle.X,Axle.Y);
        if (J.Centre.Y<0.) Sample.X=Turn;
        else
        {
            Sample.Y=Turn;
            const FVector Up=Q.RotateVector(FVector::UpVector);
            Sample.Z=FMath::Atan2(Up.X*Axle.Y-Up.Y*Axle.X,Up.Z);
        }
    }
    return Sample;
}
#endif

void USimFleetBody::CrewPose(double Yaw, const FRotator& Antenna)
{
    bCrew=true;
    for (const FJoint& J : Joints)
    {
        auto* Part=J.Part.Get();
        if (!Part) continue;
        if (J.Kind==3) Part->SetRelativeRotation(FRotator(0.,Yaw,0.));
        if (J.Kind==2)
        {
            FRotator Local=Antenna;
            if (Part->GetAttachParent()==GetAttachParent()) Local.Yaw+=Yaw;
            Part->SetRelativeRotation(Local);
        }
    }
}

void USimFleetBody::Advance(double Delta)
{
    if (!GetAttachParent()) return;
    const FTransform Now=GetAttachParent()->GetComponentTransform();
    if (GetOwner() && GetOwner()->IsHidden()) { bHasPose=false; return; }
    const bool bMoved=bHasPose && !Now.Equals(LastPose,1.e-6);
    const bool bContinuous=bMoved && FVector::DistSquared(Now.GetLocation(),LastPose.GetLocation())<2500.*2500.;
    if (Glow>0)
    {
        Glow=FMath::Max(0.,Glow-Delta);
        SetGlow(float(Glow/.12));
    }
    // Infer road-wheel angle in the vehicle's own axes, independent of the map projection.
    // At 20 Hz several rendered frames can share one pose. Hold steering across those frames.
    const double Base=Front-Rear;
    if (!bTracked && Base>1.)
    {
        if (bManual) Steering=ManualSteer;
        else if (!bHasPose || (bMoved && !bContinuous)) Steering=0.;
        else if (bContinuous)
        {
            const FVector Chord=Now.GetLocation()-LastPose.GetLocation();
            const double Forward=.5*(Now.InverseTransformVector(Chord).X+LastPose.InverseTransformVector(Chord).X);
            const double Yaw=FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(LastPose.Rotator().Yaw,Now.Rotator().Yaw));
            const double Target=FMath::Abs(Forward)>.01 ? FMath::Atan(Base*Yaw/Forward) : 0.;
            Steering=FMath::Clamp(Target,-.58,.58);
        }
    }
    Phase=FMath::Fmod(Phase+Delta,5.);
    for (FJoint& J : Joints)
    {
        auto* Part=J.Part.Get();
        if (!Part) continue;
        if (J.Kind==1 || J.Kind==4)
        {
            const bool bTurns=HasSteering() && J.Centre.X>SteerFrom;
            if (!bContinuous && !(bTurns && bManual)) continue;
            const FVector Difference=bContinuous ? Now.TransformPosition(J.Centre)-LastPose.TransformPosition(J.Centre) : FVector::ZeroVector;
            const FVector Local=.5*(Now.InverseTransformVector(Difference)+LastPose.InverseTransformVector(Difference));
            if (J.Kind==4)
            {
                J.Angle=FMath::Fmod(J.Angle-Local.X/FMath::Max(1.,J.Radius),1.);
                Links(J);
                continue;
            }
            // Inside wheel steers more tightly. A positive turn goes toward local +Y.
            const double Curvature=bTurns ? FMath::Tan(Steering)/Base : 0.;
            const double Steer=FMath::Atan2((J.Centre.X-Rear)*Curvature,FMath::Max(.25,1.-J.Centre.Y*Curvature));
            const double Travel=Local.X*FMath::Cos(Steer)+Local.Y*FMath::Sin(Steer);
            J.Angle=FMath::Fmod(J.Angle+Travel/FMath::Max(1.,J.Radius),2.*UE_DOUBLE_PI);
            Part->SetRelativeRotation(FQuat(FVector::UpVector,Steer)*FQuat(FVector::RightVector,J.Angle));
        }
        else if (bCrew && (J.Kind==2 || J.Kind==3)) continue;
        else if (J.Kind==2 && (bDisplay || Spin!=0))
        {
            J.Angle=bDisplay ? Phase*2.*UE_DOUBLE_PI/5. : FMath::Fmod(J.Angle+FMath::DegreesToRadians(Spin)*Delta,2.*UE_DOUBLE_PI);
            Part->SetRelativeRotation(FQuat(FVector::UpVector,J.Angle));
        }
        else if (J.Kind==5 && !bDisplay && J.ReturnAfter>0)
        {
            J.ReturnAfter-=Delta;
            if (J.ReturnAfter<=0) Part->SetVisibility(true);
        }
        else if (J.Kind==3)
        {
            const double Wave=FMath::Sin(Phase*2.*UE_DOUBLE_PI/5.);
            if (!bDisplay && J.ReturnAfter<=0) continue;
            J.ReturnAfter=FMath::Max(0.,J.ReturnAfter-Delta);
            J.Angle=bDisplay ? Wave : .78*FMath::Sin(UE_DOUBLE_PI*J.ReturnAfter/1.8);
            Part->SetRelativeRotation(FRotator(3.*J.Angle,16.*J.Angle,0.));
        }
    }
    LastPose=Now;
    bHasPose=true;
}

// Only the isolated art gallery invokes this. Apply and reverse real parent transforms.
void USimFleetBody::CheckDisplay(const FString& Id)
{
    USceneComponent* Holder=GetAttachParent();
    if (!bDisplay || !Holder) return;
    const FVector Start=Holder->GetRelativeLocation();
    Advance(0);
    auto BeltPoses=[this]()
    {
        TArray<FTransform> Poses;
        for (const auto& J : Joints) if (J.Kind==4)
        {
            auto* Belt=CastChecked<UInstancedStaticMeshComponent>(J.Part.Get());
            FTransform Sample;
            if (Belt->GetInstanceTransform(Belt->GetInstanceCount()-3,Sample,false)) Poses.Add(Sample);
        }
        return Poses;
    };
    const auto Stowed=BeltPoses();
    Holder->SetRelativeLocation(Start+FVector(13,0,0));
    Advance(1.25);
    int32 Rolling=0, Turning=0, Swinging=0, Failures=0;
    const auto Shifted=BeltPoses();
    if (Stowed.Num()!=Shifted.Num()) ++Failures;
    for (int32 I=0; I<Stowed.Num() && I<Shifted.Num(); ++I)
        if (Stowed[I].Equals(Shifted[I],.0001)) ++Failures;
    TArray<FQuat> Poses;
    for (const auto& J : Joints)
    {
        const FQuat Q=J.Part->GetRelativeRotation().Quaternion();
        Poses.Add(Q);
        const bool bWheel=J.Kind==1;
        if (J.Kind>3) continue;
        if (bWheel) ++Rolling;
        else if (J.Kind==2) ++Turning;
        else ++Swinging;
        if (Q.Equals(FQuat::Identity,1.e-4) || !J.Part->GetRelativeLocation().Equals(J.Centre,.001)) ++Failures;
        if (bWheel && !Q.Equals(FQuat(FVector::RightVector,13./J.Radius),1.e-4)) ++Failures;
    }
    Advance(0);
    for (int32 I=0; I<Joints.Num(); ++I)
        if (!Joints[I].Part->GetRelativeRotation().Quaternion().Equals(Poses[I],1.e-5)) ++Failures;
    Holder->SetRelativeLocation(Start);
    Advance(3.75);
    for (const auto& J : Joints)
        if (!J.Part->GetRelativeRotation().Quaternion().Equals(FQuat::Identity,1.e-4)) ++Failures;
    const auto Returned=BeltPoses();
    if (Stowed.Num()!=Returned.Num()) ++Failures;
    for (int32 I=0; I<Stowed.Num() && I<Returned.Num(); ++I)
        if (!Stowed[I].Equals(Returned[I],.001)) ++Failures;
    const int32 Props=CountGroup(5);
    for (int32 I=1; I<=Props; ++I) { ReviewFrame(0,I,false); if (HiddenProps()!=I) ++Failures; }
    for (int32 I=Props-1; I>=0; --I) { ReviewFrame(0,I,false); if (HiddenProps()!=I) ++Failures; }
    UE_LOG(LogSAM3D,Log,TEXT("FleetStage %s links=%d props=%d errors=%d"),*Id,CountGroup(4),Props,Failures);
    UE_LOG(LogSAM3D,Log,TEXT("FleetMotion %s wheels=%d loops=%d sweeps=%d errors=%d"),*Id,Rolling,Turning,Swinging,Failures);
}

void USimFleetBody::ShowPose()
{
    if (!bDisplay || !GetAttachParent()) return;
    if (Joints.ContainsByPredicate([](const FJoint& J){return J.Kind==1;}))
        GetAttachParent()->AddLocalOffset(FVector(18,0,0));
    Advance(.9);
}


void USimFleetBody::Links(FJoint& J)
{
    auto* Belt=Cast<UInstancedStaticMeshComponent>(J.Part.Get());
    if (!Belt) return;
    const int32 N=J.Path.Num();
    const double A=J.Angle-FMath::FloorToDouble(J.Angle);
    TArray<FTransform> Poses;
    Poses.Reserve(N);
    for (int32 I=0; I<N; ++I)
    {
        const FVector U=FMath::Lerp(J.Path[I],J.Path[(I+1)%N],A);
        const FVector V=FMath::Lerp(J.Path[(I+1)%N],J.Path[(I+2)%N],A);
        const FVector D=V-U;
        const double Pitch=FMath::RadiansToDegrees(FMath::Atan2(D.Z,D.X));
        Poses.Emplace(FRotator(Pitch,0.,0.).Quaternion(),(U+V)*.5-J.Centre,
                      FVector(D.Size()/FMath::Max(1.,J.Radius),1.,1.));
    }
    if (!Belt->GetInstanceCount()) Belt->AddInstances(Poses,false,false,false);
    else Belt->BatchUpdateInstancesTransforms(0,Poses,false,true,true);
}

int32 USimFleetBody::CountGroup(int32 Kind) const
{
    int32 Count=0;
    for (auto& J : Joints) if (J.Kind==Kind && J.Part.IsValid())
        Count+=Kind==4 ? CastChecked<UInstancedStaticMeshComponent>(J.Part.Get())->GetInstanceCount() : 1;
    return Count;
}

int32 USimFleetBody::HiddenProps() const
{
    int32 Count=0;
    for (const auto& J : Joints) if (J.Kind==5 && J.Part.IsValid() && !J.Part->IsVisible()) ++Count;
    return Count;
}

void USimFleetBody::SetGlow(float Amount)
{
    if (Light.IsValid()) Light->SetIntensity(65000.f*Amount);
    if (Sprite.IsValid())
    {
        Sprite->SetVisibility(Amount>0);
        const float Values[]={0,Amount,1,1,.44f,.08f,0,0,3,0,0,0,4};
        for (int32 I=0; I<2; ++I) Sprite->SetCustomData(I,MakeArrayView(Values),true);
    }
}

void USimFleetBody::Shine(const FJoint& J)
{
    if (!Light.IsValid())
    {
        UPointLightComponent* L=NewObject<UPointLightComponent>(GetOwner());
        L->SetMobility(EComponentMobility::Movable);
        L->SetCastShadows(false);
        L->SetAttenuationRadius(260.f);
        L->SetLightColor(FLinearColor(1.f,.36f,.055f));
        L->SetupAttachment(this);
        L->RegisterComponent();
        Light=L;
    }
    if (!Sprite.IsValid())
    {
        auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* GlowMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/SAM3D/FX/Materials/M_FX_Additive.M_FX_Additive"));
        if (Plane && GlowMat)
        {
            auto* S=NewObject<UInstancedStaticMeshComponent>(GetOwner());
            S->SetupAttachment(Light.Get());
            S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            S->SetCastShadow(false);
            S->SetStaticMesh(Plane);
            S->NumCustomDataFloats=13;
            auto* M=UMaterialInstanceDynamic::Create(GlowMat,S);
            M->SetScalarParameterValue(TEXT("Intensity"),1200.f);
            S->SetMaterial(0,M);
            S->RegisterComponent();
            for (double Yaw : {0.,90.})
                S->AddInstance(FTransform(FRotator(0,Yaw,90).Quaternion(),FVector::ZeroVector,FVector(.96)));
            Sprite=S;
        }
    }
    Light->SetWorldLocation(J.Part->GetComponentTransform().TransformPosition(J.Edge));
    SetGlow(1.f);
    Glow=.12;
}

bool USimFleetBody::CanPoseForEffect() const
{
    return IsRegistered() && IsVisible() && IsValid(GetOwner()) && !GetOwner()->IsHidden() &&
        !bDisplay && !bCargo && GetAttachParent() && Joints.ContainsByPredicate(
            [](const FJoint& J){ return J.Kind==3 && J.Part.IsValid(); });
}

void USimFleetBody::MuzzlePoints(TArray<FVector>& Out) const
{
    Out.Reset();
    for (const FJoint& J : Joints)
    {
        if (J.Kind!=3 || !J.Part.IsValid()) continue;
        const FTransform& Transform=J.Part->GetComponentTransform();
        for (const FVector& Tip : LocalTips) Out.Add(Transform.TransformPosition(Tip));
        break;
    }
}

bool USimFleetBody::PoseForEffect(const FVector& WorldLookAt, bool bLaunch, bool bPulse, FVector& OutOrigin)
{
    if (!CanPoseForEffect() || WorldLookAt.ContainsNaN()) return false;
    FJoint* Upper=Joints.FindByPredicate([](const FJoint& J){return J.Kind==3 && J.Part.IsValid();});
    if (!Upper) return false;
    FJoint* Piece=nullptr;
    if (bLaunch)
    {
        for (FJoint& J : Joints)
        {
            if (J.Kind!=5 || !J.Part.IsValid()) continue;
            if (!Piece) Piece=&J;
            if (J.ReturnAfter<=0.) {Piece=&J; break;}
        }
    }
    // The published art has a combined upper pivot, not separate barrel hinges.
    // Preserve the ring contact by limiting its tilt. World heading is unconstrained.
    const FTransform& Frame=GetAttachParent()->GetComponentTransform();
    const FVector Local=Frame.InverseTransformPosition(WorldLookAt)-Upper->Centre;
    if (Local.IsNearlyZero()) return false;
    const double Rest=Piece ? Piece->Edge.Rotation().Pitch : ArtworkPitch;
    const FRotator Facing=Local.Rotation();
    const double Yaw=Local.SizeSquared2D()>1.e-6 ? Facing.Yaw : Upper->Part->GetRelativeRotation().Yaw;
    const double Tilt=FMath::Clamp(Facing.Pitch-Rest,-7.,12.);
    Upper->ReturnAfter=0.;
    Upper->Part->SetRelativeRotation(FRotator(Tilt,Yaw,0.));
    for (FJoint& J : Joints)
    {
        if (J.Kind!=2 || !J.Part.IsValid()) continue;
        // The radar is a sibling of the turret. Its own azimuth animation still runs.
        J.Part->SetRelativeLocation(Upper->Centre+FRotator(0.,Yaw,0.).RotateVector(J.Centre-Upper->Centre));
    }
    FJoint* Socket=Piece ? Piece : Upper;
    const FVector Tip=!bLaunch && !LocalTips.IsEmpty() ? LocalTips[0] : Socket->Edge;
    OutOrigin=Socket->Part->GetComponentTransform().TransformPosition(Tip);
    if (bPulse && Piece && Piece->ReturnAfter<=0.)
    {
        Piece->Part->SetVisibility(false);
        Piece->ReturnAfter=9.;
    }
    // The FX world draws the flash at OutOrigin, so there is no second gallery light.
    return true;
}

// Consume the presentation feed only. No simulation callbacks, inventory writes or target logic.
void USimFleetBody::PaintCue(UWorld* World,const FVector& Near,bool bCut)
{
    USimFleetBody* Body=nullptr;
    double Best=FMath::Square(650.);
    for (TObjectIterator<USimFleetBody> It; It; ++It)
    {
        if (It->GetWorld()!=World || It->bDisplay || It->bCargo || !It->IsRegistered() || !It->IsVisible() ||
            It->GetOwner()->IsHidden() || !It->CountGroup(bCut ? 5 : 3)) continue;
        const double D=FVector::DistSquared(It->GetComponentLocation(),Near);
        if (D<Best) {Best=D; Body=*It;}
    }
    if (!Body) return;
    for (auto& J : Body->Joints)
    {
        if (!J.Part.IsValid()) continue;
        if (J.Kind==3)
        {
            J.ReturnAfter=1.8;
            if (!bCut) Body->Shine(J);
        }
        if (bCut && J.Kind==5 && J.ReturnAfter<=0)
        {
            Body->Shine(J);
            J.Part->SetVisibility(false);
            J.ReturnAfter=9.;  // Restore this particular prop at the end of its cosmetic clip.
            break;
        }
    }
}

void USimFleetBody::ReviewFrame(double Seconds,int32 Hidden,bool bPulse)
{
    if (!bDisplay) return;
    Advance(Seconds);
    Glow=0;
    SetGlow(0);
    int32 Index=0;
    for (auto& J : Joints)
    {
        if (!J.Part.IsValid()) continue;
        if (J.Kind==5)
        {
            J.Part->SetVisibility(Index>=Hidden);
            if (bPulse && Index==Hidden-1) Shine(J);
            ++Index;
        }
        if (J.Kind==3 && bPulse && !CountGroup(5)) Shine(J);
    }
}
