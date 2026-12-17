#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "SimFleetBody.generated.h"

/** One visual update per rolling vehicle. No movement authority or collision. */
UCLASS(Transient)
class USimFleetBody final : public UStaticMeshComponent
{
    GENERATED_BODY()
public:
    USimFleetBody();
    static int32 Attach(const FString& Key, USceneComponent* Parent, UMaterialInterface* Material,
        TArray<UStaticMeshComponent*>* Out, double ExistingSpin, bool bReview);
    virtual void TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    void ShowPose();
    void DriverSteer(double Angle) { ManualSteer = Angle; bManual = true; }
    void CrewPose(double Yaw, const FRotator& Antenna);
    double BaseMetres() const { return (Front-Rear)*.01; }
    double RearOffsetMetres() const { return -Rear*.01; }
    bool HasSteering() const { return !bTracked && Front-Rear > 1.; }
#if WITH_DEV_AUTOMATION_TESTS
    FVector ReadFrontWheels() const;
#endif
    // These points belong to rendered parts in world centimetres.
    bool CanPoseForEffect() const;
    bool PoseForEffect(const FVector& WorldLookAt, bool bLaunch, bool bPulse, FVector& OutOrigin);
    void MuzzlePoints(TArray<FVector>& Out) const;
    // Purely visual. Never owns simulation state or input.
    static void PaintCue(UWorld* World, const FVector& Near, bool bCut);
    void ReviewFrame(double Seconds, int32 Hidden, bool bPulse);
    int32 CountGroup(int32 Kind) const;
    int32 HiddenProps() const;
    void CheckDisplay(const FString& Id);

private:
    struct FJoint
    {
        TWeakObjectPtr<UStaticMeshComponent> Part;
        FVector Centre;
        double Radius;
        int32 Kind;
        double Angle = 0;
        TArray<FVector> Path;
        FVector Edge = FVector::ZeroVector;
        double ReturnAfter = 0;
    };
    TArray<FJoint> Joints;
    TArray<FVector> LocalTips;
    double ArtworkPitch = 0.;
    FTransform LastPose;
    double Spin = 0;
    double Phase = 0;
    double Front = -1.e9, Rear = 1.e9, SteerFrom = 0.;
    double ManualSteer = 0., Steering = 0.;
    bool bManual = false, bTracked = false, bCrew = false;
    bool bHasPose = false;
    bool bDisplay = false;
    bool bCargo = false;
    double Glow = 0;
    TWeakObjectPtr<class UPointLightComponent> Light;
    TWeakObjectPtr<class UInstancedStaticMeshComponent> Sprite;
    void Shine(const FJoint& J);
    void SetGlow(float Amount);
    void Advance(double Delta);
    static void Links(FJoint& J);
};
