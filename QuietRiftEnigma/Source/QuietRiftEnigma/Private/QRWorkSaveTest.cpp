#include "QRSaveGameSystem.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "QRSaveSnapshotLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQRWorkSaveTest,"QuietRift.Colony.WorkSave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQRWorkSaveTest::RunTest(const FString& Parameters)
{
	// Exercise the actual reflected memory archive without touching a player slot.
	auto* Source=NewObject<UQRSaveGame>();
	auto& Data=Source->GameData;
	Data.SaveVersion=11;
	auto& Frame=Data.ColonyBuildables.AddDefaulted_GetRef();
	Frame.bFramed=true;
	Frame.BuildableGuid=FGuid::NewGuid();
	Frame.WallProgress=0.f;
	UQRSaveGameSystem::MigrateToCurrentVersion(Data);
	TestEqual(TEXT("Legacy wall is finished"),Frame.WallProgress,1.f);
	TestEqual(TEXT("Migrated schema"),Data.SaveVersion,QRCurrentSaveVersion);
	Frame.WallProgress=.375f;
	auto& Villager=Data.NPCActors.AddDefaulted_GetRef();
	Villager.Career.DeliveryCredit=EQRNPCRole::Miner;
	Villager.Career.DeliveryProduct=TEXT("MAT_STONE_CHUNK");
	Villager.Career.JobXP.SetNumZeroed(12);
	Villager.Career.JobXP[int32(EQRNPCRole::Miner)]=19;
	auto& Load=Villager.WorkPack.Items.AddDefaulted_GetRef();
	Load.ItemId=TEXT("MAT_STONE_CHUNK");
	Load.Quantity=2;
	auto& Tool=Villager.WorkPack.Items.AddDefaulted_GetRef();
	Tool.Durability=17.f;
	Tool.ItemId=TEXT("TOL_STONE_PICK");
	FQRWorkOrders Orders;
	Orders.Logs=7;
	Orders.Walls.Add(Frame.BuildableGuid);
	FQRSaveSnapshot::CaptureWorkOrders(Orders,Data);

	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Write archive"),UGameplayStatics::SaveGameToMemory(Source,Bytes))) return false;
	auto* Read=Cast<UQRSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
	if (!TestNotNull(TEXT("Read archive"),Read)) return false;
	auto& Result=Read->GameData;
	UQRSaveGameSystem::MigrateToCurrentVersion(Result);
	if (!TestEqual(TEXT("Villager"),Result.NPCActors.Num(),1) ||
		!TestEqual(TEXT("Frame"),Result.ColonyBuildables.Num(),1)) return false;
	const auto& Person=Result.NPCActors[0];
	if (!TestEqual(TEXT("Pack slots"),Person.WorkPack.Items.Num(),2)) return false;
	TestEqual(TEXT("Cargo"),Person.WorkPack.Items[0].Quantity,2);
	TestEqual(TEXT("Tool wear"),Person.WorkPack.Items[1].Durability,17.f);
	TestEqual(TEXT("Build progress"),Result.ColonyBuildables[0].WallProgress,.375f);
	TestTrue(TEXT("Unpaid work"),Person.Career.DeliveryCredit==EQRNPCRole::Miner);
	TestTrue(TEXT("Trade experience"),Person.Career.JobXP==Villager.Career.JobXP);
	FQRWorkOrders Restored;
	FQRSaveSnapshot::ApplyWorkOrders(Restored,Result);
	TestTrue(TEXT("Unique wall IDs"),Restored.Walls==Orders.Walls);
	TestEqual(TEXT("Log reserve"),Restored.Logs,7);
	return true;
}
#endif
