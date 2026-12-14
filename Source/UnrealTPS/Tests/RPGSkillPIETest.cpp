#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/AutomationCommon.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../UI/RPGSkillWidget.h"
#include "../Character/TPSCharacter.h"
#include "../Enemy/EnemyCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Components/RPGSkillComponent.h"

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRPGSkillPIEVerify, FAutomationTestBase*, Test, int32, Stage);
static TWeakObjectPtr<AEnemyCharacter> SkillPIETarget;
static FVector SkillPIEStart;

bool FRPGSkillPIEVerify::Update()
{
	UWorld* World = GEditor->PlayWorld;
	if (!World || !World->HasBegunPlay()) return false;
	ARPGPlayerController* PC = Cast<ARPGPlayerController>(World->GetFirstPlayerController());
	if (!PC || !PC->GetPawn()) return false;
	ATPSCharacter* Player = Cast<ATPSCharacter>(PC->GetPawn());
	if (!Test->TestNotNull(TEXT("Skill PIE character"), Player)) return true;
	URPGProgressionComponent* Growth = Player->GetProgression();
	URPGSkillComponent* Skills = Player->GetSkills();
	Player->GetHealthComponent()->SetInvulnerable(true);
	if (Stage == 0)
	{
		Growth->GrantExperience(700);
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::K, IE_Pressed, 1.f, -1, FInputDeviceId::CreateFromInternalId(0)));
		return true;
	}
	if (Stage == 1)
	{
		Test->TestTrue(TEXT("K input opens separate skill menu"), PC->IsSkillsOpen());
		Test->TestTrue(TEXT("Menu pauses gameplay"), UGameplayStatics::IsGamePaused(World));
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, URPGSkillWidget::StaticClass());
		if (!Test->TestEqual(TEXT("One skill menu"), Widgets.Num(), 1)) return true;
		URPGSkillWidget* Widget = CastChecked<URPGSkillWidget>(Widgets[0]);
		Widget->Buttons[0]->OnClicked.Broadcast();
		Widget->Buttons[0]->OnClicked.Broadcast();
		Widget->Buttons[1]->OnClicked.Broadcast();
		Test->TestEqual(TEXT("UI learns and upgrades dash"), Growth->GetSkillRank(ERPGSkill::IceDash), 2);
		Test->TestEqual(TEXT("UI learns nova"), Growth->GetSkillRank(ERPGSkill::FrostNova), 1);
		Test->TestEqual(TEXT("UI spends exactly three points"), Growth->GetProfile().SkillPoints, 1);
		Test->TestEqual(TEXT("Four upgrade controls"), Widget->Buttons.Num(),4);
		Growth->GrantExperience(300);
		Widget->Buttons[2]->OnClicked.Broadcast();
		Widget->Buttons[3]->OnClicked.Broadcast();
		Test->TestTrue(TEXT("Next rank preview present"), Widget->Details[0]->GetText().ToString().Contains(TEXT("다음 단계")));
		return true;
	}
	if (Stage == 2)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Automation/RPGSkillMenu.png"), true, false);
		return true;
	}
	if (Stage == 3)
	{
		PC->ToggleStats();
		Test->TestTrue(TEXT("Stats replaces skill menu"), PC->IsStatsOpen() && !PC->IsSkillsOpen());
		PC->ToggleSkills();
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, URPGSkillWidget::StaticClass());
		if (Widgets.Num() == 1)
		{
			const FKeyEvent Escape(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0);
			CastChecked<URPGSkillWidget>(Widgets[0])->NativeOnPreviewKeyDown(FGeometry(), Escape);
		}
		Test->TestFalse(TEXT("Esc resumes game"), UGameplayStatics::IsGamePaused(World));
		Test->TestFalse(TEXT("Cursor restored"), PC->bShowMouseCursor);
		SkillPIEStart = Player->GetActorLocation();
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::One, IE_Pressed, 1.f, -1, FInputDeviceId::CreateFromInternalId(0)));
		return true;
	}
	if (Stage == 4)
	{
		Test->TestTrue(TEXT("Number one casts dash"), Skills->GetCooldownRemaining(ERPGSkill::IceDash) > 0);
		Test->TestTrue(TEXT("Dash moves the PIE character"), FVector::Dist(SkillPIEStart, Player->GetActorLocation()) > 10.f);
		Test->TestFalse(TEXT("Dash releases movement"), Skills->IsCasting());
		for (TActorIterator<AEnemyCharacter> It(World); It; ++It)
			if (!It->HealthComponent->IsDead()) { SkillPIETarget = *It; break; }
		if (SkillPIETarget.IsValid())
		{
			SkillPIETarget->HealthComponent->SetMaxHealth(1000);
			SkillPIETarget->SetActorLocation(Player->GetActorLocation() + Player->GetActorForwardVector() * 180.f);
		}
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Two, IE_Pressed, 1.f, -1, FInputDeviceId::CreateFromInternalId(0)));
		return true;
	}
	if (Stage == 5)
	{
		Test->TestTrue(TEXT("Number two casts nova"), Skills->GetCooldownRemaining(ERPGSkill::FrostNova) > 0);
		Test->TestTrue(TEXT("PIE enemy frozen"), SkillPIETarget.IsValid() && SkillPIETarget->IsFrozen());
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Automation/RPGFrostNova.png"), true, false);
		return true;
	}
	if (Stage == 6)
	{
		Test->TestEqual(TEXT("Dash rank survives new PIE session"), Growth->GetSkillRank(ERPGSkill::IceDash), 2);
		Test->TestEqual(TEXT("Nova rank survives new PIE session"), Growth->GetSkillRank(ERPGSkill::FrostNova), 1);
		Test->TestEqual(TEXT("Spent skill points restored"), Growth->GetProfile().SkillPoints, 0);
		Test->TestEqual(TEXT("Barrier persisted"), Growth->GetSkillRank(ERPGSkill::IceBarrier), 1);
		Test->TestEqual(TEXT("Winter persisted"), Growth->GetSkillRank(ERPGSkill::EternalWinter), 1);
		PC->Interact();
		Test->TestFalse(TEXT("F does not trigger a skill"), Skills->IsCasting());
		return true;
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGSkillPIETest, "UnrealTPS.Skills.PIEFlow", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGSkillPIETest::RunTest(const FString& Parameters)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(), TEXT("RPGTestSaveSlot="), Slot) || !Slot.StartsWith(TEXT("RPGTest_")))
	{
		AddInfo(TEXT("Skill PIE requires -RPGTestSaveSlot=RPGTest_<unique name> to protect user progress."));
		return true;
	}
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/Tutorial_AI_Patrol")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGSkillPIEVerify(this, 0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGSkillPIEVerify(this, 1));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGSkillPIEVerify(this, 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGSkillPIEVerify(this, 3));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGSkillPIEVerify(this, 4));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.25f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGSkillPIEVerify(this, 5));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGSkillPIEVerify(this, 6));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}
#endif
