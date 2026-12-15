#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/AutomationCommon.h"
#include "Editor.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "PlayInEditorDataTypes.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Kismet/GameplayStatics.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "../Enemy/RuinsGuardian.h"
#include "../Character/TPSLayeredAnimInstance.h"
#include "Animation/AnimSequenceBase.h"

#include "../World/RPGBossGameMode.h"
#include "../World/RPGBossPortal.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Components/StaminaComponent.h"
#include "../Components/RPGSkillComponent.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGSaveSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianMechanicsTest,"UnrealTPS.Boss.Mechanics",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGuardianMechanicsTest::RunTest(const FString&)
{
	const auto Values=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* W=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Values);
	FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(W);
	UGameInstance* GI=NewObject<UGameInstance>(GEngine);
	Context.OwningGameInstance=GI; W->SetGameInstance(GI);
	FURL URL; URL.AddOption(TEXT("game=/Script/Engine.GameModeBase")); W->SetGameMode(URL); W->InitializeActorsForPlay(URL); W->BeginPlay();
	FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATPSCharacter* P=W->SpawnActor<ATPSCharacter>(FVector(250,0,155),FRotator::ZeroRotator,Params);
	ARuinsGuardian* B=W->SpawnActor<ARuinsGuardian>(FVector(0,0,155),FRotator::ZeroRotator,Params);
	P->GetCharacterMovement()->DisableMovement(); B->GetCharacterMovement()->DisableMovement();
	TestEqual(TEXT("Initial HP"),B->HealthComponent->GetMaxHealth(),2500.f);
	TestEqual(TEXT("Movement speed increased 20 percent"),B->GetChaseSpeed(),360.f);
	TestEqual(TEXT("Dormant invulnerable"),B->HealthComponent->TakeDamage(10),0.f);
	B->Activate(P); B->Tick(.2f);
	TestTrue(TEXT("Close player does not skip observation"),B->Phase==EGuardianPhase::Approach);
	B->Tick(.4f);
	TestTrue(TEXT("Observation circles and backs away from close player"),B->GetPendingMovementInputVector().Y>0 && B->GetPendingMovementInputVector().X<0);
	B->ConsumeMovementInputVector();
	B->Attack=EGuardianAttack::Slam;
	TestTrue(TEXT("Close range does not repeat only melee"),B->SelectAttack(200)==EGuardianAttack::Charge);
	B->Attack=EGuardianAttack::Charge;
	TestTrue(TEXT("Close range also selects combo"),B->SelectAttack(200)==EGuardianAttack::Slam);
	B->BeginAttack(EGuardianAttack::Slam);
	TestEqual(TEXT("A single masked plane draws the sector"),B->Telegraph->GetInstanceCount(),1);
	TestTrue(TEXT("Sector starts with a diagonal swing"), B->Motion->GetCurrentSequence()->GetName().Contains(TEXT("Attack_01")));
	TestFalse(TEXT("First swing initially tracks"), B->IsAimLocked());
	const float Before=P->GetHealthComponent()->GetCurrentHealth();
	B->Tick(.4f);
	TestEqual(TEXT("No damage during warning"),P->GetHealthComponent()->GetCurrentHealth(),Before);
	B->Tick(.35f); const FVector Locked=B->AttackDirection;
	TestTrue(TEXT("Aim lock matches final quarter of the warning"), B->IsAimLocked());
	TestTrue(TEXT("Sector fill follows attack clock"), FMath::IsNearlyEqual(B->GetWarningProgress(), .75f));
	P->SetActorLocation(FVector(0,250,155)); B->Tick(.1f);
	TestTrue(TEXT("Aim locks late"),B->AttackDirection.Equals(Locked,.01f));
	B->Tick(.15f);
	TestEqual(TEXT("Sidestep avoids slam"),P->GetHealthComponent()->GetCurrentHealth(),Before);
	TestTrue(TEXT("First impact continues directly into combo"),B->Phase==EGuardianPhase::ComboLink && B->bComboActive);
	P->SetActorLocation(FVector(250,0,155)); B->SetActorRotation(FRotator::ZeroRotator);
	B->ComboSequenceCount=0; B->BeginAttack(EGuardianAttack::Slam); B->Tick(.98f);
	TestEqual(TEXT("Combo A does not hit before one second"),P->GetHealthComponent()->GetCurrentHealth(),Before);
	B->Tick(.02f);
	TestEqual(TEXT("Slam damage"),P->GetHealthComponent()->GetCurrentHealth(),Before-25);
	B->TryHit(B->AttackOrigin,B->AttackOrigin);
	TestEqual(TEXT("No repeated damage"),P->GetHealthComponent()->GetCurrentHealth(),Before-25);
	TestEqual(TEXT("Second warning visible during first follow-through"),B->Telegraph->GetInstanceCount(),1);
	B->Tick(1.18f);
	TestEqual(TEXT("Horizontal swing uses sweep animation"),B->Motion->GetCurrentSequence(),B->SweepAnimation.Get());
	TestEqual(TEXT("Combo A delays second hit"),P->GetHealthComponent()->GetCurrentHealth(),Before-25);
	B->Tick(.02f); TestEqual(TEXT("Combo A second hit at 2.2 seconds"),P->GetHealthComponent()->GetCurrentHealth(),Before-50);
	TestTrue(TEXT("Finisher is locked for all .4 seconds including follow-through"), B->IsAimLocked());
	B->Tick(.1f);
	TestTrue(TEXT("Finisher fill starts before next windup"), FMath::IsNearlyEqual(B->GetWarningProgress(),.25f,.001f));
	B->Tick(.28f);
	TestEqual(TEXT("Overhead finish uses vertical clip"), B->Motion->GetCurrentSequence(),B->ShockAnimation.Get());
	TestEqual(TEXT("Combo A waits for fast finisher"),P->GetHealthComponent()->GetCurrentHealth(),Before-50);
	B->Tick(.02f); TestEqual(TEXT("Combo A third hit at 2.6 seconds"),P->GetHealthComponent()->GetCurrentHealth(),Before-75);
	TestTrue(TEXT("Only final hit enters recovery"),B->Phase==EGuardianPhase::Recovery && !B->bComboActive);
	B->Tick(.5f); TestTrue(TEXT("Final recovery is an attack opportunity"),B->Phase==EGuardianPhase::Recovery);
	P->GetHealthComponent()->Heal(100); B->BeginAttack(EGuardianAttack::Slam);
	TestEqual(TEXT("Second combo selects offbeat variant"),B->ComboVariant,1);
	B->Tick(1.f); TestEqual(TEXT("Combo B first hit at one second"),P->GetHealthComponent()->GetCurrentHealth(),Before-25);
	B->Tick(.68f); TestEqual(TEXT("Combo B delays second hit"),P->GetHealthComponent()->GetCurrentHealth(),Before-25);
	B->Tick(.02f); TestEqual(TEXT("Combo B second hit at 1.7 seconds"),P->GetHealthComponent()->GetCurrentHealth(),Before-50);
	B->Tick(.38f); TestEqual(TEXT("Combo B waits for fast finisher"),P->GetHealthComponent()->GetCurrentHealth(),Before-50);
	B->Tick(.02f); TestEqual(TEXT("Combo B third hit at 2.1 seconds"),P->GetHealthComponent()->GetCurrentHealth(),Before-75);
	P->GetHealthComponent()->Heal(100); B->BeginAttack(EGuardianAttack::Slam); B->Tick(2.6f);
	TestEqual(TEXT("Large frame consumes all three beats once"),P->GetHealthComponent()->GetCurrentHealth(),Before-75);
	P->GetHealthComponent()->Heal(100); B->BeginAttack(EGuardianAttack::Slam); B->Tick(1.f); B->AbortEncounter(); B->Tick(5.f);
	TestEqual(TEXT("Abort cancels pending combo damage"),P->GetHealthComponent()->GetCurrentHealth(),Before-25);
	TestFalse(TEXT("Abort clears combo state"),B->bComboActive);
	B->Activate(P);
	P->GetHealthComponent()->Heal(100);
	B->BeginAttack(EGuardianAttack::Shockwave); P->SetActorLocation(FVector(650,0,155)); B->Tick(1.41f);
	TestEqual(TEXT("Outside shock radius safe"),P->GetHealthComponent()->GetCurrentHealth(),Before);
	P->SetActorLocation(FVector(250,0,155)); P->GetHealthComponent()->SetInvulnerable(true);
	B->BeginAttack(EGuardianAttack::Shockwave); B->Tick(1.41f); P->GetHealthComponent()->SetInvulnerable(false); B->TryHit(B->AttackOrigin,B->AttackOrigin);
	TestEqual(TEXT("Dodge immunity consumes attack"),P->GetHealthComponent()->GetCurrentHealth(),Before);
	B->BeginAttack(EGuardianAttack::Charge);
	TestTrue(TEXT("Close charge leaves room to counter"), FMath::IsNearlyEqual(B->ChargeReach,530.f));
	B->Tick(.6f);
	const float LockedReach = B->ChargeReach;
	P->SetActorLocation(FVector(1600,0,155));
	B->Tick(.2f);
	TestEqual(TEXT("Late movement does not extend the locked lane"), B->ChargeReach, LockedReach);
	AActor* Wall=W->SpawnActor<AActor>();
	UBoxComponent* WallBox=NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(WallBox); WallBox->SetBoxExtent(FVector(30,400,300));
	WallBox->SetCollisionProfileName(TEXT("BlockAll")); WallBox->RegisterComponent();
	Wall->SetActorLocation(FVector(500,0,155));
	B->BeginAttack(EGuardianAttack::Charge);
	TestTrue(TEXT("Charge preview stops at wall"), B->ChargeReach > 350.f && B->ChargeReach < 400.f);
	B->Tick(1.21f);
	TestEqual(TEXT("Charge lane persists during travel"), B->Telegraph->GetInstanceCount(),1);
	B->Tick(.5f);
	TestTrue(TEXT("Charge stops on wall"),B->Phase==EGuardianPhase::Recovery && B->GetActorLocation().X<400);
	TestEqual(TEXT("Wall protects player"),P->GetHealthComponent()->GetCurrentHealth(),Before);
	Wall->Destroy(); B->SetActorLocation(FVector(0,0,155));
	B->BeginAttack(EGuardianAttack::Charge); B->Tick(1.21f); B->Tick(2.f);
	TestTrue(TEXT("Charge limited to twelve metres"),FMath::IsNearlyEqual(B->GetActorLocation().X,1200.f,1.f));
	B->SetActorLocation(FVector(0,0,155)); P->SetActorLocation(FVector(250,0,155));
	B->HealthComponent->TakeDamage(1250); TestTrue(TEXT("50 percent enters phase two"),B->IsEnraged());
	B->PatternCount=2; B->Phase=EGuardianPhase::Approach; B->PhaseTime=0; B->Tick(.01f);
	TestTrue(TEXT("Phase two selects shockwave"),B->Attack==EGuardianAttack::Shockwave);
	TestTrue(TEXT("Rage warning is faster"),FMath::IsNearlyEqual(B->WarningDuration,.96f,.0001f));
	TestEqual(TEXT("Rage range snapshot"),B->AttackRangeScale,1.2f);
	TestEqual(TEXT("Rage movement speed"),B->GetChaseSpeed(),420.f);
	B->FinishAttack(); B->Tick(.66f); TestEqual(TEXT("Rage still observes between complete patterns"),B->PhaseTime,1.4f);
	B->ApplySlow(.9f,10.f); TestEqual(TEXT("Slow capped at 15 percent"),B->GetSlowMultiplier(),.85f);
	B->ApplyFreeze(10); TestTrue(TEXT("Initial freeze accepted"),B->IsFrozen());
	W->Tick(LEVELTICK_All,.31f); TestFalse(TEXT("Freeze ends after .3 seconds"),B->IsFrozen());
	B->ApplyFreeze(10); TestFalse(TEXT("Repeat freeze immune"),B->IsFrozen());
	for (int32 I=0;I<51;++I) W->Tick(LEVELTICK_All,.1f);
	B->ApplyFreeze(10); TestTrue(TEXT("Freeze returns after immunity"),B->IsFrozen());
	B->AbortEncounter(); TestEqual(TEXT("Abort clears warnings"),B->Telegraph->GetInstanceCount(),0);
	// A player behind the boss must not cause an instant 180-degree turn on recovery.
	B->Activate(P); B->Phase=EGuardianPhase::Recovery; B->PhaseTime=.6f;
	for (int32 I=0;I<4;++I) W->Tick(LEVELTICK_All,.1f);
	B->SetActorRotation(FRotator::ZeroRotator); P->SetActorLocation(FVector(-250,0,155));
	B->Tick(.01f);
	TestTrue(TEXT("Turn rate is bounded even for a player behind"),FMath::Abs(B->GetActorRotation().Yaw)<=2.21f);
	// Simulate a health threshold crossed while an attack warning is already visible.
	B->HealthComponent->Heal(2500); B->SetActorRotation(FRotator::ZeroRotator);
	P->SetActorLocation(FVector(575,0,155)); B->BeginAttack(EGuardianAttack::Shockwave);
	B->HealthComponent->TakeDamage(1250);
	TestEqual(TEXT("Current warning does not grow mid-attack"),B->AttackRangeScale,1.f);
	P->GetHealthComponent()->Heal(100);
	B->Tick(1.21f); TestEqual(TEXT("Old normal shockwave still misses outside player"),P->GetHealthComponent()->GetCurrentHealth(),Before);
	B->BeginAttack(EGuardianAttack::Shockwave); B->Tick(.97f);
	TestEqual(TEXT("Next rage shockwave hits expanded range"),P->GetHealthComponent()->GetCurrentHealth(),Before-35);
	B->HealthComponent->Heal(2500);
	B->SetActorRotation(FRotator::ZeroRotator); P->SetActorLocation(FVector(-250,0,155));
	B->BeginAttack(EGuardianAttack::Slam); B->Tick(.2f);
	TestTrue(TEXT("Combo tracking leaves room to get behind"),FMath::Abs(B->GetActorRotation().Yaw)<=11.01f);
	for (int32 Strike=0;Strike<3;++Strike)
	{
		B->ComboStrike=Strike; B->SetActorRotation(FRotator::ZeroRotator); B->BeginComboStrike();
		TestFalse(TEXT("Behind boss is safe for every combo strike"),B->IsInsideComboShape(FVector2D(-200,0),42));
		TestEqual(TEXT("Only second strike covers wide flanks"),B->IsInsideComboShape(FVector2D(150,350)),Strike==1);
		TestEqual(TEXT("Only third strike reaches far forward"),B->IsInsideComboShape(FVector2D(650,0)),Strike==2);
		TestEqual(TEXT("Lateral escape avoids narrow third strike"),B->IsInsideComboShape(FVector2D(250,200)),Strike!=2);
		if (Strike==1 || Strike==2)
		{
			FTransform Warning; B->Telegraph->GetInstanceTransform(0,Warning,true);
			TestEqual(TEXT("Rectangular warning matches reach"),Warning.GetScale3D().X*100.,Strike==1 ? 320. : 700.);
			TestEqual(TEXT("Rectangular warning matches width"),Warning.GetScale3D().Y*100.,Strike==1 ? 840. : 180.);
		}
	}
	// Verify actual damage on the new second/third shapes, not only the geometry helper.
	for (int32 Strike=1;Strike<=2;++Strike)
	{
		P->GetHealthComponent()->Heal(100); P->SetActorLocation(FVector(150,350,155));
		B->BeginAttack(EGuardianAttack::Slam); B->ComboStrike=Strike; B->SetActorRotation(FRotator::ZeroRotator); B->BeginComboStrike();
		B->PhaseTime=.1f; B->Tick(.1f);
		TestEqual(TEXT("Wide sweep hits flank while forward finisher misses"),P->GetHealthComponent()->GetCurrentHealth(),Strike==1 ? Before-25 : Before);
	}
	B->AbortEncounter(); P->GetHealthComponent()->SetInvulnerable(true); B->Activate(P);
	for (int32 I=0;I<1800;++I) B->Tick(.1f);
	int32 ExtraEnemies=0;
	for (TActorIterator<AEnemyCharacter> It(W);It;++It) if (*It!=B) ++ExtraEnemies;
	TestEqual(TEXT("Three minutes of combat never summon adds"),ExtraEnemies,0);
	B->HealthComponent->Die();
	TestEqual(TEXT("Boss death clears warning"),B->Telegraph->GetInstanceCount(),0);
	W->EndPlay(EEndPlayReason::Quit); GEngine->DestroyWorldContext(W); W->DestroyWorld(false);
	return true;
}

