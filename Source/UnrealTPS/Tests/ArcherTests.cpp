#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "../Character/TPSCharacter.h"
#include "../Character/TPSLayeredAnimInstance.h"
#include "../Components/HealthComponent.h"
#include "../Components/RPGSkillComponent.h"
#include "../Enemy/EnemyCharacter.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../UI/RPGMenu.h"

struct FArcherScene
{
	FString Slot;
	TWeakObjectPtr<AEnemyCharacter> Target;
	TWeakObjectPtr<AActor> Cover;
	float Health = 0, SecondBefore = 0;
	TWeakObjectPtr<AEnemyCharacter> Behind;
	FGuid Sword;
	FGuid Bow;
};

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FArcherStep, FAutomationTestBase*, Test, TSharedPtr<FArcherScene>, Scene, int32, Step);
bool FArcherStep::Update()
{
	UWorld* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
	if (Step == 30)
	{
		auto* MenuPC = World ? Cast<ARPGMenuController>(World->GetFirstPlayerController()) : nullptr;
		if (!Test->TestTrue(TEXT("Esc returns to roster"),MenuPC && MenuPC->Menu && MenuPC->Menu->OnRoster())) return true;
		MenuPC->Menu->SelectCard(World->GetGameInstance()->GetSubsystem<URPGSaveSubsystem>()->MenuProfile().Roster()[1]->CharacterId);
		MenuPC->Menu->Confirm();
		return true;
	}
	auto* PC = World ? Cast<ARPGPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Hero = PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Test->TestNotNull(TEXT("Player"), Hero)) return true;
	auto* Growth = Hero->GetProgression();
	auto Shot = [](const TCHAR* Name)
	{
		if (FApp::CanEverRender())
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation")/(FString(Name)+TEXT(".png")),true,false);
	};
	if (Step == 0)
	{
		Test->TestTrue(TEXT("Default sword class"), !Hero->IsArcher() && Hero->IsInSafeArea());
		Growth->GrantRewards(125, 43);
		Growth->InvestStat(ERPGStat::Melee);
		Growth->LearnOrUpgradeSkill(ERPGSkill::IceDash);
		auto Profile = Growth->GetProfile();
		auto& Sword = Profile.Equipment.AddDefaulted_GetRef();
		Scene->Sword = Sword.Id = FGuid::NewGuid();
		Sword.Enhancement = 3;
		Sword.bEquipped = true;
		Test->TestTrue(TEXT("Prepare sword"), Growth->RestoreProfile(Profile));
		PC->OpenPauseMenu();
		Test->TestTrue(TEXT("Leave town via character selection"),PC->LeaveGame(false));
		return true;
	}
	if (Step == 31)
	{
		FRPGProfile Profile;
		const auto& NewClass = Growth->GetProfileView();
		Test->TestTrue(TEXT("Fresh archer"), NewClass.Level==1 && NewClass.Experience==0 && NewClass.StatPoints==0 &&
			NewClass.SkillPoints==0 && NewClass.Equipment.IsEmpty() && NewClass.Gold==43 && NewClass.Investments[1]==0);
		Test->TestFalse(TEXT("No access to sword"), Growth->SetEquipment(Scene->Sword, true));
		Test->TestTrue(TEXT("Selected Sparrow"), Hero->IsArcher() && Hero->GetMesh()->GetSkeletalMeshAsset()->GetName() == TEXT("Sparrow_Rogue"));
		auto* Saved = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Scene->Slot,0));
		Test->TestTrue(TEXT("Choice persisted"), Saved && Saved->Profile.bArcher && Saved->Version == URPGSaveGame::CurrentVersion);
		Growth->GrantExperience(1000);
		Growth->InvestStat(ERPGStat::Ranged);
		Test->TestFalse(TEXT("Archer cannot learn ice"), Growth->LearnOrUpgradeSkill(ERPGSkill::IceDash));
		for (const auto Skill : RPGSkills::Bow) Test->TestTrue(TEXT("Learn archery"), Growth->LearnOrUpgradeSkill(Skill));
		Profile = Growth->GetProfile();
		auto& Bow = Profile.Equipment.AddDefaulted_GetRef();
		Scene->Bow = Bow.Id = FGuid::NewGuid();
		Bow.Enhancement = 1;
		Test->TestTrue(TEXT("Prepare bow"), Growth->RestoreProfile(Profile));
		Test->TestTrue(TEXT("Equip bow"), Growth->SetEquipment(Scene->Bow, true));
		Test->TestFalse(TEXT("Cannot cast in town"),Hero->GetSkills()->TryActivateSlot(0));
		for (auto* Clip : {Hero->GetIdleClip(),Hero->MoveAnimation.Get(),Hero->ChargeAnimation.Get(),Hero->HeavyAttackAnimation.Get(),
			Hero->DodgeAnimation.Get(),Hero->DeathAnimation.Get(),Hero->Sparrow.Volley.Get()})
			Test->TestTrue(TEXT("Sparrow clips"), Clip && Clip->GetSkeleton()==Hero->GetMesh()->GetSkeletalMeshAsset()->GetSkeleton());
		Hero->StartFire();
		Test->TestFalse(TEXT("Town blocks attacks"),Hero->bMeleeAttacking);
		Hero->SetActorRotation(FRotator(0,146,0));
		auto* Camera = World->SpawnActor<ACameraActor>(Hero->GetActorLocation()+Hero->GetActorForwardVector()*440+FVector(0,0,12),
			FRotator(-2,Hero->GetActorRotation().Yaw+180,0));
		Camera->GetCameraComponent()->SetFieldOfView(53.f);
		PC->SetViewTarget(Camera);
		PC->GetHUD()->bShowHUD = false;
	}
	else if (Step==1) Shot(TEXT("SparrowRogue"));
	else if (Step==2)
	{
		PC->GetHUD()->bShowHUD = true;
		PC->SetViewTarget(Hero);
	}
	else if (Step==20) Shot(TEXT("SparrowTown"));
	else if (Step==21)
	{
		PC->ToggleEquipment();
		Test->TestFalse(TEXT("No class change with menu open"), PC->LeaveGame(false));
	}
	else if (Step==3) Shot(TEXT("SparrowGear"));
	else if (Step==22) { PC->CloseMenus(); PC->ToggleSkills(); }
	else if (Step==23) Shot(TEXT("SparrowSkills"));
	else if (Step==4)
	{
		PC->CloseMenus();
		UGameplayStatics::OpenLevel(World, TEXT("RPG_Adventure"));
	}
	else if (Step==5)
	{
		Test->TestTrue(TEXT("Class across travel"),Hero->IsArcher());
		const auto& P = Growth->GetProfileView();
		const auto& Sword = *P.Roster()[0];
		Test->TestTrue(TEXT("Sword progression retained"), Sword.Level==2 && Sword.Experience==25 && Sword.Investments[1]==1 &&
			Sword.Equipment.Num()==1 && Sword.Equipment[0].Id==Scene->Sword && Sword.Equipment[0].Enhancement==3 &&
			Sword.Equipment[0].bEquipped && Sword.SkillRanks[0]==1);
		Test->TestTrue(TEXT("Archer progression restored"), P.Level>4 && P.Investments[2]==1 && P.Equipment.Num()==1 &&
			P.Equipment[0].Id==Scene->Bow && P.Equipment[0].bEquipped && P.Equipment[0].Enhancement==1 &&
			Growth->GetSkillRank(ERPGSkill::MultiShot)==1 && Growth->GetSkillRank(ERPGSkill::IceDash)==0);
		Hero->SetActorLocationAndRotation(FVector(4500,0,105), FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
		PC->SetControlRotation(FRotator(-2,0,0));
		auto* Enemy = World->SpawnActor<AMeleeEnemyCharacter>(FVector(5700,75,110), FRotator(0,180,0));
		if (!Test->TestNotNull(TEXT("Field target"),Enemy)) return true;
		Enemy->SetActorTickEnabled(false);
		if (Enemy->GetController()) Enemy->GetController()->Destroy();
		Enemy->HealthComponent->SetMaxHealth(2000.f);
		Scene->Target = Enemy;
		Scene->Health = Enemy->HealthComponent->GetCurrentHealth();
		PC->OpenPauseMenu();
		Test->TestTrue(TEXT("No field swaps"),PC->PauseMenu() && !PC->CanReturnToRoster() && !PC->LeaveGame(false));
		PC->CloseMenus();
	}
	else if (Step==6)
	{
		Hero->StartFire();
		Hero->StopFire();
		Test->TestTrue(TEXT("Light shot started"), Hero->bMeleeAttacking);
	}
	else if (Step==7) Shot(TEXT("SparrowField"));
	else
	{
		auto* Enemy = Scene->Target.Get();
		if (!Test->TestNotNull(TEXT("Target remains"),Enemy)) return true;
		auto Health = Enemy->HealthComponent->GetCurrentHealth();
		if (Step==8)
		{
			Test->TestEqual(TEXT("Single ranged hit"),Scene->Health-Health,Growth->GetStat(ERPGStat::Ranged));
			auto* Wall = World->SpawnActor<AActor>();
			auto* Box = NewObject<UBoxComponent>(Wall);
			Wall->SetRootComponent(Box);
			Box->SetBoxExtent(FVector(15,180,200));
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Box->RegisterComponent();
			Wall->SetActorLocation(FVector(5100,0,110));
			Scene->Cover = Wall;
			Scene->Health = Health;
			Hero->StartFire();
			Hero->StopFire();
		}
		if (Step==9)
		{
			Test->TestEqual(TEXT("Cover blocks shot"),Health,Scene->Health);
			if (Scene->Cover.IsValid()) Scene->Cover->Destroy();
			Hero->StartHeavyCharge();
		}
		if (Step==10) Shot(TEXT("SparrowCharge"));
		if (Step==11)
		{
			Hero->StopHeavyCharge();
			Test->TestTrue(TEXT("Single charged hit"),FMath::IsNearlyEqual(Scene->Health-Health,Growth->AttackPower()*3.4f,.01f));
			auto* Other = World->SpawnActor<AMeleeEnemyCharacter>(FVector(5900,75,110),FRotator(0,180,0));
			if (!Test->TestNotNull(TEXT("Second target"),Other)) return true;
			if (Other->GetController()) Other->GetController()->Destroy();
			Other->SetActorTickEnabled(false);
			Other->HealthComponent->SetMaxHealth(2000);
			Scene->Behind = Other;
		}
		if (Step==16) { Shot(TEXT("SparrowRain")); return true; }
		if (Step>=11 && Step<=15)
		{
			auto* Skills = Hero->GetSkills();
			if (Step>11)
			{
				const auto Source = RPGSkills::Bow[Step-12];
				const float Expected = Growth->AttackPower()*Skills->GetSkillData()->Find(Source)->GetDamageMultiplier(1)
					* (Source==ERPGSkill::ArrowRain ? URPGSkillData::RainPulses : 1);
				Test->TestTrue(*FString::Printf(TEXT("Slot %d damage %.2f expected %.2f"),Step-11,Scene->Health-Health,Expected),
					FMath::IsNearlyEqual(Scene->Health-Health, Expected, .02f));
				Test->TestTrue(TEXT("No frost effects"),!Enemy->IsFrozen() && Enemy->GetSlowMultiplier()==1 &&
					!Skills->IsWinterActive() && Skills->GetShield()==0);
				if (Scene->Behind.IsValid())
				{
					const float Behind = Scene->Behind->HealthComponent->GetCurrentHealth();
					Test->TestTrue(TEXT("Second target damage"),FMath::IsNearlyEqual(Scene->SecondBefore-Behind,
						Source==ERPGSkill::MultiShot ? 0.f : Expected,.02f));
				}
			}
			if (Step<15)
			{
				Scene->Health=Health;
				if (Scene->Behind.IsValid()) Scene->SecondBefore=Scene->Behind->HealthComponent->GetCurrentHealth();
				const bool Started = Skills->TryActivateSlot(Step-11);
				Test->TestTrue(*FString::Printf(TEXT("Start slot %d (%s), attack %.2f of %.2f"),
					Step-10,*Skills->GetLastNotice(),Hero->AttackElapsed,Hero->AttackDuration),Started);
				Test->TestTrue(TEXT("Archer cooldown independent"), Skills->GetCooldownRemaining(RPGSkills::Bow[Step-11])>0 &&
					Skills->GetCooldownRemaining(RPGSkills::Sword[Step-11])==0);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArcherPlay, "UnrealTPS.Archer.Play", EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArcherPlay::RunTest(const FString&)
{
	TSharedPtr<FArcherScene> Scene = MakeShared<FArcherScene>();
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Scene->Slot) || !Scene->Slot.StartsWith(TEXT("RPGTest_"))
		|| UGameplayStatics::DoesSaveGameExist(Scene->Slot,0))
	{ AddError(TEXT("A fresh RPGTest_ slot is required.")); return false; }
	const float Waits[] = {2.f,5.f,.3f,1.f,.3f,2.5f,1.f,.18f,1.1f,1.3f,.65f,2.7f,1.2f,1.2f,1.2f,3.3f};
	for (int32 Index=0; Index<UE_ARRAY_COUNT(Waits); ++Index)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Waits[Index]));
		ADD_LATENT_AUTOMATION_COMMAND(FArcherStep(this,Scene,Index));
		if (Index==0)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
			ADD_LATENT_AUTOMATION_COMMAND(FArcherStep(this,Scene,30));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));
			ADD_LATENT_AUTOMATION_COMMAND(FArcherStep(this,Scene,31));
		}
		if (Index==3 || Index==14)
		{
			if (Index==3)
			{
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.3f));
				ADD_LATENT_AUTOMATION_COMMAND(FArcherStep(this,Scene,22));
			}
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.9f));
			ADD_LATENT_AUTOMATION_COMMAND(FArcherStep(this,Scene,Index==3 ? 23 : 16));
		}
		if (Index==2)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.6f));
			ADD_LATENT_AUTOMATION_COMMAND(FArcherStep(this,Scene,20));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.25f));
			ADD_LATENT_AUTOMATION_COMMAND(FArcherStep(this,Scene,21));
		}
	}
	return true;
}
#endif
