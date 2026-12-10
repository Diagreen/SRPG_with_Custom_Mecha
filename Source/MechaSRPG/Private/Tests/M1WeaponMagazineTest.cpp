#if WITH_DEV_AUTOMATION_TESTS
#include "Combat/M1WeaponMagazine.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM1WeaponMagazineTest, "MechaSRPG.Combat.Weapon.M1Magazine",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FM1WeaponMagazineTest::RunTest(const FString& Parameters)
{
	FM1WeaponMagazine Weapon(3);
	FM1WeaponMagazine OtherWeapon(2);
	TestFalse(TEXT("No turn means no shot"), Weapon.TryFire(0, 2));
	TestTrue(TEXT("First shot"), Weapon.TryFire(1, 2));
	TestTrue(TEXT("Second shot"), Weapon.TryFire(1, 2));
	TestFalse(TEXT("Third shot exceeds the per-turn limit"), Weapon.TryFire(1, 2));
	TestEqual(TEXT("Rejected attempt keeps remaining ammo"), Weapon.GetAmmo(), 1);
	TestTrue(TEXT("Other weapon has its own quota"), OtherWeapon.TryFire(1, 2));
	TestEqual(TEXT("Next turn starts with no shots used"), Weapon.GetShotsUsed(2), 0);
	TestTrue(TEXT("Next turn can spend remaining ammo"), Weapon.TryFire(2, 2));
	TestFalse(TEXT("Empty magazine cannot fire under quota"), Weapon.TryFire(2, 2));
	TestEqual(TEXT("Magazine never becomes negative"), Weapon.GetAmmo(), 0);
	FM1WeaponMagazine SharedAmmo(2);
	TestTrue(TEXT("Reaction spends shared ammo"), SharedAmmo.TryFireReaction());
	TestEqual(TEXT("Reaction leaves direct quota unchanged"), SharedAmmo.GetShotsUsed(1), 0);
	TestTrue(TEXT("Direct fire can follow reaction"), SharedAmmo.TryFire(1, 1));
	TestFalse(TEXT("Reaction cannot fire with an empty magazine"), SharedAmmo.TryFireReaction());
	return true;
}
#endif
