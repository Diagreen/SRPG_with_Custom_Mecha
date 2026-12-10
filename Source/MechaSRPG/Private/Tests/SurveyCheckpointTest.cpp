#if WITH_DEV_AUTOMATION_TESTS
#include "Assembly/AssemblyDefinition.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/OutpostCheckpoint.h"
#include "Outpost/OutpostSurveyDock.h"
#include "Outpost/SurveyRegion.h"
#include "Outpost/SurveyVesselPlan.h"
#include "Production/FactoryConstructionSite.h"
#include "Production/FactoryStation.h"
#include "Production/ResourceInventoryComponent.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurveyCheckpointTest, "MechaSRPG.Outpost.Checkpoint.SurveyCargo",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSurveyCheckpointTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Survey test world created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	AOutpostSurveyDock* Dock = World->SpawnActor<AOutpostSurveyDock>();
	AFactoryStation* Station = World->SpawnActor<AFactoryStation>();
	if (!TestNotNull(TEXT("Survey dock"), Dock) || !TestNotNull(TEXT("Stock source"), Station))
	{
		return false;
	}

	const FName Ore(TEXT("Ore"));
	const FName Alloy(TEXT("Alloy"));
	USurveyRegion* Region = NewObject<USurveyRegion>(Dock);
	Region->SurveyYield = {{Ore, 4}};
	Region->SurveySeconds = 2.0f;
	USurveyVesselPlan* Plan = NewObject<USurveyVesselPlan>(Dock);
	Plan->ConstructionCost = {{Alloy, 2}};
	Plan->Assembly = NewObject<UAssemblyDefinition>(Plan);
	for (const EPartSlot Slot : {EPartSlot::Body, EPartSlot::Thruster})
	{
		UPartDefinition* Part = NewObject<UPartDefinition>(Plan->Assembly);
		Part->Slot = Slot;
		Part->PartId = Slot == EPartSlot::Body ? FName(TEXT("Hull")) : FName(TEXT("Drive"));
		FAssemblyMount& Mount = Plan->Assembly->Mounts.AddDefaulted_GetRef();
		Mount.MountId = Part->PartId;
		Mount.Slot = Slot;
		Mount.Part = Part;
	}
	const FObjectProperty* RegionProperty = FindFProperty<FObjectProperty>(AOutpostSurveyDock::StaticClass(), TEXT("Region"));
	const FObjectProperty* PlanProperty = FindFProperty<FObjectProperty>(AOutpostSurveyDock::StaticClass(), TEXT("Plan"));
	const FObjectProperty* SourceProperty = FindFProperty<FObjectProperty>(AOutpostSurveyDock::StaticClass(), TEXT("StockSource"));
	if (!RegionProperty || !PlanProperty || !SourceProperty)
	{
		AddError(TEXT("Could not configure the survey dock"));
		return false;
	}
	RegionProperty->SetObjectPropertyValue_InContainer(Dock, Region);
	PlanProperty->SetObjectPropertyValue_InContainer(Dock, Plan);
	SourceProperty->SetObjectPropertyValue_InContainer(Dock, Station);

	UResourceInventoryComponent* Inventory = Station->GetProductionInventory();
	if (!TestTrue(TEXT("Vessel is built and dispatched"),
		Inventory->TryExchange({}, {{Alloy, 2}}) && Dock->TryBuildVessel() && Dock->TryDispatchSurvey()))
	{
		return false;
	}
	UOutpostCheckpointSave* Save = NewObject<UOutpostCheckpointSave>();
	Save->bVesselBuilt = true;
	TestTrue(TEXT("A live trip can be captured"), Dock->CaptureCargoProgress(Save->PendingSurveyCargo, Save->SurveySecondsRemaining));
	TestEqual(TEXT("Flight cargo is captured"), Save->PendingSurveyCargo.FindRef(Ore), 4);
	TestEqual(TEXT("Flight has remaining time"), Save->SurveySecondsRemaining, 2.0f);

	TArray<uint8> Data;
	if (!TestTrue(TEXT("Checkpoint serializes"), UGameplayStatics::SaveGameToMemory(Save, Data)))
	{
		return false;
	}
	const UOutpostCheckpointSave* Restored = Cast<UOutpostCheckpointSave>(UGameplayStatics::LoadGameFromMemory(Data));
	if (!TestNotNull(TEXT("Checkpoint deserializes"), Restored))
	{
		return false;
	}
	TestTrue(TEXT("Serialized flight is restorable"), Dock->CanRestoreProgress(Restored->bVesselBuilt, false, false,
		Restored->PendingSurveyCargo, Restored->SurveySecondsRemaining));
	TestFalse(TEXT("A timer without cargo is invalid"), Dock->CanRestoreProgress(true, false, false, {}, 1.0f));
	TestFalse(TEXT("Cargo without a vessel is invalid"), Dock->CanRestoreProgress(false, false, false, {{Ore, 4}}, 0.0f));
	TestFalse(TEXT("Nonpositive cargo is invalid"), Dock->CanRestoreProgress(true, false, false, {{Ore, 0}}, 0.0f));
	TestTrue(TEXT("Old checkpoints can omit cargo"), Dock->CanRestoreProgress(true, false, false, {}, 0.0f));

	Dock->RestoreProgress(true, false, false, Restored->PendingSurveyCargo, Restored->SurveySecondsRemaining);
	TestTrue(TEXT("Flight resumes from checkpoint"), Dock->IsSurveying());
	TestFalse(TEXT("A restored flight cannot dispatch again"), Dock->TryDispatchSurvey());
	TestEqual(TEXT("Restoring a flight does not deposit ore early"), Inventory->GetStock(Ore), 0);

	Dock->RestoreProgress(true, false, false, Restored->PendingSurveyCargo, 0.0f);
	TestFalse(TEXT("Cargo waiting at the dock is not in flight"), Dock->IsSurveying());
	TestTrue(TEXT("Stock can be filled to capacity"), Inventory->TryExchange({}, {{Ore, MAX_int32}}));
	TestFalse(TEXT("Blocked cargo remains pending"), Dock->TryDispatchSurvey());
	TestTrue(TEXT("Space can be freed"), Inventory->TryExchange({{Ore, 4}}, {}));
	TestTrue(TEXT("Waiting cargo can be delivered once"), Dock->TryDispatchSurvey());
	TestEqual(TEXT("Only one shipment was added"), Inventory->GetStock(Ore), MAX_int32);
	TestFalse(TEXT("No second delivery is possible"), Dock->TryDispatchSurvey());
	TestTrue(TEXT("Delivered cargo is cleared from the next checkpoint"),
		Dock->CaptureCargoProgress(Save->PendingSurveyCargo, Save->SurveySecondsRemaining) && Save->PendingSurveyCargo.IsEmpty());

	AFactoryConstructionSite* Site = World->SpawnActor<AFactoryConstructionSite>();
	AOutpostCheckpoint* Checkpoint = World->SpawnActor<AOutpostCheckpoint>();
	if (!TestNotNull(TEXT("Construction site"), Site) || !TestNotNull(TEXT("Checkpoint actor"), Checkpoint))
	{
		return false;
	}
	const FString SlotName = TEXT("SurveyCheckpointAutomation_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(SlotName, 0); };
	const UClass* CheckpointClass = AOutpostCheckpoint::StaticClass();
	const FStrProperty* SlotProperty = FindFProperty<FStrProperty>(CheckpointClass, TEXT("SaveSlot"));
	const FObjectProperty* StockProperty = FindFProperty<FObjectProperty>(CheckpointClass, TEXT("StockSource"));
	const FObjectProperty* ExtractorProperty = FindFProperty<FObjectProperty>(CheckpointClass, TEXT("ExtractorSite"));
	const FObjectProperty* DockProperty = FindFProperty<FObjectProperty>(CheckpointClass, TEXT("SurveyDock"));
	if (!SlotProperty || !StockProperty || !ExtractorProperty || !DockProperty)
	{
		AddError(TEXT("Could not configure the checkpoint actor"));
		return false;
	}
	SlotProperty->SetPropertyValue_InContainer(Checkpoint, SlotName);
	StockProperty->SetObjectPropertyValue_InContainer(Checkpoint, Station);
	ExtractorProperty->SetObjectPropertyValue_InContainer(Checkpoint, Site);
	DockProperty->SetObjectPropertyValue_InContainer(Checkpoint, Dock);
	Save->Stock = {{Ore, 17}};
	if (!TestTrue(TEXT("Seed checkpoint with prior stock"), UGameplayStatics::SaveGameToSlot(Save, SlotName, 0)))
	{
		return false;
	}
	Checkpoint->DispatchBeginPlay();
	TestFalse(TEXT("Saving waits for startup restoration"), Checkpoint->TrySaveCheckpoint());
	World->GetTimerManager().Tick(0.01f);
	TestEqual(TEXT("Startup restores the original stock"), Inventory->GetStock(Ore), 17);
	TestTrue(TEXT("Saving is available after restoration"), Checkpoint->TrySaveCheckpoint());
	return true;
}
#endif