static FRPGProfile TravelProfile;
static TWeakObjectPtr<ARuinsGuardian> OldBoss;
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FGuardianFlowStep, FAutomationTestBase*, Test, int32, Stage);
bool FGuardianFlowStep::Update()
{
	static int32 WaitingStage=-1;
	static double WaitingSince=0;
	if (WaitingStage!=Stage) { WaitingStage=Stage; WaitingSince=FPlatformTime::Seconds(); }
	if (FPlatformTime::Seconds()-WaitingSince>30) { Test->AddError(TEXT("Travel/respawn timed out")); return true; }
	UWorld* W=GEditor->PlayWorld;
	if (!W || !W->HasBegunPlay()) return false;
	APlayerController* PC=W->GetFirstPlayerController();
	ATPSCharacter* P=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!P) return false;
	auto* Mode=W->GetAuthGameMode<ARPGBossGameMode>();
	if (Stage==0)
	{
		auto Profile=P->GetProgression()->GetProfile(); Profile.Level=5; Profile.StatPoints=12; Profile.SkillPoints=2; Profile.Gold=73; Profile.Herbs=4; Profile.HerbQuestState=1; Profile.SkillRanks={1,1,0,0};
		FRPGEquipmentInstance Gear; Gear.Id=FGuid::NewGuid(); Gear.Slot=ERPGEquipmentSlot::Armor; Gear.Enhancement=3; Gear.Failures=2; Gear.bEquipped=true; Profile.Equipment.Add(Gear); Profile.Materials={8,9,0};
		Test->TestTrue(TEXT("Valid level five profile"),P->GetProgression()->RestoreProfile(Profile)); P->GetProgression()->GrantGold(1);
		TravelProfile=P->GetProgression()->GetProfile();
		for (TActorIterator<ARPGBossPortal> It(W);It;++It)
		{
			P->SetActorLocation(It->GetActorLocation()+FVector(-130,0,60));
			Test->TestTrue(TEXT("Entry accepts level five"),It->CanInteract_Implementation(P));
			It->Interact_Implementation(P); return true;
		}
		Test->AddError(TEXT("Adventure entrance missing")); return true;
	}
	if (Stage==1 || Stage==2 || Stage==3 || Stage==4 || Stage==5 || Stage==7)
		if (!Test->TestNotNull(TEXT("Boss map loaded"),Mode)) return true;
	if (Stage==1)
	{
		const auto Profile=P->GetProgression()->GetProfile();
		Test->TestEqual(TEXT("Travel preserves gold"),Profile.Gold,TravelProfile.Gold);
		Test->TestEqual(TEXT("Travel preserves herbs"),Profile.Herbs,4);
		Test->TestEqual(TEXT("Travel preserves equipment"),Profile.Equipment.Num(),1);
		if(Profile.Equipment.Num()==1) Test->TestEqual(TEXT("Travel preserves enhancement pity"),Profile.Equipment[0].Failures,2);
		Test->TestEqual(TEXT("Travel preserves ore"),Profile.Materials[0],8);
		Test->TestEqual(TEXT("Travel preserves quest"),Profile.HerbQuestState,1);
		Test->TestEqual(TEXT("Travel preserves skills"),Profile.SkillRanks[0],1);
		Test->TestTrue(TEXT("Safe entrance"),P->IsInSafeArea());
		Test->TestTrue(TEXT("Return available before battle"),Mode->CanReturn());
		PC->SetControlRotation(FRotator(-12,0,0));
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation/BossEntrance.png"),true,false);
		P->SetActorLocation(FVector(-1450,0,110));
	}
	if (Stage==2)
	{
		Test->TestFalse(TEXT("Battle blocks return"),Mode->CanReturn());
		Test->TestFalse(TEXT("Boss encounter blocks gear changes"),P->GetProgression()->CanChangeEquipment());
		Test->TestTrue(TEXT("Guardian activated"),Mode->GetBoss()->GetPhase()!=EGuardianPhase::Dormant);
		P->GetStamina()->Spend(30);
		Test->TestTrue(TEXT("Skill can start in arena"),P->GetSkills()->TryActivateSlot(1));
		OldBoss=Mode->GetBoss();
		P->GetHealthComponent()->Die();
		Mode->RespawnInTown(PC);
	}
	if (Stage==3)
	{
		Test->TestTrue(TEXT("Retry entrance"),P->IsInSafeArea());
		Test->TestEqual(TEXT("Retry full health"),P->GetHealthComponent()->GetHealthPercent(),1.f);
		Test->TestEqual(TEXT("Retry full stamina"),P->GetStamina()->GetCurrent(),P->GetStamina()->GetMaximum());
		Test->TestEqual(TEXT("Retry clears cooldown"),P->GetSkills()->GetCooldownRemaining(ERPGSkill::FrostNova),0.f);
		Test->TestTrue(TEXT("Fresh boss after retry"),Mode->GetBoss()!=OldBoss.Get());
		Test->TestEqual(TEXT("Retry resets boss HP"),Mode->GetBoss()->HealthComponent->GetCurrentHealth(),2500.f);
		P->SetActorLocation(FVector(-400,0,110)); P->GetHealthComponent()->SetInvulnerable(true);
	}
	if (Stage==4)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation/BossBattle.png"),true,false);
		Mode->GetBoss()->HealthComponent->TakeDamage(3000,PC,P);
		Mode->GetBoss()->HealthComponent->Die(PC,P);
		const auto Profile=P->GetProgression()->GetProfile();
		Test->TestTrue(TEXT("First clear recorded"),Profile.bRuinsGuardianDefeated);
		Test->TestEqual(TEXT("Only one reward"),Profile.Gold,TravelProfile.Gold+200);
		Test->TestEqual(TEXT("500 XP advances level"),Profile.Level,6);
		Test->TestEqual(TEXT("XP remainder"),Profile.Experience,200);
		FString Slot; FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot);
		auto* Saved=Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
		if (Test->TestNotNull(TEXT("Disk save exists"),Saved))
		{
			Test->TestTrue(TEXT("Disk has clear flag"),Saved->Profile.bRuinsGuardianDefeated);
			Test->TestEqual(TEXT("Disk reward atomic"),Saved->Profile.Gold,Profile.Gold);
		}
	}
	if (Stage==5)
	{
		Test->TestTrue(TEXT("Victory opens exit"),Mode->CanReturn());
		for (TActorIterator<ARPGBossPortal> It(W);It;++It)
		{
			P->SetActorLocation(It->GetActorLocation()+FVector(130,0,60)); It->Interact_Implementation(P); return true;
		}
		Test->AddError(TEXT("Return portal missing"));
	}
	if (Stage==6)
	{
		Test->TestNull(TEXT("Returned to adventure"),Mode);
		Test->TestTrue(TEXT("Returned to town"),P->IsInSafeArea());
		Test->TestTrue(TEXT("Travel keeps clear record"),P->GetProgression()->GetProfile().bRuinsGuardianDefeated);
		for (TActorIterator<ARPGBossPortal> It(W);It;++It)
		{ P->SetActorLocation(It->GetActorLocation()+FVector(-130,0,60)); It->Interact_Implementation(P); return true; }
	}
	if (Stage==7)
	{
		Test->TestEqual(TEXT("Rematch fresh boss"),Mode->GetBoss()->HealthComponent->GetCurrentHealth(),2500.f);
		const int64 Gold=P->GetProgression()->GetProfile().Gold;
		P->SetActorLocation(FVector(-400,0,110)); Mode->Tick(.1f);
		Mode->GetBoss()->HealthComponent->TakeDamage(3000,PC,P);
		Test->TestEqual(TEXT("Rematch grants no gold"),P->GetProgression()->GetProfile().Gold,Gold);
		Test->TestEqual(TEXT("Rematch grants no XP"),P->GetProgression()->GetProfile().Experience,200);
	}
	if (Stage==8)
	{
		Test->TestNull(TEXT("Fresh session starts in adventure"),Mode);
		Test->TestTrue(TEXT("Fresh session starts in town"),P->IsInSafeArea());
		Test->TestTrue(TEXT("Fresh session restores clear flag"),P->GetProgression()->GetProfile().bRuinsGuardianDefeated);
		Test->TestFalse(TEXT("Fresh session cannot claim twice"),P->GetProgression()->GrantGuardianVictory());
		Test->TestEqual(TEXT("Fresh session preserves herbs"),P->GetProgression()->GetProfile().Herbs,4);
		Test->TestEqual(TEXT("Fresh session preserves quest"),P->GetProgression()->GetProfile().HerbQuestState,1);
	}
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianFlowTest,"UnrealTPS.Boss.TravelRetryRewards",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGuardianFlowTest::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_"))) { AddError(TEXT("Isolated test save required")); return false; }
	UGameplayStatics::DeleteGameInSlot(Slot,0);
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/RPG_Adventure")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	for (int32 Stage=0;Stage<8;++Stage)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.f));
		ADD_LATENT_AUTOMATION_COMMAND(FGuardianFlowStep(this,Stage));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/RPG_Adventure")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.f));
	ADD_LATENT_AUTOMATION_COMMAND(FGuardianFlowStep(this,8));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// An input-driven level 5 probe: balanced investments, two rank-2 skills,
