#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "../Character/TPSCharacter.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../UI/RPGMenu.h"
#include "../World/RPGSecretPassage.h"
#include "../World/RPGTreasure.h"

namespace StorageTest
{
	const FGuid Weapon(1,2,3,4), Armor(5,6,7,8), Boots(9,10,11,12);
	void Seed(FRPGProfile& P)
	{
		P.TownsVisited = 7;
		P.LastTown = 1;
		P.Level = 5;
		P.Experience = 12;
		P.StatPoints = 12;
		P.SkillRanks = {2,1,1,0};
		P.Gold = 135;
		P.Potions = 3;
		auto& Other = P.OtherCharacters[0];
		Other.LastTown = 2;
		Other.Level = 3;
		Other.StatPoints = 6;
		Other.SkillRanks = {1,1,0,0};
		auto Add = [&](FGuid Id, ERPGEquipmentSlot Part, ERPGSpecialOption Option, int32 Rank)
		{
			auto& Item = P.Equipment.AddDefaulted_GetRef();
			Item.Id = Id;
			Item.Slot = Part;
			Item.Grade = Option==ERPGSpecialOption::None ? ERPGGrade::Rare : ERPGGrade::Epic;
			Item.Secondary = Part==ERPGEquipmentSlot::Weapon ? ERPGEquipmentSlot::Armor : ERPGEquipmentSlot::Weapon;
			Item.Special = Option;
			Item.Enhancement = Rank;
			Item.Failures = 2;
		};
		Add(Weapon,ERPGEquipmentSlot::Weapon,ERPGSpecialOption::EmberBurst,7);
		Add(Armor,ERPGEquipmentSlot::Armor,ERPGSpecialOption::StarReflux,5);
		Add(Boots,ERPGEquipmentSlot::Boots,ERPGSpecialOption::None,3);
		P.Equipment.Last().bEquipped = true;
	}
	void Shot(const TCHAR* Name)
	{
		if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(
			FPaths::ProjectSavedDir()/TEXT("Automation")/(FString(Name)+TEXT(".png")),true,false);
	}
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FStorageStep,FAutomationTestBase*,Test,int32,Step);
bool FStorageStep::Update()
{
	using namespace StorageTest;
	auto* W = GEngine->GameViewport->GetWorld();
	auto* PC = W->GetFirstPlayerController();
	auto* Store = W->GetGameInstance()->GetSubsystem<URPGSaveSubsystem>();
	const auto& Cave = FSecretCave::All()[0];
	if (Step==0 || Step==7 || Step==10 || Step==15)
	{
		auto* Front = Cast<ARPGMenuController>(PC);
		if (!Test->TestTrue(TEXT("Menu loaded"),Front && Front->Menu)) return true;
		auto* Menu = Front->Menu.Get();
		if (Step==0)
		{
			auto Seeded = Store->MenuProfile();
			Seed(Seeded);
			Test->TestTrue(TEXT("Prepare distinct characters"),Store->SaveProfile(Seeded));
		}
		const auto& Profile = Store->MenuProfile();
		if (Step==10)
		{
			Test->TestTrue(TEXT("Reopened account retains selection, gear, vault and exploration"),
				Profile.bArcher && Profile.Equipment.Num()==1 && Profile.Equipment[0].Id==Weapon && Profile.Equipment[0].bEquipped &&
				Profile.SharedStorage.Num()==1 && Profile.SharedStorage[0].Id==Armor && Profile.StorageRevision==3 &&
				Profile.OpenedTreasures.Num()==2 && Profile.Gold==215 && Profile.Materials[1]==2);
		}
		if (!Menu->OnRoster()) Menu->ShowRoster(true);
		if (Step==7 || Step==15) Menu->SelectCard(Profile.OtherCharacters[0].CharacterId);
		Menu->Confirm();
		return true;
	}

	auto* Game = Cast<ARPGPlayerController>(PC);
	auto* Hero = Game ? Cast<ATPSCharacter>(Game->GetPawn()) : nullptr;
	if (!Test->TestTrue(TEXT("Playable world"),Hero && Hero->GetProgression())) return true;
	auto* Growth = Hero->GetProgression();
	const auto& P = Growth->GetProfileView();
	auto Back = [Game]()
	{
		Game->PauseMenu()->NativeOnPreviewKeyDown(FGeometry(),FKeyEvent(EKeys::Escape,FModifierKeysState(),0,false,0,0));
	};
	auto Chest = [&](FName Key, bool Revisit)
	{
		ARPGTreasure* Found = nullptr;
		for (TActorIterator<ARPGTreasure> It(W);It;++It) if (It->GetKey()==Key) Found = *It;
		if (!Test->TestNotNull(TEXT("Expected chest exists"),Found)) return;
		Hero->SetActorLocation(Found->GetActorLocation()+Found->GetActorForwardVector()*155+FVector(0,0,62),false,nullptr,ETeleportType::TeleportPhysics);
		Test->TestTrue(TEXT("Chest persisted across characters"),Found->GetActorEnableCollision()!=Revisit);
		Test->TestFalse(TEXT("No storage access in the field or cave"),Growth->TransferGear(Armor,false));
		Found->Interact_Implementation(Hero);
		Found->Interact_Implementation(Hero);
		Test->TestTrue(TEXT("Only one chest reward and one achievement"),!Found->GetActorEnableCollision() &&
			P.OpenedTreasures.Contains(Key) && P.OpenedTreasures.Num()==(Step==4 ? 1 : 2) &&
			P.Gold==215 && P.Materials[1]==2 && P.Potions==3);
	};
	switch (Step)
	{
	case 1:
		Test->TestTrue(TEXT("Sword in Hearth"),!P.bArcher && P.LastTown==1 && P.Level==5 && Game->CanUseTownMenu());
		Game->ToggleInventory();
		break;
	case 2:
		Shot(TEXT("StorageInventory"));
		break;
	case 3:
	{
		Game->OpenStorageFromInventory();
		auto* UI = Game->PauseMenu();
		if (!Test->TestTrue(TEXT("Inventory opens storage"),UI && UI->InStorage())) break;
		Test->TestFalse(TEXT("No equipped deposits"),UI->MoveItem(Boots,true));
		Test->TestFalse(TEXT("Unknown ID"),UI->MoveItem(FGuid::NewGuid(),true));
		const auto Before = P;
		const auto Slot = Store->SlotName;
		Store->SlotName.Empty();
		Test->TestFalse(TEXT("Save failure cancels deposit"),UI->MoveItem(Weapon,true));
		Store->SlotName = Slot;
		Test->TestTrue(TEXT("Both copies rolled back"),P.Equipment.Num()==3 && P.SharedStorage.IsEmpty() &&
			Store->MenuProfile().SharedStorage.IsEmpty() && Store->MenuProfile().Equipment.Num()==3);
		Test->TestTrue(TEXT("Deposit weapon once"),UI->MoveItem(Weapon,true) && !Growth->TransferGear(Weapon,true));
		Test->TestFalse(TEXT("Reject late save before transfer"),Store->SaveProfile(Before));
		Test->TestTrue(TEXT("Next deposit succeeds after rejection"),UI->MoveItem(Armor,true) && Store->GetLastError().IsEmpty());
		Test->TestTrue(TEXT("Only boots left equipped"),P.Equipment.Num()==1 && P.Equipment[0].Id==Boots && P.Equipment[0].bEquipped);
		Shot(TEXT("AccountStorage"));
		break;
	}
	case 4:
		if (!Game->PauseMenu()) break;
		Back();
		Test->TestTrue(TEXT("Back to inventory"),Game->HasEquipmentMenu() && !UGameplayStatics::IsGamePaused(W));
		Game->CloseMenus();
		Chest(TEXT("Canyon.Cairn"),false);
		UGameplayStatics::OpenLevel(W,Cave.Level);
		break;
	case 5:
	case 13:
		Chest(Cave.Chest,Step==13);
		if (Step==13) Test->TestTrue(TEXT("No repeated achievement popup"),Growth->LastAchievementTime()<0);
		UGameplayStatics::OpenLevel(W,Step==5 ? TEXT("RPG_EmberCanyon") : TEXT("RPG_StarGrove"));
		break;
	case 6:
	case 14:
		Game->OpenPauseMenu();
		Test->TestTrue(TEXT("Safe return to selection"),Game->LeaveGame(false));
		break;
	case 8:
	{
		Test->TestTrue(TEXT("Archer in Moonwell"),P.bArcher && P.LastTown==2 && P.Level==3 && P.Equipment.IsEmpty() &&
			P.SharedStorage.Num()==2 && P.OpenedTreasures.Num()==2 && P.Gold==215);
		Game->OpenPauseMenu();
		auto* UI = Game->PauseMenu();
		if (!Test->TestNotNull(TEXT("Pause"),UI)) break;
		UI->OpenStorage();
		if (!Test->TestTrue(TEXT("Pause opens storage"),UI->InStorage())) break;
		const auto Slot = Store->SlotName;
		Store->SlotName.Empty();
		Test->TestFalse(TEXT("Save failure cancels withdrawal"),UI->MoveItem(Weapon,false));
		Store->SlotName = Slot;
		Test->TestTrue(TEXT("Withdrawal rolled back"),P.Equipment.IsEmpty() && Store->MenuProfile().SharedStorage.Num()==2);
		Test->TestTrue(TEXT("Withdraw once"),UI->MoveItem(Weapon,false) && !Growth->TransferGear(Weapon,false));
		Test->TestTrue(TEXT("Original stats and option"),P.Equipment.Num()==1 && !P.Equipment[0].bEquipped &&
			P.Equipment[0].Id==Weapon && P.Equipment[0].Special==ERPGSpecialOption::EmberBurst &&
			P.Equipment[0].Enhancement==7 && P.Equipment[0].Failures==2 && P.Equipment[0].Grade==ERPGGrade::Epic &&
			P.Equipment[0].Secondary==ERPGEquipmentSlot::Armor);
		Shot(TEXT("StorageArcher"));
		break;
	}
	case 9:
		if (!Game->PauseMenu()) break;
		Back();
		Test->TestTrue(TEXT("Back to paused menu"),Game->PauseMenu() && !Game->PauseMenu()->InStorage() && UGameplayStatics::IsGamePaused(W));
		Game->CloseMenus();
		Test->TestTrue(TEXT("Archer equips transferred item"),Growth->SetEquipment(Weapon,true) && Growth->HasSpecial(ERPGSpecialOption::EmberBurst));
		Growth->MarkCombat();
		Test->TestFalse(TEXT("Combat blocks withdrawal"),Growth->TransferGear(Armor,false));
		break;
	case 11:
		Test->TestTrue(TEXT("Archer restored at own town"),P.bArcher && P.Level==3 && P.LastTown==2 &&
			P.SkillRanks[0]==1 && Growth->HasSpecial(ERPGSpecialOption::EmberBurst) && P.SharedStorage.Num()==1);
		UGameplayStatics::OpenLevel(W,TEXT("RPG_EmberCanyon"));
		break;
	case 12:
		Chest(TEXT("Canyon.Cairn"),true);
		UGameplayStatics::OpenLevel(W,Cave.Level);
		break;
	case 16:
		Test->TestTrue(TEXT("Original sword intact after restart and second switch"),!P.bArcher && P.LastTown==1 && P.Level==5 &&
			P.Experience==12 && P.SkillRanks[0]==2 && P.Equipment.Num()==1 && P.Equipment[0].Id==Boots &&
			P.Equipment[0].bEquipped && P.OtherCharacters[0].LastTown==2 && P.OtherCharacters[0].Level==3 &&
			P.OtherCharacters[0].Equipment.Num()==1 && P.OtherCharacters[0].Equipment[0].Id==Weapon &&
			P.OpenedTreasures.Num()==2 && P.Gold==215 && P.Materials[1]==2 && P.TownsVisited==7);
		Test->TestTrue(TEXT("Stored armor remains accessible"),Growth->TransferGear(Armor,false) && P.SharedStorage.IsEmpty() &&
			P.Equipment.Num()==2 && P.Equipment.Last().Special==ERPGSpecialOption::StarReflux);
		break;
	}
	return true;
}

// Run twice with the same isolated save, adding -RPGStorageResume to the second process.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountStorageTest,"UnrealTPS.Menu.AccountStorage",EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FAccountStorageTest::RunTest(const FString&)
{
	FString Slot;
	const bool Resume = FParse::Param(FCommandLine::Get(),TEXT("RPGStorageResume"));
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_")) ||
		UGameplayStatics::DoesSaveGameExist(Slot,0)!=Resume)
	{ AddError(TEXT("Requires a fresh RPGTest_ slot, or the same slot with -RPGStorageResume.")); return false; }
	const float Waits[] = {1,2,.4f,.35f,.55f,2,2,1,2,.55f,1,2,2,2,2,1,2};
	for (int32 Step=Resume ? 10 : 0; Step<(Resume ? UE_ARRAY_COUNT(Waits) : 10); ++Step)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Waits[Step]));
		ADD_LATENT_AUTOMATION_COMMAND(FStorageStep(this,Step));
	}
	return true;
}
#endif
