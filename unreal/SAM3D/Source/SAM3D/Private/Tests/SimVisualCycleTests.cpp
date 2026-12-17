#include "SimVisualCycle.h"
#include "SimRoadPose.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimVisualCycleTest, "SAM3D.Fleet.VisualCycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSimVisualCycleTest::RunTest(const FString& Parameters)
{
	FSimVisualCycle Cycle;

	TestEqual(TEXT("Starts at 0"), Cycle.Pick(TEXT("Osa"), 3), 0);
	TestEqual(TEXT("Then 1"), Cycle.Pick(TEXT("Osa"), 3), 1);
	TestEqual(TEXT("Then 2"), Cycle.Pick(TEXT("Osa"), 3), 2);
	TestEqual(TEXT("Wraps"), Cycle.Pick(TEXT("Osa"), 3), 0);

	TestEqual(TEXT("Other group independent"), Cycle.Pick(TEXT("TZM"), 2), 0);
	TestEqual(TEXT("Case sensitive"), Cycle.Pick(TEXT("osa"), 3), 0);
	TestEqual(TEXT("Original group unchanged"), Cycle.Pick(TEXT("Osa"), 3), 1);

	TestEqual(TEXT("Empty id"), Cycle.Pick(FString(), 3), INDEX_NONE);
	TestEqual(TEXT("Zero count"), Cycle.Pick(TEXT("Osa"), 0), INDEX_NONE);
	TestEqual(TEXT("Negative count"), Cycle.Pick(TEXT("Osa"), -2), INDEX_NONE);
	TestEqual(TEXT("Invalid calls did not advance"), Cycle.Pick(TEXT("Osa"), 3), 2);

	TestEqual(TEXT("Shrunk count stays in range"), Cycle.Pick(TEXT("Osa"), 2), 0);
	TestEqual(TEXT("Shrunk count continues"), Cycle.Pick(TEXT("Osa"), 2), 1);
	TestEqual(TEXT("Count of one"), Cycle.Pick(TEXT("Osa"), 1), 0);
	TestEqual(TEXT("Count of one repeats"), Cycle.Pick(TEXT("Osa"), 1), 0);
	TestEqual(TEXT("Grown count"), Cycle.Pick(TEXT("Osa"), 5), 0);
	TestEqual(TEXT("Grown count continues"), Cycle.Pick(TEXT("Osa"), 5), 1);

	for (int32 Count = 1; Count <= 7; ++Count)
	{
		const int32 Index = Cycle.Pick(TEXT("Mixed"), Count);
		TestTrue(TEXT("Always in range"), Index >= 0 && Index < Count);
	}

	Cycle.Reset();
	TestEqual(TEXT("Reset restarts Osa"), Cycle.Pick(TEXT("Osa"), 3), 0);
	TestEqual(TEXT("Reset restarts TZM"), Cycle.Pick(TEXT("TZM"), 2), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimRoadPoseTest, "SAM3D.Fleet.Driving",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSimRoadPoseTest::RunTest(const FString& Parameters)
{
	FSimRoadPose Pose;
	FVector P = FVector::ZeroVector;
	double Yaw = 179.;
	Pose.Sample(P, Yaw, 0., 0., false);
	P.X = 80.;
	Yaw = -179.;
	Pose.Sample(P, Yaw, .05, .075, false);
	TestTrue(TEXT("half a fixed step"), FMath::IsNearlyEqual(P.X, 40., 1.e-5));
	TestTrue(TEXT("short path around north"), FMath::IsNearlyEqual(Yaw, 180., 1.e-5));
	P.X = 80.;
	Pose.Sample(P, Yaw, .05, .05, true);
	TestEqual(TEXT("pause at exact sim position"), P.X, 80.);
	P.X = 12000.;
	Pose.Sample(P, Yaw, .10, .125, false);
	TestEqual(TEXT("skip across a teleport"), P.X, 12000.);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
