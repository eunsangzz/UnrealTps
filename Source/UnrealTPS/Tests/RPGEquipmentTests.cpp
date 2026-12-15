#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/AutomationCommon.h"
#include "Editor.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "../World/RPGWorldGameMode.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "UnrealClient.h"
#include "../RPG/RPGEquipmentData.h"
#include "../RPG/RPGProgressionComponent.h"
#include "RPGTestProfile.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../World/RPGEquipmentActor.h"
#include "../World/RPGFieldSpawn.h"
#include "../World/RPGRegion.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Enemy/EnemyCharacter.h"
#include "../Enemy/RuinsGuardian.h"
#include "../UI/RPGEquipmentWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGEquipmentRulesTest,"UnrealTPS.Equipment.Rules",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRPGEquipmentRulesTest::RunTest(const FString&)
{
 const auto* Data=GetDefault<URPGEquipmentData>();
 TestTrue(TEXT("First ten boss rolls legendary"),Data->RollGrade(1,true,9)==ERPGGrade::Legendary);
 TestTrue(TEXT("Lowest boss roll is rare"),Data->RollGrade(1,true,99)==ERPGGrade::Rare);
 TestTrue(TEXT("Higher level gear table"),Data->RollGrade(4,false,0)==ERPGGrade::Epic);
 FRPGEquipmentInstance TestGear; TestGear.Id=FGuid::NewGuid(); TestGear.Grade=ERPGGrade::Legendary;
 TestGear.Secondary=ERPGEquipmentSlot::Armor; TestGear.bGuardian=true;
 TestEqual(TEXT("Guardian trait"),Data->ItemBonus(TestGear,ERPGEquipmentSlot::Armor),10.f);
 TestEqual(TEXT("Legendary weapon bonus"),Data->ItemBonus(TestGear,ERPGEquipmentSlot::Weapon),13.f);
 TestGear.Grade=ERPGGrade(80);
 TestFalse(TEXT("Corrupt grade rejected"),Data->IsValidInventory({TestGear},{0,0,0}));
 TestEqual(TEXT("Weapon +10"),Data->Bonus(ERPGEquipmentSlot::Weapon,10),25.f);
 TestEqual(TEXT("Armor +10"),Data->Bonus(ERPGEquipmentSlot::Armor,10),40.f);
 TestTrue(TEXT("Boot speed capped"),FMath::IsNearlyEqual(Data->Bonus(ERPGEquipmentSlot::Boots,10),.1f));
 for(int32 Level=0;Level<10;++Level)
 {
  FRPGEquipmentInstance Item; Item.Id=FGuid::NewGuid(); Item.Enhancement=Level;
  const int32 Attempts=Level<3 ? 9 : 20;
  TestEqual(TEXT("Base chance at target boundary"),Data->Chance(Item),Level<3 ? 20 : 5);
  for(int32 Fail=0;Fail<Attempts;++Fail)
  {
   Item.Failures=Fail;
   TestEqual(TEXT("Additive pity"),Data->Chance(Item),FMath::Min(100,(Level<3 ? 20 : 5)+Fail*(Level<3 ? 10 : 5)));
   TestTrue(TEXT("Every reachable failure state valid"),Data->IsValidInventory({Item},{0,0,0}));
  }
  TestEqual(TEXT("Guaranteed terminal attempt"),Data->Chance(Item),100);
 }
 FRPGEquipmentInstance Invalid; Invalid.Id=FGuid::NewGuid(); Invalid.Enhancement=10; Invalid.Failures=1;
 TestFalse(TEXT("Max item cannot retain failure count"),Data->IsValidInventory({Invalid},{0,0,0}));
 Invalid.Failures=0;
 TestFalse(TEXT("Duplicate identity rejected"),Data->IsValidInventory({Invalid,Invalid},{0,0,0}));
 TestFalse(TEXT("Negative material rejected"),Data->IsValidInventory({}, {-1,0,0}));
 FRPGEquipmentInstance Second=Invalid; Second.Id=FGuid::NewGuid(); Invalid.bEquipped=Second.bEquipped=true;
 TestFalse(TEXT("Two equipped weapons rejected"),Data->IsValidInventory({Invalid,Second},{0,0,0}));
 return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRPGEquipmentVerify,FAutomationTestBase*,Test,int32,Stage);
