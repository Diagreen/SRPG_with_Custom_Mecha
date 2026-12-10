#if WITH_DEV_AUTOMATION_TESTS
#include "Combat/M1Ballistics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM1BallisticsTest, "MechaSRPG.Combat.Weapon.M1Ballistics",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FM1BallisticsTest::RunTest(const FString& Parameters)
{
	const FVector Offset(300, 0, 400);
	TestTrue(TEXT("Range is a 3D sphere"), M1Ballistics::IsWithinRange(Offset, 500));
	TestFalse(TEXT("A horizontal range alone is insufficient"), M1Ballistics::IsWithinRange(Offset, 400));
	TestFalse(TEXT("A steep uphill direct shot is rejected"), M1Ballistics::AllowsDirectElevation(Offset, 35));
	TestTrue(TEXT("Downhill direct shot is allowed"), M1Ballistics::AllowsDirectElevation(-Offset, 35));
	TestEqual(TEXT("Indirect arc meets its destination"), M1Ballistics::SampleArc(FVector::ZeroVector, Offset, 1, 200), Offset);
	TestEqual(TEXT("Arc rises above its linear midpoint"), M1Ballistics::SampleArc(FVector::ZeroVector, Offset, 0.5, 200).Z, 400.0);
	TestTrue(TEXT("Direct uphill shot loses accuracy"), FMath::IsNearlyEqual(M1Ballistics::HitChance(0.8, 200, 0.1, 0.1, false), 0.6));
	TestEqual(TEXT("Indirect shot ignores uphill penalty"), M1Ballistics::HitChance(0.8, 200, 0.1, 0.1, true), 0.8);
	TestEqual(TEXT("Downhill bonus cannot exceed 100 percent"), M1Ballistics::HitChance(0.8, -300, 0.1, 0.1, false), 1.0);
	return true;
}
#endif
