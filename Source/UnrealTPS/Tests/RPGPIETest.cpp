#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/AutomationCommon.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "UnrealClient.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../UI/RPGStatWidget.h"
#include "../Character/TPSCharacter.h"
#include "../Enemy/EnemyCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Components/StaminaComponent.h"
#include "../TPSGameMode.h"

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRPGPIEVerify, FAutomationTestBase*, Test, int32, Stage);
static int64 ExpectedPIEGold = 0;
bool FRPGPIEVerify::Update()
{
	UWorld* World = GEditor->PlayWorld;
	if (GetCurrentRunTime() > 20.0)
	{
		Test->AddError(FString::Printf(TEXT("PIE stage %d timed out (world %s)"), Stage, *GetNameSafe(World)));
		return true;
	}
	if (!World || !World->HasBegunPlay()) return false;
	ARPGPlayerController* PC = Cast<ARPGPlayerController>(World->GetFirstPlayerController());
	if (!PC || !PC->GetPawn()) return false;
	ATPSCharacter* Player = Cast<ATPSCharacter>(PC->GetPawn());
	if (!Test->TestNotNull(TEXT("PIE uses RPG character"), Player)) return true;
	URPGProgressionComponent* P = Player->GetProgression();
	if (!Test->TestNotNull(TEXT("PIE growth bound"), P)) return true;
	// Protect the freshly spawned pawn before render waits; random patrol attacks
	// must not race the full-health restoration assertion.
	if (Stage == -1 && Player->IsDead()) return false;
	Player->GetHealthComponent()->SetInvulnerable(true);
	if (Stage == 0)
	{
		Test->TestEqual(TEXT("Fresh isolated profile"), P->GetProfile().Level, 1);
		int32 ExpectedExperience = 0;
		ExpectedPIEGold = 0;
		for (TActorIterator<AEnemyCharacter> It(World); It; ++It)
			if (!It->HealthComponent->IsDead()) { ExpectedExperience += It->ExperienceReward; ExpectedPIEGold += It->GoldReward; }
		P->GrantExperience(FMath::Max(0, 100 - ExpectedExperience));
		int32 Kills = 0;
		for (TActorIterator<AEnemyCharacter> It(World); It; ++It)
			if (!It->HealthComponent->IsDead()) { It->HealthComponent->Die(PC, Player); ++Kills; }
		Test->TestTrue(TEXT("Initial wave includes placed and spawned enemies"), Kills > 0);
		Test->TestEqual(TEXT("Final wave kill grants XP before transition"), P->GetProfile().Level, 2);
		Test->TestEqual(TEXT("All kill gold awarded"), P->GetProfile().Gold, ExpectedPIEGold);
		Test->TestEqual(TEXT("Last kill completes wave"), World->GetAuthGameMode<ATPSGameMode>()->GetRemainingEnemyCount(), 0);
		Player->StartHeavyCharge();
		Player->StopHeavyCharge();
		Test->TestEqual(TEXT("Canceled charge is free"), Player->GetStamina()->GetCurrent(), 105.f);
		PC->ToggleStats();
		Test->TestTrue(TEXT("Stats menu opens"), PC->IsStatsOpen());
		Test->TestTrue(TEXT("World paused"), UGameplayStatics::IsGamePaused(World));
		Test->TestFalse(TEXT("Menu clears attack input"), Player->bLightHeld || Player->bHeavyHeld || Player->bChargingHeavy);
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, URPGStatWidget::StaticClass());
		Test->TestEqual(TEXT("One visible stats widget"), Widgets.Num(), 1);
		if (Widgets.Num() == 1)
		{
			URPGStatWidget* Widget = CastChecked<URPGStatWidget>(Widgets[0]);
			Widget->Buttons[0]->OnClicked.Broadcast();
			Test->TestEqual(TEXT("UMG click invests exactly one point"), P->GetProfile().StatPoints, 2);
			Test->TestEqual(TEXT("UMG investment affects maximum health"), Player->GetHealthComponent()->GetMaxHealth(), 120.f);
		}
		return true;
	}
	if (Stage == 1)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Automation/RPGStats.png"), true, false);
		return true;
	}
	if (Stage == 2)
	{
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, URPGStatWidget::StaticClass());
		if (Widgets.Num() == 1)
		{
			URPGStatWidget* Widget = CastChecked<URPGStatWidget>(Widgets[0]);
			const FKeyEvent Escape(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0);
			Widget->NativeOnPreviewKeyDown(FGeometry(), Escape);
		}
		Test->TestFalse(TEXT("Esc closes menu"), PC->IsStatsOpen());
		Test->TestFalse(TEXT("Esc resumes world"), UGameplayStatics::IsGamePaused(World));
		Test->TestFalse(TEXT("Cursor restored"), PC->bShowMouseCursor);
		PC->ToggleStats();
		Widgets.Empty();
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, URPGStatWidget::StaticClass());
		if (Widgets.Num() == 1)
		{
			URPGStatWidget* Widget = CastChecked<URPGStatWidget>(Widgets[0]);
			const FKeyEvent C(EKeys::C, FModifierKeysState(), 0, false, 0, 0);
			Widget->NativeOnPreviewKeyDown(FGeometry(), C);
		}
		Test->TestFalse(TEXT("C closes reopened menu"), PC->IsStatsOpen());
		Player->GetHealthComponent()->Die();
		Test->TestEqual(TEXT("Death enters defeat before restart"), World->GetAuthGameMode<ATPSGameMode>()->GetCombatState(), ETPSCombatState::Defeat);
		UE_LOG(LogTemp, Display, TEXT("RPG restart level=%s state=%d paused=%d"), *UGameplayStatics::GetCurrentLevelName(World, true), int32(World->GetAuthGameMode<ATPSGameMode>()->GetCombatState()), UGameplayStatics::IsGamePaused(World));
		World->GetAuthGameMode<ATPSGameMode>()->RestartCombat();
		return true;
	}
	if (Stage == 3 || Stage == 4)
	{
		Test->TestEqual(TEXT("Restart restores level"), P->GetProfile().Level, 2);
		Test->TestEqual(TEXT("Restart restores investments"), P->GetProfile().Investments[0], 1);
		Test->TestEqual(TEXT("Restart restores gold"), P->GetProfile().Gold, ExpectedPIEGold);
		Test->TestEqual(TEXT("Restart restores remaining points"), P->GetProfile().StatPoints, 2);
		Test->TestEqual(TEXT("Respawn full HP"), Player->GetHealthComponent()->GetCurrentHealth(), 120.f);
		Test->TestEqual(TEXT("Respawn full stamina"), Player->GetStamina()->GetCurrent(), 105.f);
		Test->TestEqual(TEXT("First wave after restart"), World->GetAuthGameMode<ATPSGameMode>()->GetCurrentWave(), 1);
		if (Stage == 4) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Automation/RPGHUD.png"), true, false);
		return true;
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGPIETest, "UnrealTPS.RPG.PIEFlow", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGPIETest::RunTest(const FString& Parameters)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(), TEXT("RPGTestSaveSlot="), Slot) || !Slot.StartsWith(TEXT("RPGTest_")))
	{
		AddInfo(TEXT("PIEFlow requires -RPGTestSaveSlot=RPGTest_<unique name> to protect user progress."));
		return true;
	}
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/Tutorial_AI_Patrol")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGPIEVerify(this, 0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGPIEVerify(this, 1));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGPIEVerify(this, 2));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGPIEVerify(this, -1));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGPIEVerify(this, 3));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGPIEVerify(this, -1));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGPIEVerify(this, 4));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}
#endif
