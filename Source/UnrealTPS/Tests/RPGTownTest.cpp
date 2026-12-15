#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "Components/SkeletalMeshComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Widgets/Input/SButton.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../World/RPGTownNPC.h"
#include "../Enemy/EnemyCharacter.h"
#include "../UI/RPGTownWidget.h"

namespace TownTest
{
	void Buttons(SWidget& Node,TArray<TSharedRef<SButton>>& Out)
	{
		if (Node.GetType()==FName(TEXT("SButton"))) Out.Add(StaticCastSharedRef<SButton>(Node.AsShared()));
		FChildren* Children=Node.GetChildren();
		for (int32 I=0; Children && I<Children->Num(); ++I) Buttons(Children->GetChildAt(I).Get(),Out);
	}
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FTownStep,FAutomationTestBase*,Test,int32,Stage);
bool FTownStep::Update()
{
	UWorld* World=GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
	auto* PC=World ? Cast<ARPGPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Player=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Test->TestNotNull(TEXT("Town player"),Player)) return true;
	auto* Growth=Player->GetProgression();
	const auto& P=Growth->GetProfileView();
	FString Slot;
	FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot);
	TMap<ERPGTownRole,ARPGTownNPC*> Services;
	for (TActorIterator<ARPGTownNPC> It(World);It;++It) Services.Add(It->Service,*It);
	if (!Test->TestEqual(TEXT("Three town roles"),Services.Num(),3)) return true;
	auto* Merchant=Services[ERPGTownRole::Merchant];
	auto* Alchemist=Services[ERPGTownRole::Alchemist];
	auto* Ranger=Services[ERPGTownRole::Ranger];
	auto Visit=[&](ARPGTownNPC* NPC)
	{
		PC->CloseMenus();
		const FVector Forward=NPC->GetActorForwardVector();
		Player->SetActorLocation(NPC->GetActorLocation()+Forward*180+FVector(0,0,24),false,nullptr,ETeleportType::TeleportPhysics);
		Player->SetActorRotation((-Forward).Rotation());
		PC->SetControlRotation(FRotator(-8,(-Forward).Rotation().Yaw,0));
		Test->TestNotNull(TEXT("Villager mesh"),NPC->Body->GetSkeletalMeshAsset());
		Test->TestTrue(TEXT("NPC access"),NPC->CanInteract_Implementation(Player));
	};
	auto Shot=[](const TCHAR* Name)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation")/(FString(Name)+TEXT(".png")),true,false);
	};
	auto Click=[&](int32 Index)
	{
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World,Widgets,URPGTownWidget::StaticClass());
		if (!Test->TestEqual(TEXT("One service widget"),Widgets.Num(),1)) return;
		TArray<TSharedRef<SButton>> Buttons;
		TownTest::Buttons(Widgets[0]->TakeWidget().Get(),Buttons);
		if (Test->TestTrue(TEXT("Service button available"),Buttons.IsValidIndex(Index))) Buttons[Index]->SimulateClick();
	};
	auto Key=[&](FKey Input)
	{
		for (auto Event : {IE_Pressed,IE_Released})
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(Input,Event,1.f,-1,FInputDeviceId::CreateFromInternalId(0)));
	};
	switch (Stage)
	{
	case 0:
	{
		auto Setup = Growth->GetProfile();
		Setup.Herbs=4;
		Setup.Gold=150;
		for (int32 I=0; I<5; ++I)
		{
			auto& Gear=Setup.Equipment.AddDefaulted_GetRef();
			Gear.Id=FGuid::NewGuid(); Gear.Slot=ERPGEquipmentSlot(I%3);
			Gear.Secondary=ERPGEquipmentSlot((I+1)%3);
			Gear.Grade=ERPGGrade(I); Gear.bGuardian=I==4;
			Gear.Enhancement=I; Gear.bEquipped=I==2;
		}
		Test->TestTrue(TEXT("Create display loadout"),Growth->RestoreProfile(Setup));
		Test->TestEqual(TEXT("Secondary affects damage"),Growth->GetEquipmentBonus(ERPGEquipmentSlot::Weapon),2.f);
		Test->TestFalse(TEXT("Remote purchases blocked"),Growth->BuyStone(Merchant));
		Visit(Merchant);
		break;
	}
	case 101: Shot(TEXT("TownSquare")); break;
	case 105: Shot(TEXT("TownGarden")); break;
	case 108: Shot(TEXT("TownGate")); break;
	case 1: Key(EKeys::F); break;
	case 2: Test->TestTrue(TEXT("F merchant"),PC->GetTownService()==Merchant); Shot(TEXT("TownMerchant")); break;
	case 3:
		if (P.Equipment.Num()!=5) { Test->AddError(TEXT("Unexpected inventory")); break; }
		Test->TestFalse(TEXT("Equipped sale blocked"),Growth->SellGear(Merchant,P.Equipment[2].Id));
		Click(1);
		Test->TestEqual(TEXT("Stone purchased"),P.Materials[1],1);
		Click(2);
		Test->TestEqual(TEXT("No instant sale"),P.Equipment.Num(),5);
		Shot(TEXT("TownSale"));
		break;
	case 4:
		Click(1);
		Test->TestEqual(TEXT("Sale cancelled"),P.Equipment.Num(),5);
		Click(2);
		Click(2);
		Test->TestEqual(TEXT("Sold once"),P.Equipment.Num(),4);
		Test->TestEqual(TEXT("Sale gold"),P.Gold,int64(130));
		Visit(Alchemist);
		break;
	case 5: Key(EKeys::F); break;
	case 6: Test->TestTrue(TEXT("F alchemist"),PC->GetTownService()==Alchemist); Shot(TEXT("TownAlchemist")); break;
	case 7:
		Test->TestFalse(TEXT("Merchant out of reach"),Growth->BuyStone(Merchant));
		Click(1); Click(1);
		Test->TestTrue(TEXT("Brew costs"), P.Potions==2 && P.Herbs==2 && P.Gold==100);
		Visit(Ranger);
		break;
	case 8: Key(EKeys::F); break;
	case 9: Test->TestTrue(TEXT("F ranger"),PC->GetTownService()==Ranger); Shot(TEXT("TownRanger")); break;
	case 10:
	{
		Click(7); // Dismiss, story, four dungeon orders, weapon, armor.
		Test->TestTrue(TEXT("Chosen armor"),P.HuntKills==0 && P.HuntSlot==ERPGEquipmentSlot::Armor);
		Test->TestFalse(TEXT("Cannot claim early"), Growth->ManageHunt(Ranger,P.HuntSlot));
		PC->CloseMenus();
		int32 Kills=0;
		for (TActorIterator<AEnemyCharacter> It(World); It && Kills<5; ++It)
		{
			if (!It->FieldRegion || It->HealthComponent->IsDead()) continue;
			It->HealthComponent->Die(PC,Player);
			It->GrantDeathRewards(PC);
			++Kills;
			Test->TestEqual(TEXT("One credit per kill"), P.HuntKills,Kills);
		}
		Test->TestEqual(TEXT("Completed hunt"),P.HuntKills,5);
		Test->TestTrue(TEXT("Field gear by fourth kill"),P.Equipment.Num()>=5);
		PC->Interact();
		break;
	}
	case 11:
	{
		Click(6);
		if (P.Equipment.IsEmpty()) { Test->AddError(TEXT("Missing bounty")); break; }
		const auto& Reward=P.Equipment.Last();
		Test->TestTrue(TEXT("Rare armor reward"), P.HuntKills==-1 && Reward.Slot==ERPGEquipmentSlot::Armor && Reward.Grade==ERPGGrade::Rare);
		Test->TestTrue(TEXT("Repeat contract"), Growth->ManageHunt(Ranger,ERPGEquipmentSlot::Boots) && P.HuntKills==0);
		PC->CloseMenus(); PC->ToggleInventory();
		break;
	}
	case 12: Shot(TEXT("TownLoot")); break;
	case 13:
		PC->CloseMenus();
		Test->TestFalse(TEXT("No potion wasted at full health"), Growth->UsePotion());
		Player->SetActorLocation(FVector(6100,500,110));
		Player->GetHealthComponent()->TakeDamage(Player->GetHealthComponent()->GetMaxHealth()*.60f);
		Key(EKeys::Q);
		break;
	case 14:
	{
		Test->TestTrue(TEXT("Q heals 35 percent"),P.Potions==1 && FMath::IsNearlyEqual(Player->GetHealthComponent()->GetHealthPercent(),.75f));
		Test->TestFalse(TEXT("Cooldown blocks second potion"),Growth->UsePotion());
		auto* Save=Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
		Test->TestTrue(TEXT("Gear and town state saved"), Save && Save->Version==URPGSaveGame::CurrentVersion && Save->Profile.Potions==1 &&
			Save->Profile.HuntSlot==ERPGEquipmentSlot::Boots && Save->Profile.HuntKills==0 &&
			Save->Profile.Equipment.Num()==P.Equipment.Num() && Growth->GetGrowthData()->IsValidProfile(Save->Profile));
		Shot(TEXT("TownHunt"));
		break;
	}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTownServicesTest,"UnrealTPS.UI.TownServices",EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FTownServicesTest::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_")))
	{
		AddError(TEXT("Isolated RPGTest_ save required."));
		return false;
	}
	for (int32 Stage=0; Stage<15; ++Stage)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Stage==0 ? 3.f : .8f));
		if (Stage==1 || Stage==5 || Stage==8)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FTownStep(this,Stage+100));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
		}
		ADD_LATENT_AUTOMATION_COMMAND(FTownStep(this,Stage));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.6f));
	return true;
}
#endif
