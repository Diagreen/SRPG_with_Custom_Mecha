#include "MechaSRPGGameInstance.h"

#include "GameMapsSettings.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"

void UMechaSRPGGameInstance::StartGameInstance()
{
	static const TMap<FName, FString> Scenarios = {
		{TEXT("Hangar"), TEXT("/Game/MechaSRPG/Maps/Test/L_Test_Hangar")},
		{TEXT("ModularLoadout"), TEXT("/Game/MechaSRPG/Maps/Test/L_Test_ModularLoadout")},
		{TEXT("ModularCombat"), TEXT("/Game/MechaSRPG/Maps/Test/L_Test_ModularCombat")},
		{TEXT("BaseBuild"), TEXT("/Game/MechaSRPG/Maps/Test/L_Test_BaseBuild")},
		{TEXT("ExpeditionBasin"), TEXT("/Game/MechaSRPG/Maps/Test/L_Test_ExpeditionBasin")},
		{TEXT("ExpeditionRidge"), TEXT("/Game/MechaSRPG/Maps/Test/L_Test_ExpeditionRidge")},
		{TEXT("ExpeditionSettlement"), TEXT("/Game/MechaSRPG/Maps/Test/L_Test_ExpeditionSettlement")},
	};
	FString Scenario;
	FParse::Value(FCommandLine::Get(), TEXT("MechaScenario="), Scenario);
	const FString* ScenarioMap = Scenarios.Find(FName(*Scenario));
	if (!ScenarioMap || !FPackageName::DoesPackageExist(*ScenarioMap))
	{
		Super::StartGameInstance();
		return;
	}

	const FString PreviousMap = UGameMapsSettings::GetGameDefaultMap();
	UGameMapsSettings::SetGameDefaultMap(*ScenarioMap);
	Super::StartGameInstance();
	UGameMapsSettings::SetGameDefaultMap(PreviousMap);
}