// walking/chasing, recovery-window combos, nova and timed rolls. No damage cheats.
class FGuardianCombatProbe : public IAutomationLatentCommand
{
public:
	explicit FGuardianCombatProbe(FAutomationTestBase* InTest) : Test(InTest) {}
	virtual bool Update() override
	{
		UWorld* W=GEditor->PlayWorld;
		if (!W || !W->HasBegunPlay()) return FPlatformTime::Seconds()-Created>45;
		auto* Mode=W->GetAuthGameMode<ARPGBossGameMode>();
		APlayerController* PC=W->GetFirstPlayerController();
		ATPSCharacter* P=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
		if (!Mode || !P || !Mode->GetBoss()) { Test->AddError(TEXT("Combat probe actors missing")); return true; }
		ARuinsGuardian* B=Mode->GetBoss();
		if (Started<0)
		{
			auto Profile=P->GetProgression()->GetProfile(); Profile.Level=5; Profile.Investments={4,4,0,4}; Profile.SkillRanks={2,2,0,0};
			P->GetProgression()->RestoreProfile(Profile);
			P->GetHealthComponent()->Heal(500);
			P->SetActorLocation(FVector(-1450,0,110));
			Started=W->GetTimeSeconds();
			W->GetWorldSettings()->SetTimeDilation(1.f);
			PC->ConsoleCommand(TEXT("r.SetRes 1920x1080w"),true);
		}
		const float Elapsed=W->GetTimeSeconds()-Started;
		if (P->GetStamina()->GetCurrent()<30.f) bRecoveringStamina=true;
		else if (P->GetStamina()->GetCurrent()>75.f) bRecoveringStamina=false;
		if (LastHealth>=0 && P->GetHealthComponent()->GetCurrentHealth()<LastHealth)
			Test->AddInfo(FString::Printf(TEXT("Probe hit at %.2f: phase %d warning %.2f rolling %d, successful rolls %d"),Elapsed,int32(B->Phase),B->PhaseTime,P->bIsDodging,Rolls));
		LastHealth=P->GetHealthComponent()->GetCurrentHealth();
		if (B->HealthComponent->IsDead() || P->IsDead() || Elapsed>300)
		{
			P->StopFire();
			Test->AddInfo(FString::Printf(TEXT("BALANCE_PROBE: %.1f game seconds, boss HP %.0f, player HP %.0f"),Elapsed,B->HealthComponent->GetCurrentHealth(),P->GetHealthComponent()->GetCurrentHealth()));
			Test->TestTrue(TEXT("Level five combo/roll probe can defeat guardian"),B->HealthComponent->IsDead());
			W->GetWorldSettings()->SetTimeDilation(1.f);
			return true;
		}
		AEnemyCharacter* CombatTarget=B;
		const FVector BossToward=(B->GetActorLocation()-P->GetActorLocation()).GetSafeNormal2D();
		const float BossDistance=FVector::Dist2D(B->GetActorLocation(),P->GetActorLocation());
		const FVector Toward=(CombatTarget->GetActorLocation()-P->GetActorLocation()).GetSafeNormal2D();
		const float Distance=FVector::Dist2D(CombatTarget->GetActorLocation(),P->GetActorLocation());
		PC->SetControlRotation(FRotator(-18,Toward.Rotation().Yaw,0));
		const float SafeDistance=(B->Attack==EGuardianAttack::LeapSlam ? 300.f : B->Attack==EGuardianAttack::Shockwave ? 500.f : 380.f)*B->AttackRangeScale+90.f;
		const FVector Sideways(-BossToward.Y,BossToward.X,0);
		const bool InChargeLane=FMath::PointDistToSegment(P->GetActorLocation(),B->AttackOrigin,B->AttackOrigin+B->AttackDirection*B->ChargeReach)<110.f*B->AttackRangeScale+70.f;
		const FVector Offset=P->GetActorLocation()-B->AttackOrigin;
		const FVector AttackSide(-B->AttackDirection.Y,B->AttackDirection.X,0);
		const bool InWarning=B->Attack==EGuardianAttack::Charge ? InChargeLane : B->Attack==EGuardianAttack::Slam
			? B->IsInsideComboShape(FVector2D(FVector::DotProduct(Offset,B->AttackDirection),FVector::DotProduct(Offset,AttackSide)),90.f)
			: B->Attack==EGuardianAttack::LeapSlam ? Offset.Size2D()<SafeDistance : BossDistance<SafeDistance;
		const bool ActiveWarning=B->Phase==EGuardianPhase::Leap || (B->Phase==EGuardianPhase::Windup && B->Attack!=EGuardianAttack::LeapSlam);
		const FVector AwayFromWarning=B->Attack==EGuardianAttack::LeapSlam ? Offset.GetSafeNormal2D() : -BossToward;
		if (ActiveWarning && InWarning && B->PhaseTime<.25f && !P->bIsDodging)
		{
			P->CachedMoveDirection=B->Attack==EGuardianAttack::Charge ? Sideways : AwayFromWarning;
			P->Dodge();
			if (P->bIsDodging) { ++Rolls; Test->AddInfo(FString::Printf(TEXT("Probe roll at %.2f, warning %.2f"),Elapsed,B->PhaseTime)); }
		}
		else if (ActiveWarning && InWarning && B->Attack!=EGuardianAttack::Charge)
		{
			P->StopFire();
			if (!P->bIsDodging) P->AddMovementInput(AwayFromWarning);
		}
		else if (bRecoveringStamina && !P->bIsDodging)
		{
			// Recover through normal movement/rest, without refilling the resource directly.
			P->StopFire();
			FVector Retreat=-BossToward;
			if (P->GetActorLocation().Size2D()>1400.f) Retreat=(Sideways-P->GetActorLocation().GetSafeNormal2D()*.65f).GetSafeNormal2D();
			P->AddMovementInput(Retreat);
		}
		else if (!P->bIsDodging && B->Phase!=EGuardianPhase::Charge)
		{
			if (Distance>205.f) { P->StopFire(); P->AddMovementInput(Toward); }
			else
			{
				P->SetActorRotation(Toward.Rotation());
				if (B->Phase==EGuardianPhase::Recovery || (B->Phase==EGuardianPhase::Approach && B->PhaseTime>.25f))
				{
					const bool SafeToCast=B->Phase==EGuardianPhase::Recovery || (B->Phase==EGuardianPhase::Approach && B->PhaseTime>.45f);
					if (SafeToCast && !P->GetSkills()->IsCasting() && P->CanStartSkill() && P->GetSkills()->GetCooldownRemaining(ERPGSkill::FrostNova)<=0) P->GetSkills()->TryActivateSlot(1);
					else P->StartFire();
				}
				else P->StopFire();
			}
		}
		if (B->Phase==EGuardianPhase::Windup && B->PhaseTime<.6f && B->PhaseTime>.3f)
		{
			const int32 Bit=1<<int32(B->Attack);
			if (!(Screenshots&Bit))
			{
				Screenshots|=Bit;
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Automation/GuardianPattern%d.png"),int32(B->Attack)),false,false);
			}
		}
		return false;
	}
private:
	FAutomationTestBase* Test;
	double Created=FPlatformTime::Seconds();
	float Started=-1;
	int32 Screenshots=0;
	float LastHealth=-1;
	int32 Rolls=0;
	bool bRecoveringStamina=false;
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianCombatTest,"UnrealTPS.Boss.CombatProbe",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGuardianCombatTest::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_"))) { AddError(TEXT("Isolated test save required")); return false; }
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/RPG_BossRuins")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.f));
	ADD_LATENT_AUTOMATION_COMMAND(FGuardianCombatProbe(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FGuardianVisualStep, FAutomationTestBase*, Test, int32, Stage);
bool FGuardianVisualStep::Update()
{
	UWorld* W=GEditor->PlayWorld;
	if (!Test->TestNotNull(TEXT("Visual play world"),W)) return true;
	auto* Mode=W->GetAuthGameMode<ARPGBossGameMode>();
	APlayerController* PC=W->GetFirstPlayerController();
	ATPSCharacter* P=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Mode || !P || !Mode->GetBoss()) { Test->AddError(TEXT("Visual scene actors missing")); return true; }
	ARuinsGuardian* B=Mode->GetBoss();
	if (Stage>=10)
	{
		const FString Name=Stage==10 ? TEXT("GuardianEntranceView") : FString::Printf(TEXT("GuardianView%d"),Stage-10);
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation")/(Name+TEXT(".png")),false,false);
		return true;
	}
	if (Stage==8)
	{
		B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(1.f);
		Test->TestTrue(TEXT("Retry starts during flight"),B->bLeapInFlight);
		P->GetHealthComponent()->Die();
		Mode->Tick(.01f);
		Test->TestFalse(TEXT("Player death cancels airborne attack"),B->bLeapInFlight);
		Test->TestEqual(TEXT("Player death clears landing warning"),B->Telegraph->GetInstanceCount(),0);
		Mode->RespawnInTown(PC);
		Test->TestTrue(TEXT("Retry cancels combo"),!Mode->GetBoss()->bComboActive);
		Test->TestFalse(TEXT("Retry cancels leap"),Mode->GetBoss()->bLeapInFlight);
		return true;
	}
	if (Stage==0)
	{
		PC->ConsoleCommand(TEXT("r.MotionBlurQuality 0"),true);
		PC->SetControlRotation(FRotator(-15,0,0));
	}
	else
	{
		P->SetActorLocation(FVector(Stage==1 ? -600.f : -780.f,-180,110));
		B->SetActorLocation(FVector(0,0,155));
		Mode->Tick(.05f);
		P->GetHealthComponent()->SetInvulnerable(true);
		B->SetActorTickEnabled(false);
		PC->SetControlRotation(FRotator(-22,15,0));
		P->SetActorRotation(FRotator(0,15,0));
		if (Stage==3) B->HealthComponent->TakeDamage(1250,PC,P);
		if (Stage>=6)
		{
			B->ResetLeap(true);
			B->HealthComponent->Heal(2500);
			B->SetActorLocation(FVector(0,0,157));
			P->SetActorLocation(FVector(-950,0,110));
			B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(.8f);
			Test->TestTrue(TEXT("Leap takes off in actual arena"),B->bLeapInFlight);
			P->SetActorLocation(Stage==6 ? FVector(-1400,-900,110) : FVector(-1000,-500,110));
			B->Tick(Stage==6 ? .35f : .7f);
			PC->SetControlRotation(Stage==6 ? FRotator(12,45,0) : FRotator(-15,30,0));
			if (Stage==7) Test->TestEqual(TEXT("Actual arena landing opening"),B->PhaseTime,1.5f);
		}
		else if (Stage>=4)
		{
			B->HealthComponent->Heal(2500); B->BeginAttack(EGuardianAttack::Slam);
			B->ComboStrike=Stage-3; B->BeginComboStrike();
		}
		else B->BeginAttack(Stage==1 ? EGuardianAttack::Slam : Stage==2 ? EGuardianAttack::Charge : EGuardianAttack::Shockwave);
		// Capture the actual windup pose and fill front instead of a frozen frame zero.
		if (Stage < 6) B->Tick(B->WarningDuration * (Stage == 1 ? .6f : .8f));
		if (Stage == 2)
			Test->TestTrue(TEXT("Flat arena floor does not truncate the charge lane"),B->ChargeReach > 1000.f);
		FHitResult Gate;
		FCollisionQueryParams Query; Query.AddIgnoredActor(P); Query.AddIgnoredActor(B);
		Test->TestTrue(TEXT("Closed gate physically blocks entrance"),W->LineTraceSingleByChannel(Gate,FVector(-1600,0,100),FVector(-2200,0,100),ECC_Visibility,Query) && Gate.GetActor()->ActorHasTag(TEXT("BossGate")));
	}
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianVisualTest,"UnrealTPS.Boss.VisualArena",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGuardianVisualTest::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_"))) { AddError(TEXT("Isolated test save required")); return false; }
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/RPG_BossRuins")));
	FRequestPlaySessionParams Params;
	Params.bAllowOnlineSubsystem=false;
	Params.EditorPlaySettings=NewObject<ULevelEditorPlaySettings>();
	Params.EditorPlaySettings->AddToRoot();
	Params.EditorPlaySettings->NewWindowWidth=1280;
	Params.EditorPlaySettings->NewWindowHeight=720;
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIEForAutomationCommand(Params));
	for (int32 Stage=0;Stage<8;++Stage)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.f));
		ADD_LATENT_AUTOMATION_COMMAND(FGuardianVisualStep(this,Stage));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));
		ADD_LATENT_AUTOMATION_COMMAND(FGuardianVisualStep(this,Stage+10));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.f));
	ADD_LATENT_AUTOMATION_COMMAND(FGuardianVisualStep(this,8));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}
#endif