bool FRPGEquipmentVerify::Update()
{
 UWorld* World=GEditor ? GEditor->PlayWorld : nullptr;
 if(!World) { Test->AddError(TEXT("Equipment PIE world missing")); return true; }
 auto* PC=Cast<ARPGPlayerController>(World->GetFirstPlayerController());
 auto* Player=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
 auto* P=Player ? Player->GetProgression() : nullptr;
 if(!P) { Test->AddError(TEXT("Equipment PIE player missing")); return true; }
 ARPGEquipmentActor* Smith=nullptr;
 TArray<ARPGEquipmentActor*> Ores;
 for(TActorIterator<ARPGEquipmentActor> It(World);It;++It) { if(It->bBlacksmith) Smith=*It; else Ores.Add(*It); }
 if(!Smith || Ores.Num()!=6) { Test->AddError(TEXT("Expected 1 smith and 6 ore nodes")); return true; }
 auto Approach=[&](AActor* Actor)
 {
  Player->SetActorLocation(Actor->GetActorLocation()+FVector(-140,0,100),false,nullptr,ETeleportType::TeleportPhysics);
  Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
  Player->GetCharacterMovement()->StopMovementImmediately(); PC->SetControlRotation(FRotator(-15,0,0));
 };
 auto Menus=[&](){ TArray<UUserWidget*> Widgets; UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World,Widgets,URPGEquipmentWidget::StaticClass()); return Widgets.Num(); };
 if(Stage==0)
 {
  P->RestoreProfile(RPGTestFreshProfile(P->GetProfileView()));
  for(TActorIterator<ARPGFieldSpawn> It(World);It;++It) It->SetActorTickEnabled(false);
  for(TActorIterator<AEnemyCharacter> It(World);It;++It) { It->SetActorTickEnabled(false); if(It->GetController()) It->GetController()->Destroy(); }
  Test->TestFalse(TEXT("Cannot craft away from smith"),P->CraftEquipment(ERPGEquipmentSlot::Weapon));
  Approach(Smith);
  Test->TestTrue(TEXT("Smith accessible"),P->CanUseBlacksmith());
  Test->TestFalse(TEXT("Cannot craft without ore"),P->CraftEquipment(ERPGEquipmentSlot::Weapon));
  P->GrantMaterial(ERPGMaterial::Ore,40); P->GrantMaterial(ERPGMaterial::Stone,2000); P->GrantMaterial(ERPGMaterial::Core,100);
  for(int32 I=0;I<3;++I) Test->TestTrue(TEXT("Craft each slot"),P->CraftEquipment(ERPGEquipmentSlot(I)));
  Test->TestTrue(TEXT("Duplicate craft supported"),P->CraftEquipment(ERPGEquipmentSlot::Weapon));
  Test->TestEqual(TEXT("Craft consumes ore"),P->GetProfile().Materials[0],0);
  const auto Inventory=P->GetProfile().Equipment;
  if(!Test->TestEqual(TEXT("Four items crafted"),Inventory.Num(),4)) return true;
  Test->TestTrue(TEXT("Unique duplicate item identity"),Inventory[0].Id!=Inventory[3].Id);
  const float BaseMelee=P->GetStat(ERPGStat::Melee), BaseRanged=P->GetStat(ERPGStat::Ranged);
  for(int32 I=0;I<3;++I) Test->TestTrue(TEXT("Equip slot"),P->SetEquipment(Inventory[I].Id,true));
  Test->TestEqual(TEXT("Melee equipment applied"),P->GetStat(ERPGStat::Melee),BaseMelee+5);
  Test->TestEqual(TEXT("Ranged unaffected"),P->GetStat(ERPGStat::Ranged),BaseRanged);
  Test->TestTrue(TEXT("Boots affect actual walk speed"),FMath::IsNearlyEqual(Player->GetCharacterMovement()->MaxWalkSpeed,420.f*1.03f,.01f));
  Test->TestTrue(TEXT("Replacing equipped item"),P->SetEquipment(Inventory[3].Id,true));
  Test->TestFalse(TEXT("Previous instance unequipped"),P->GetProfile().Equipment[0].bEquipped);
  Test->TestTrue(TEXT("Restore first weapon"),P->SetEquipment(Inventory[0].Id,true));
  for(int32 Level=0;Level<10;++Level)
  {
   const int32 Failures=Level<3 ? 8 : 19;
   for(int32 I=0;I<Failures;++I) Test->TestTrue(TEXT("Valid failed attempt spends materials"),P->ResolveEnhancement(Inventory[0].Id,99));
   Test->TestEqual(TEXT("Failed attempts preserve level"),P->GetProfile().Equipment[0].Enhancement,Level);
   Test->TestEqual(TEXT("Pity reaches 100"),URPGEquipmentData::Chance(P->GetProfile().Equipment[0]),100);
   Test->TestTrue(TEXT("100 percent succeeds for worst roll"),P->ResolveEnhancement(Inventory[0].Id,99));
   Test->TestEqual(TEXT("Success increments level"),P->GetProfile().Equipment[0].Enhancement,Level+1);
   Test->TestEqual(TEXT("Success resets pity"),P->GetProfile().Equipment[0].Failures,0);
  }
  Test->TestEqual(TEXT("Only +10 consumes cores, including failures"),P->GetProfile().Materials[2],80);
  Test->TestFalse(TEXT("Max enhancement rejected"),P->EnhanceEquipment(Inventory[0].Id));
  P->ResolveEnhancement(Inventory[1].Id,99);
  const FRPGProfile Saved=P->GetProfile();
  FString Slot; FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot);
  auto* Disk=Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
  Test->TestTrue(TEXT("Equipment autosaved"),Disk && Disk->Version==URPGSaveGame::CurrentVersion && Disk->Profile.Equipment.Num()==4);
  if(Disk) { P->RestoreProfile(RPGTestFreshProfile(P->GetProfileView())); P->RestoreProfile(Disk->Profile); }
  Test->TestEqual(TEXT("Pity survives disk restore"),P->GetProfile().Equipment[1].Failures,1);
  Test->TestEqual(TEXT("Equipped bonuses survive restore"),P->GetEquipmentBonus(ERPGEquipmentSlot::Weapon),25.f);
  auto Forge=Saved;
  Forge.Equipment[1].Enhancement=3;
  Forge.Equipment[1].Failures=0;
  P->RestoreProfile(Forge);
  const FGuid TemperId=Forge.Equipment[1].Id;
  Test->TestFalse(TEXT("Missing crystals cannot consume stones"),P->TemperEquipment(TemperId));
  Test->TestEqual(TEXT("Rejected payment unchanged"),P->GetProfile().Materials[1],Forge.Materials[1]);
  Forge.Embers=18; Forge.StarCrystals=18;
  P->RestoreProfile(Forge);
  for (int32 Rank=4; Rank<=10; ++Rank)
   Test->TestTrue(TEXT("Crystal temper succeeds"),P->TemperEquipment(TemperId));
  Test->TestEqual(TEXT("All seven ranks awarded"),P->GetProfile().Equipment[1].Enhancement,10);
  Test->TestEqual(TEXT("Mine crystals consumed"),P->GetProfile().Embers,0);
  Test->TestEqual(TEXT("Sanctum crystals consumed"),P->GetProfile().StarCrystals,0);
  Test->TestEqual(TEXT("Final temper still consumes one core"),P->GetProfile().Materials[2],Saved.Materials[2]-1);
  Test->TestEqual(TEXT("Regular stones also consumed"),P->GetProfile().Materials[1],Saved.Materials[1]-49);
  P->RestoreProfile(Saved);
  // A legacy save migrates without losing existing progression or completion flags.
  const FString LegacySlot=Slot+TEXT("_Legacy");
  auto* Legacy=NewObject<URPGSaveGame>(); Legacy->Version=2; Legacy->Profile=FRPGProfile(); Legacy->Profile.SkillRanks={0,0}; Legacy->Profile.Herbs=2; Legacy->Profile.Gold=123; Legacy->Profile.bRuinsGuardianDefeated=true;
  UGameplayStatics::SaveGameToSlot(Legacy,LegacySlot,0);
  auto* Migration=NewObject<URPGSaveSubsystem>(World->GetGameInstance()); Migration->SlotName=LegacySlot; Migration->LoadInto(P);
  Test->TestTrue(TEXT("Legacy progress preserved"),P->GetProfile().Herbs==2 && P->GetProfile().Gold==123 && P->GetProfile().bRuinsGuardianDefeated);
  Test->TestEqual(TEXT("Legacy equipment starts empty"),P->GetProfile().Equipment.Num(),0);
  Test->TestTrue(TEXT("Original v2 backed up"),UGameplayStatics::DoesSaveGameExist(LegacySlot+TEXT("_v2_backup"),0));
  UGameplayStatics::DeleteGameInSlot(LegacySlot,0); UGameplayStatics::DeleteGameInSlot(LegacySlot+TEXT("_v2_backup"),0);
  P->RestoreProfile(Saved);
  PC->ToggleEquipment(); PC->ToggleInventory();
  Test->TestEqual(TEXT("P and I coexist"),Menus(),2);
  Test->TestFalse(TEXT("Live menus do not pause world"),UGameplayStatics::IsGamePaused(World));
  PC->CloseTopEquipmentMenu(); Test->TestEqual(TEXT("Esc closes one window"),Menus(),1);
  PC->ToggleInventory();
 }
 if(Stage==1) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation/EquipmentAndBag.png"),true,false);
 if(Stage==2)
 {
  PC->ToggleStats(); Test->TestEqual(TEXT("C replaces P/I"),Menus(),0);
  Test->TestTrue(TEXT("C retains pause"),UGameplayStatics::IsGamePaused(World));
  PC->HandleEquipmentKey(EKeys::P); Test->TestFalse(TEXT("P leaves paused menu"),UGameplayStatics::IsGamePaused(World));
  PC->CloseMenus();
  Approach(Smith); PC->Interact(); Test->TestTrue(TEXT("F opens blacksmith"),PC->HasEquipmentMenu());
 }
 if(Stage==3) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation/EquipmentBlacksmith.png"),true,false);
 if(Stage==4)
 {
  TArray<UUserWidget*> Windows; UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World,Windows,URPGEquipmentWidget::StaticClass());
  auto Example=P->GetProfile();
  Example.Equipment[1].Enhancement=5;
  Example.Embers=6; Example.StarCrystals=6;
  P->RestoreProfile(Example);
  for(auto* Window:Windows) CastChecked<URPGEquipmentWidget>(Window)->SetEnhancementTab(true);
 }
 if(Stage==5) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation/EquipmentEnhancement.png"),true,false);
 if(Stage==6)
 {
  auto Reset=P->GetProfile(); Reset.Equipment[1].Enhancement=0;
  P->RestoreProfile(Reset);
  PC->CloseMenus(); Approach(Ores[0]); P->CombatUntil=-1;
  auto* Settings=DuplicateObject<URPGEquipmentData>(P->GetEquipmentData(),P); P->EquipmentData=Settings; Settings->RespawnSeconds=1;
  Approach(Ores[1]); Ores[1]->Interact_Implementation(Player);
  P->MarkCombat(); Ores[1]->Tick(4);
  Test->TestEqual(TEXT("Attacking cancels mining"),P->GetProfile().Materials[0],0);
  P->CombatUntil=-1; Approach(Ores[0]);
  Ores[0]->Interact_Implementation(Player); Ores[0]->Tick(1);
  Test->TestEqual(TEXT("No ore before completion"),P->GetProfile().Materials[0],0);
  Player->SetActorLocation(Player->GetActorLocation()+FVector(10,0,0)); Ores[0]->Tick(3);
  Test->TestEqual(TEXT("Moving cancels without reward"),P->GetProfile().Materials[0],0);
  Approach(Ores[0]); Ores[0]->Interact_Implementation(Player); PC->ToggleInventory(); PC->CloseMenus(); Ores[0]->Tick(4);
  Test->TestEqual(TEXT("Menu cancels mining"),P->GetProfile().Materials[0],0);
  Ores[0]->Interact_Implementation(Player); Ores[0]->Tick(3.1f);
  Test->TestEqual(TEXT("Mining deposits two ores"),P->GetProfile().Materials[0],2);
  Ores[0]->Interact_Implementation(Player); Ores[0]->Tick(4);
  Test->TestEqual(TEXT("Depleted node gives no duplicate"),P->GetProfile().Materials[0],2);
  Test->TestFalse(TEXT("Node depleted"),Ores[0]->IsAvailable());
  const float Before=Player->GetHealthComponent()->GetCurrentHealth();
  PC->ToggleEquipment(); PC->ToggleInventory();
  const float Applied=Player->GetHealthComponent()->TakeDamage(11,nullptr,nullptr);
  Test->TestTrue(TEXT("Armor reduces actual damage"),FMath::IsNearlyEqual(Applied,10.f,.01f));
  Test->TestTrue(TEXT("Damage applied"),Player->GetHealthComponent()->GetCurrentHealth()<Before);
  Test->TestFalse(TEXT("Damage closes live menus"),PC->HasAnyRPGMenu());
  Test->TestFalse(TEXT("Combat blocks equipment"),P->SetEquipment(P->GetProfile().Equipment[0].Id,false));
  P->CombatUntil=-1;
  // Field drops use only field enemies, with per-enemy duplicate protection.
  Settings->StoneDropPercent=100; Settings->CoreDropPercent=100;
  auto Due=P->GetProfile(); Due.KillsWithoutGear=URPGEquipmentData::GuaranteedKill-1;
  Test->TestTrue(TEXT("Load dry streak"),P->RestoreProfile(Due));
  auto* Enemy=World->SpawnActor<AEnemyCharacter>(Player->GetActorLocation()+FVector(600,0,0),FRotator::ZeroRotator);
  for(TActorIterator<ARPGRegion> It(World);It;++It) if(!It->bSafeZone) { Enemy->FieldRegion=*It; break; }
  const int32 Stones=P->GetProfile().Materials[1]; Enemy->HealthComponent->TakeDamage(100000,PC,Player); Enemy->GrantDeathRewards(PC);
  Test->TestEqual(TEXT("Field loot once per enemy"),P->GetProfile().Materials[1],Stones+1);
  Test->TestEqual(TEXT("Guaranteed field drop, even after duplicate reward call"),P->GetProfile().Equipment.Num(),5);
  Test->TestEqual(TEXT("Guaranteed drop resets counter"),P->GetProfile().KillsWithoutGear,0);
  const int32 Cores=P->GetProfile().Materials[2];
  const int64 Gold=P->GetProfile().Gold;
  for(int32 I=0;I<2;++I)
  {
   auto* Boss=World->SpawnActor<ARuinsGuardian>(Player->GetActorLocation()+FVector(1000,0,0),FRotator::ZeroRotator);
   Boss->Activate(Player); Boss->HealthComponent->TakeDamage(100000,PC,Player); Boss->GrantDeathRewards(PC); Boss->Destroy();
  }
  Test->TestEqual(TEXT("Repeated bosses grant one core each"),P->GetProfile().Materials[2],Cores+2);
  Test->TestEqual(TEXT("Boss gold only once"),P->GetProfile().Gold,Gold+200);
  Settings->CoreDropPercent=0;
  auto* NoDrop=World->SpawnActor<ARuinsGuardian>(Player->GetActorLocation()+FVector(1000,0,0),FRotator::ZeroRotator);
  NoDrop->Activate(Player); NoDrop->HealthComponent->TakeDamage(100000,PC,Player); NoDrop->Destroy();
  Test->TestEqual(TEXT("Every guardian grants exactly one item"),P->GetProfile().Equipment.Num(),8);
  for (const auto& Gear:P->GetProfileView().Equipment)
   if (Gear.bGuardian) Test->TestTrue(TEXT("Guardian gear at least rare"),Gear.Grade>=ERPGGrade::Rare);
  Test->TestEqual(TEXT("Failed boss roll gives no core"),P->GetProfile().Materials[2],Cores+2);
  Approach(Smith); P->CombatUntil=-1;
  Player->GetHealthComponent()->Die();
  World->GetAuthGameMode<ARPGWorldGameMode>()->RespawnInTown(PC);
 }
 if(Stage==7 || Stage==8)
 {
  if(Stage==7) Test->TestTrue(TEXT("Ore regrows after configured delay"),Ores[0]->IsAvailable());
  const auto Profile=P->GetProfile();
  Test->TestEqual(TEXT("Respawn/new session retains crafted and dropped gear"),Profile.Equipment.Num(),8);
  if(Profile.Equipment.Num()==8)
  {
   Test->TestTrue(TEXT("Guardian gear restored"), Profile.Equipment.Last().bGuardian);
   Test->TestEqual(TEXT("Respawn/new session retains +10"),Profile.Equipment[0].Enhancement,10);
   Test->TestEqual(TEXT("Respawn/new session retains failure bonus"),Profile.Equipment[1].Failures,1);
   Test->TestTrue(TEXT("Respawn/new session retains equipped state"),Profile.Equipment[0].bEquipped);
  }
  Test->TestEqual(TEXT("Respawn/new session retains materials"),Profile.Materials[0],2);
 }
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGEquipmentPIETest,"UnrealTPS.Equipment.PIEFlow",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRPGEquipmentPIETest::RunTest(const FString&)
{
 FString Slot; if(!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_"))) { AddError(TEXT("Isolated save slot required")); return false; }
 UGameplayStatics::DeleteGameInSlot(Slot,0);
 ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/RPG_Adventure")));
 FRequestPlaySessionParams Params;
 Params.bAllowOnlineSubsystem=false;
 Params.EditorPlaySettings=NewObject<ULevelEditorPlaySettings>();
 Params.EditorPlaySettings->AddToRoot();
 Params.EditorPlaySettings->NewWindowWidth=1280;
 Params.EditorPlaySettings->NewWindowHeight=720;
 ADD_LATENT_AUTOMATION_COMMAND(FStartPIEForAutomationCommand(Params));
 ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3));
 for(int32 Stage=0;Stage<8;++Stage)
 {
  ADD_LATENT_AUTOMATION_COMMAND(FRPGEquipmentVerify(this,Stage));
  ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2));
 }
 ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
 ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1));
 ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
 ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3));
 ADD_LATENT_AUTOMATION_COMMAND(FRPGEquipmentVerify(this,8));
 ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
 return true;
}
#endif
