#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Engine/Engine.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "../Character/TPSCharacter.h"
#include "../UI/RPGMenu.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../World/RPGWorldGameMode.h"

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FMenuJourneyStep, FAutomationTestBase*, Test, int32, Step);
bool FMenuJourneyStep::Update()
{
	UWorld* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
	auto* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!Test->TestNotNull(TEXT("Player controller"),PC)) return true;
	auto* Store = World->GetGameInstance()->GetSubsystem<URPGSaveSubsystem>();
	auto Shot = [](const TCHAR* File)
	{
		if (FApp::CanEverRender())
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation")/(FString(File)+TEXT(".png")),true,false);
	};
	auto Press = [](URPGMenuWidget* Screen, const FKey Key)
	{
		Screen->NativeOnPreviewKeyDown(FGeometry(),FKeyEvent(Key,FModifierKeysState(),0,false,0,0));
	};
	if (Step<=3 || Step==8 || Step==10)
	{
		auto* Front = Cast<ARPGMenuController>(PC);
		if (!Test->TestTrue(TEXT("Menu has no hero"),Front && Front->Menu && !Front->GetPawn())) return true;
		auto* Screen = Front->Menu.Get();
		if (Step==0)
		{
			Test->TestFalse(TEXT("Starts on title"),Screen->OnRoster());
			Shot(TEXT("WindwoodTitle"));
		}
		if (Step==1)
		{
			Press(Screen,EKeys::Enter);
			Test->TestTrue(TEXT("Default selection is Aurora"),Screen->OnRoster() && Screen->SelectedId()==Store->MenuProfile().Roster()[0]->CharacterId);
			Press(Screen,EKeys::Right);
			Test->TestTrue(TEXT("Preview only"),Screen->SelectedId()==Store->MenuProfile().Roster()[1]->CharacterId && !Store->MenuProfile().bArcher);
			Press(Screen,EKeys::Escape);
			Test->TestFalse(TEXT("Back to title"),Screen->OnRoster());
			Test->TestFalse(TEXT("No save from browsing"),UGameplayStatics::DoesSaveGameExist(Store->SlotName,0));
			Press(Screen,EKeys::Enter);
		}
		if (Step==2) Shot(TEXT("WindwoodSelection"));
		if (Step==3) Press(Screen,EKeys::Enter);
		if (Step==8)
		{
			Test->TestFalse(TEXT("Pause preference reached selection"),Screen->LivePreviewEnabled());
			Test->TestTrue(TEXT("Returns directly to sword card"), Screen->OnRoster() && Screen->SelectedId()==Store->MenuProfile().Roster()[0]->CharacterId);
			Screen->SelectCard(Store->MenuProfile().Roster()[1]->CharacterId);
			Screen->Confirm();
		}
		if (Step==10)
		{
			Test->TestTrue(TEXT("Returns to archer card"),Screen->OnRoster() && Screen->SelectedId()==Store->MenuProfile().Roster()[1]->CharacterId);
			Press(Screen,EKeys::Left);
			Press(Screen,EKeys::Enter);
		}
		return true;
	}
	auto* Game = Cast<ARPGPlayerController>(PC);
	auto* Hero = Cast<ATPSCharacter>(PC->GetPawn());
	if (!Test->TestTrue(TEXT("Playable world"), Game && Hero && Hero->GetProgression())) return true;
	if (Step==4 || Step==9 || Step==11)
		Test->TestTrue(TEXT("World receives gameplay input after selection"),
			!GEngine->GameViewport->IgnoreInput() && !Game->bShowMouseCursor);
	auto* Growth = Hero->GetProgression();
	const auto& P = Growth->GetProfileView();
	const auto Here = UGameplayStatics::GetCurrentLevelName(World,true);
	if (Step==4)
	{
		Test->TestTrue(TEXT("Begin at Windwood"),Here==TEXT("RPG_Adventure") && !Hero->IsArcher() && P.LastTown==0);
		Growth->GrantExperience(125);
		Game->OpenPauseMenu();
		if (!Test->TestTrue(TEXT("Paused with menu"),Game->PauseMenu() && UGameplayStatics::IsGamePaused(World))) return true;
		Press(Game->PauseMenu(),EKeys::Tab);
		Press(Game->PauseMenu(),EKeys::Enter);
		Press(Game->PauseMenu(),EKeys::Escape);
		Test->TestTrue(TEXT("Settings returns to pause"),Game->PauseMenu() && !Game->PauseMenu()->InSettings() &&
			!Game->PauseMenu()->LivePreviewEnabled() && UGameplayStatics::IsGamePaused(World));
	}
	if (Step==5) Shot(TEXT("WindwoodPause"));
	if (Step==6)
	{
		if (Game->PauseMenu()) Press(Game->PauseMenu(),EKeys::Escape);
		Test->TestFalse(TEXT("Esc resumes"),Game->HasAnyRPGMenu() || UGameplayStatics::IsGamePaused(World));
		UGameplayStatics::OpenLevel(World, ARPGWorldGameMode::TownLevel(1));
	}
	if (Step==7)
	{
		Test->TestTrue(TEXT("Sword reaches Hearth"),Here==TEXT("RPG_EmberCanyon") && P.LastTown==1);
		Game->OpenPauseMenu();
		const FString Slot=Store->SlotName;
		Store->SlotName.Empty();
		Test->TestFalse(TEXT("Failed save prevents return"),Game->LeaveGame(false));
		Test->TestTrue(TEXT("Keep hero paused on failure"), Game->PauseMenu() && !P.bArcher && P.Level==2);
		Store->SlotName=Slot;
		Test->TestTrue(TEXT("Retry return"),Game->LeaveGame(false));
	}
	if (Step==9)
	{
		Test->TestTrue(TEXT("Archer has independent arrival"),Here==TEXT("RPG_Adventure") && Hero->IsArcher() &&
			P.Level==1 && P.LastTown==0 && P.OtherCharacters[0].LastTown==1 && (P.TownsVisited&2));
		Game->OpenPauseMenu();
		Test->TestTrue(TEXT("Archer returns to menu"),Game->LeaveGame(false));
	}
	if (Step==11)
	{
		Test->TestTrue(TEXT("Sword returns to Hearth"),Here==TEXT("RPG_EmberCanyon") && !Hero->IsArcher() &&
			P.Level==2 && P.Experience==25 && P.LastTown==1 && P.OtherCharacters[0].LastTown==0);
		Growth->MarkCombat();
		Game->OpenPauseMenu();
		Test->TestTrue(TEXT("Combat blocks character selection"),Game->PauseMenu() && !Game->CanReturnToRoster() && !Game->LeaveGame(false));
		Game->CloseMenus();
		UGameplayStatics::OpenLevel(World,TEXT("RPG_EmberMine"));
	}
	if (Step==12)
	{
		Game->OpenPauseMenu();
		Test->TestTrue(TEXT("Dungeon cannot return or change saved town"), Here==TEXT("RPG_EmberMine") &&
			P.LastTown==1 && Game->PauseMenu() && !Game->CanReturnToRoster() && !Game->LeaveGame(false));
		Game->CloseMenus();
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuJourney,"UnrealTPS.Menu.Journey", EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FMenuJourney::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_"))
		|| UGameplayStatics::DoesSaveGameExist(Slot,0))
	{ AddError(TEXT("A fresh RPGTest_ slot is required.")); return false; }
	const float Waits[] = {1.5f,.35f,.6f,.35f,2.5f,.55f,.4f,2.5f,1.5f,2.5f,1.5f,2.5f,2.5f};
	for (int32 I=0; I<UE_ARRAY_COUNT(Waits); ++I)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Waits[I]));
		ADD_LATENT_AUTOMATION_COMMAND(FMenuJourneyStep(this,I));
	}
	return true;
}

