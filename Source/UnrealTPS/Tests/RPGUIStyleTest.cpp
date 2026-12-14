#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "../RPG/RPGPlayerController.h"
#include "../UI/RPGUIStyle.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../Character/TPSCharacter.h"
#include "../Components/RPGSkillComponent.h"
#include "../Components/HealthComponent.h"
#include "../Enemy/EnemyCharacter.h"
#include "EngineUtils.h"

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRPGPreviewStep, FAutomationTestBase*, Test, int32, Stage);
bool FRPGPreviewStep::Update()
{
	UWorld* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
	auto* PC = World ? Cast<ARPGPlayerController>(World->GetFirstPlayerController()) : nullptr;
	if (!Test->TestNotNull(TEXT("RPG player controller"), PC)) return true;

	switch (Stage)
	{
	case 0: Test->TestFalse(TEXT("HUD visible"), PC->HasAnyRPGMenu()); break;
	case 1: PC->ToggleSkills(); return true;
	case 2: Test->TestTrue(TEXT("Skill menu"), PC->IsSkillsOpen()); break;
	case 3: PC->ToggleStats(); return true;
	case 4: Test->TestTrue(TEXT("Stats menu"), PC->IsStatsOpen()); break;
	case 5: PC->ToggleEquipment(); PC->ToggleInventory(); return true;
	case 6: Test->TestTrue(TEXT("Equipment menu"), PC->HasEquipmentMenu()); break;
	default:
		PC->CloseMenus();
		Test->TestFalse(TEXT("HUD restored"), PC->HasAnyRPGMenu());
		return true;
	}
	const TCHAR* Names[] = { TEXT("FabHUD.png"), TEXT("FabSkills.png"), TEXT("FabStats.png"), TEXT("FabEquipment.png") };
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation")/Names[Stage/2], true, false);
	return true;
}

// Run in -game on RPG_Adventure to check the actual game viewport at the requested resolution.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGUIStyleTest, "UnrealTPS.UI.GamePreview",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FRPGUIStyleTest::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(), TEXT("RPGTestSaveSlot="), Slot) || !Slot.StartsWith(TEXT("RPGTest_")))
	{
		AddError(TEXT("Use an isolated RPGTest_ save slot for interface testing."));
		return false;
	}
	const URPGUIStyle& UI = URPGUIStyle::Get();
	const auto* Family = UI.TextFont(16).GetCompositeFont();
	if (TestNotNull(TEXT("Round UI font family"), Family))
	{
		TestTrue(TEXT("Canvas and menus share a family"), UI.HudFont && UI.HudFont->GetCompositeFont() == Family);
		TestEqual(TEXT("Body and heading faces"), Family->DefaultTypeface.Fonts.Num(), 2);
		for (const auto& Face : Family->DefaultTypeface.Fonts)
			TestTrue(*FString::Printf(TEXT("Font file available for %s"), *Face.Name.ToString()), FPaths::FileExists(Face.Font.GetFontFilename()));
	}
	for (TFieldIterator<FStructProperty> It(URPGUIStyle::StaticClass()); It; ++It)
	{
		if (It->Struct != FSlateBrush::StaticStruct()) continue;
		const FSlateBrush* Brush = It->ContainerPtrToValuePtr<FSlateBrush>(&UI);
		const auto* Tex = Cast<UTexture2D>(Brush->GetResourceObject());
		if (TestNotNull(*It->GetName(), Tex))
			TestTrue(*FString::Printf(TEXT("%s uses UI texture settings"), *It->GetName()), Tex->LODGroup == TEXTUREGROUP_UI);
	}
	for (int32 Stage = 0; Stage < 8; ++Stage)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Stage == 0 ? 3.f : 1.f));
		ADD_LATENT_AUTOMATION_COMMAND(FRPGPreviewStep(this, Stage));
	}
	return true;
}
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FIcePreviewStep, FAutomationTestBase*, Test, int32, Stage);
bool FIcePreviewStep::Update()
{
	UWorld* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
	auto* PC = World ? Cast<ARPGPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Player = PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Test->TestNotNull(TEXT("Adventure player"), Player)) return true;
	auto* Skills = Player->GetSkills();
	switch (Stage)
	{
	case 0:
	{
		auto* Growth = Player->GetProgression();
		Growth->GrantExperience(700);
		for (int32 I=0; I<4; ++I)
			if (!Growth->GetSkillRank(ERPGSkill(I))) Growth->LearnOrUpgradeSkill(ERPGSkill(I));
		PC->ActivateSkill3();
		Test->TestFalse(TEXT("Town prevents ice barrier"), Skills->IsCasting());
		Growth->AcceptHerbQuest();
		Player->SetActorLocation(FVector(5640,1800,110));
		PC->SetControlRotation(FRotator(-20,0,0));
		break;
	}
	case 1:
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Three, IE_Pressed, 1.f, -1, FInputDeviceId::CreateFromInternalId(0)));
		break;
	case 2:
		// InputKey queues the action for the next player input tick.
		Test->TestTrue(TEXT("3 activates barrier"),Skills->GetCooldownRemaining(ERPGSkill::IceBarrier)>0);
		Test->TestTrue(TEXT("Shield ready"),Skills->GetShield()>0);
		for (TActorIterator<AEnemyCharacter> It(World); It; ++It)
			if (FVector::Dist2D(It->GetActorLocation(),Player->GetActorLocation())<1050 && !It->IsReturningHome() && !It->HealthComponent->IsDead())
			{
				It->HealthComponent->SetMaxHealth(1000);
				It->SetActorLocation(Player->GetActorLocation()+FVector(365,150,0));
				break;
			}
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Four, IE_Pressed, 1.f, -1, FInputDeviceId::CreateFromInternalId(0)));
		break;
	case 3:
		Test->TestTrue(TEXT("4 activates blizzard"),Skills->GetCooldownRemaining(ERPGSkill::EternalWinter)>0);
		Test->TestTrue(TEXT("Winter active"),Skills->IsWinterActive());
		Test->TestFalse(TEXT("First pulse damages a target"),Player->GetHitNumbers().IsEmpty());
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation/IceField.png"),false,false);
		break;
	case 4:
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation/IceStorm.png"),false,false);
		break;
	case 5:
		Test->TestFalse(TEXT("Storm complete"), Skills->IsWinterActive());
		Test->TestTrue(TEXT("Cooldown still running"), Skills->GetCooldownRemaining(ERPGSkill::EternalWinter)>0);
		break;
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIcePreviewTest, "UnrealTPS.UI.IcePreview",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FIcePreviewTest::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(), TEXT("RPGTestSaveSlot="), Slot) || !Slot.StartsWith(TEXT("RPGTest_")))
	{
		AddError(TEXT("Use an isolated RPGTest_ save slot."));
		return false;
	}
	const float Delays[] = {3.f,1.f,.7f,.5f,1.45f,2.f};
	for (int32 Stage=0; Stage<6; ++Stage)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Delays[Stage]));
		ADD_LATENT_AUTOMATION_COMMAND(FIcePreviewStep(this, Stage));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	return true;
}
#endif