struct FMenuPreviewProbe
{
	TWeakObjectPtr<AActor> Stage;
	float Position = 0;
	FGuid Selected;
};

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FPreviewStep,FAutomationTestBase*,Test,TSharedPtr<FMenuPreviewProbe>,Probe,int32,Step);
bool FPreviewStep::Update()
{
	auto* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
	auto* PC = World ? Cast<ARPGMenuController>(World->GetFirstPlayerController()) : nullptr;
	if (!Test->TestTrue(TEXT("Menu loaded"),PC && PC->Menu)) return true;
	auto* UI = PC->Menu.Get();
	auto* Store = World->GetGameInstance()->GetSubsystem<URPGSaveSubsystem>();
	auto Press = [UI](FKey Key)
	{
		UI->NativeOnPreviewKeyDown(FGeometry(),FKeyEvent(Key,FModifierKeysState(),0,false,0,0));
	};
	auto Shot = [](const TCHAR* Name)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation")/(FString(Name)+TEXT(".png")),true,false);
	};
	auto Live = [UI]()
	{
		return UI->Stage && UI->Model && UI->Capture && UI->Capture->TextureTarget &&
			UI->Capture->bCaptureEveryFrame && UI->Model->IsPlaying() && UI->LivePortrait.GetResourceObject();
	};
	auto Static = [UI]()
	{
		return !UI->Stage && !UI->Model && !UI->Capture && !UI->LivePortrait.GetResourceObject();
	};
	if (Step==0)
	{
		Test->TestTrue(TEXT("Default on, no stage on title"),UI->LivePreviewEnabled() && Static());
		auto P = Store->MenuProfile();
		P.Level = 5;
		P.StatPoints = 12;
		P.SkillRanks = {2,1,1,0};
		P.TownsVisited = 3;
		P.LastTown = 1;
		for (const auto Part : {ERPGEquipmentSlot::Weapon,ERPGEquipmentSlot::Armor,ERPGEquipmentSlot::Boots})
		{
			auto& Item = P.Equipment.AddDefaulted_GetRef();
			Item.Id = FGuid::NewGuid();
			Item.Slot = Part;
			Item.Secondary = Part == ERPGEquipmentSlot::Weapon ? ERPGEquipmentSlot::Armor : ERPGEquipmentSlot::Weapon;
			Item.bEquipped = true;
			Item.Grade = Part == ERPGEquipmentSlot::Weapon ? ERPGGrade::Epic : ERPGGrade::Rare;
			Item.Enhancement = Part == ERPGEquipmentSlot::Weapon ? 7 : 3;
		}
		P.Equipment[0].Special = ERPGSpecialOption::EmberBurst;
		P.OtherCharacters[0].Level = 3;
		P.OtherCharacters[0].StatPoints = 6;
		P.OtherCharacters[0].SkillRanks = {1,1,0,0};
		Test->TestTrue(TEXT("Prepare independent card records"), Store->SaveProfile(P));
		Press(EKeys::Enter);
	}
	if (Step==1)
	{
		if (!Test->TestTrue(TEXT("Live sword model"),Live() && UI->Model->GetSkeletalMeshAsset()->GetName()==TEXT("Aurora"))) return true;
		Probe->Position=UI->Model->GetPosition();
		Probe->Stage=UI->Stage;
		Shot(TEXT("RosterAurora"));
	}
	if (Step==2)
	{
		if (!Test->TestTrue(TEXT("Idle animation advances"), Live() && UI->Model->GetPosition()!=Probe->Position)) return true;
		Press(EKeys::E);
		Test->TestTrue(TEXT("Rotate model"),UI->ModelYaw==30);
		Press(EKeys::Q);
		Test->TestTrue(TEXT("Rotate back"),UI->ModelYaw==0);
		Press(EKeys::Q);
		Press(EKeys::Down);
		Probe->Selected=UI->SelectedId();
		Test->TestTrue(TEXT("Slot change reuses the preview stage"), Live() && UI->Stage==Probe->Stage.Get() && UI->ModelYaw==0 &&
			UI->Model->GetSkeletalMeshAsset()->GetName()==TEXT("Sparrow_Rogue") &&
			UI->Model->GetSingleNodeInstance() && UI->Model->GetSingleNodeInstance()->GetCurrentAsset()==GetDefault<ATPSCharacter>()->ArcherClips().Idle.Get());
	}
	if (Step==3) Shot(TEXT("RosterSparrow"));
	if (Step==4)
	{
		Press(EKeys::Tab);
		Test->TestTrue(TEXT("Settings hides preview"), UI->InSettings() && Static() && !Probe->Stage.IsValid());
		Press(EKeys::Enter);
		Test->TestTrue(TEXT("Disabled preference saved"),!URPGMenuPreferences::ReadPreview());
	}
	if (Step==5) Shot(TEXT("RosterSettings"));
	if (Step==6)
	{
		Press(EKeys::Escape);
		Test->TestTrue(TEXT("Static mode keeps selection"), UI->OnRoster() && UI->SelectedId()==Probe->Selected && Static());
	}
	if (Step==7) Shot(TEXT("RosterStatic"));
	if (Step==8)
	{
		Press(EKeys::Up);
		Press(EKeys::Down);
		Test->TestTrue(TEXT("No spawn while browsing in static mode"),Static() && UI->SelectedId()==Probe->Selected);
		Test->TestFalse(TEXT("Preview never commits"),Store->MenuProfile().bArcher);
		UGameplayStatics::OpenLevel(World,ARPGMenuMode::MenuLevel());
	}
	if (Step==9)
	{
		Press(EKeys::Enter);
		Test->TestTrue(TEXT("Recreated menu remembers static mode"),!UI->LivePreviewEnabled() && Static());
		Press(EKeys::Escape);
		Press(EKeys::Tab);
		Press(EKeys::Enter);
		Press(EKeys::Escape);
		Press(EKeys::Enter);
	}
	if (Step==10)
	{
		Test->TestTrue(TEXT("Live preview restored"),Live() && URPGMenuPreferences::ReadPreview());
		Press(EKeys::Escape);
		Test->TestTrue(TEXT("Title releases preview"),Static() && !UI->OnRoster());
		UGameplayStatics::DeleteGameInSlot(URPGMenuPreferences::LocalSlot(),0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuPreviewTest,"UnrealTPS.Menu.Preview", EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FMenuPreviewTest::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_"))
		|| !FApp::CanEverRender() || UGameplayStatics::DoesSaveGameExist(Slot,0) ||
		UGameplayStatics::DoesSaveGameExist(URPGMenuPreferences::LocalSlot(),0))
	{ AddError(TEXT("Requires rendering and a fresh RPGTest_ slot.")); return false; }
	const float Waits[] = {1.f,2.5f,.55f,2.f,.35f,.4f,.35f,.5f,.35f,1.2f,.8f};
	TSharedPtr<FMenuPreviewProbe> Probe = MakeShared<FMenuPreviewProbe>();
	for (int32 I=0; I<UE_ARRAY_COUNT(Waits); ++I)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Waits[I]));
		ADD_LATENT_AUTOMATION_COMMAND(FPreviewStep(this,Probe,I));
	}
	return true;
}
#endif
