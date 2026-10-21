#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGPlayerState.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../Components/StaminaComponent.h"
#include "../Components/HealthComponent.h"
#include "../Character/TPSCharacter.h"
#include "../Enemy/EnemyCharacter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "../Weapon/WeaponBase.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "../Components/RPGSkillComponent.h"
#include "../Components/EnemyCombatComponent.h"
#include "Components/BoxComponent.h"

namespace RPGTests
{
struct FWorldFixture
{
	UWorld* World;
	FWorldFixture()
	{
		const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
			.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
		World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		Context.SetCurrentWorld(World);
		UGameInstance* GI = NewObject<UGameInstance>(GEngine);
		Context.OwningGameInstance = GI;
		World->SetGameInstance(GI);
		FURL URL;
		URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
		World->SetGameMode(URL);
		World->GetAuthGameMode()->PlayerStateClass = ARPGPlayerState::StaticClass();
		World->InitializeActorsForPlay(URL);
		World->BeginPlay();
	}
	~FWorldFixture() { World->EndPlay(EEndPlayReason::Quit); GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
	AEnemyCharacter* Enemy(FVector Position = FVector(500, 0, 100))
	{
		const FTransform Transform(FRotator::ZeroRotator, Position);
		AEnemyCharacter* Result = World->SpawnActorDeferred<AEnemyCharacter>(AEnemyCharacter::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Result->AIControllerClass = nullptr;
		Result->AutoPossessAI = EAutoPossessAI::Disabled;
		Result->FinishSpawning(Transform);
		return Result;
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGGrowthTest, "UnrealTPS.RPG.Growth", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGGrowthTest::RunTest(const FString& Parameters)
{
	RPGTests::FWorldFixture Fixture;
	URPGProgressionComponent* P = Fixture.World->SpawnActor<ARPGPlayerState>()->Progression;
	TestFalse(TEXT("No points at level one"), P->InvestStat(ERPGStat::Health));
	P->GrantExperience(99);
	TestEqual(TEXT("Below threshold"), P->GetProfile().Level, 1);
	P->GrantExperience(1);
	TestEqual(TEXT("Exact threshold"), P->GetProfile().Level, 2);
	TestEqual(TEXT("Automatic health growth"), P->GetStat(ERPGStat::Health), 110.f);
	TestEqual(TEXT("Stat points granted"), P->GetProfile().StatPoints, 3);
	TestEqual(TEXT("Skill points granted"), P->GetProfile().SkillPoints, 1);
	TestFalse(TEXT("Invalid enum rejected"), P->InvestStat(static_cast<ERPGStat>(255)));
	TestTrue(TEXT("Health investment accepted"), P->InvestStat(ERPGStat::Health));
	TestEqual(TEXT("Investment affects health"), P->GetStat(ERPGStat::Health), 120.f);
	P->GrantRewards(357, 10);
	TestEqual(TEXT("Multiple levels"), P->GetProfile().Level, 4);
	TestEqual(TEXT("Remainder retained"), P->GetProfile().Experience, 7);
	P->GrantRewards(-1, 100);
	TestEqual(TEXT("Negative rewards rejected as a transaction"), P->GetProfile().Gold, int64(10));
	P->GrantExperience(MAX_int32);
	TestEqual(TEXT("Level cap"), P->GetProfile().Level, 50);
	TestEqual(TEXT("No XP beyond cap"), P->GetProfile().Experience, 0);
	TestEqual(TEXT("All stat points accounted for"), P->GetProfile().StatPoints, 146);
	P->GrantGold(MAX_int64);
	P->GrantGold(1);
	TestEqual(TEXT("Gold cannot overflow"), P->GetProfile().Gold, int64(MAX_int64));
	FRPGProfile Invalid = P->GetProfile();
	Invalid.Investments.Empty();
	TestFalse(TEXT("Malformed profile rejected"), P->RestoreProfile(Invalid));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGStaminaTest, "UnrealTPS.RPG.Stamina", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGStaminaTest::RunTest(const FString& Parameters)
{
	UStaminaComponent* S = NewObject<UStaminaComponent>();
	TestTrue(TEXT("Dodge costs 20"), S->Spend(S->DodgeCost));
	TestEqual(TEXT("Dodge balance"), S->GetCurrent(), 80.f);
	S->Update(1.f, false, false, false);
	TestEqual(TEXT("Recovery delayed"), S->GetCurrent(), 80.f);
	S->Update(1.f, false, false, false);
	TestEqual(TEXT("Only time after delay recovers"), S->GetCurrent(), 90.f);
	S->Update(2.f, false, true, false);
	TestEqual(TEXT("Attack blocks recovery"), S->GetCurrent(), 90.f);
	S->Update(20.f, true, true, false);
	TestEqual(TEXT("Sprint clamps at zero"), S->GetCurrent(), 0.f);
	TestFalse(TEXT("Insufficient stamina"), S->Spend(S->HeavyCost));
	TestFalse(TEXT("Negative cost rejected"), S->Spend(-1));
	S->Update(5.f, false, false, true);
	TestEqual(TEXT("Dead actors do not recover"), S->GetCurrent(), 0.f);
	S->SetMaximum(110);
	TestEqual(TEXT("Growth adds only maximum delta"), S->GetCurrent(), 10.f);
	S->SetMaximum(120, true);
	TestEqual(TEXT("Dead growth adds nothing"), S->GetCurrent(), 10.f);
	S->Update(20.f, false, false, false);
	TestEqual(TEXT("Recovery capped"), S->GetCurrent(), 120.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGRewardsTest, "UnrealTPS.RPG.RewardsAndHealth", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGRewardsTest::RunTest(const FString& Parameters)
{
	RPGTests::FWorldFixture Fixture;
	ARPGPlayerController* PC = Fixture.World->SpawnActor<ARPGPlayerController>();
	ARPGPlayerState* State = PC->GetPlayerState<ARPGPlayerState>();
	if (!TestNotNull(TEXT("Player-specific progression exists"), State)) return false;
	URPGProgressionComponent* P = State->Progression;
	ATPSCharacter* Player = Fixture.World->SpawnActor<ATPSCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
	PC->Possess(Player);
	Player->GetHealthComponent()->TakeDamage(40);
	P->GrantExperience(100);
	TestEqual(TEXT("Growth preserves missing HP"), Player->GetHealthComponent()->GetCurrentHealth(), 70.f);
	P->InvestStat(ERPGStat::Health);
	TestEqual(TEXT("Investment updates live HP"), Player->GetHealthComponent()->GetCurrentHealth(), 80.f);
	AEnemyCharacter* Enemy = Fixture.Enemy();
	Enemy->GrantDeathRewards(PC);
	TestEqual(TEXT("Living enemy cannot grant reward"), P->GetProfile().Gold, int64(0));
	Enemy->HealthComponent->Die(PC, Player);
	TestEqual(TEXT("Death awards gold"), P->GetProfile().Gold, int64(10));
	TestEqual(TEXT("Death awards XP"), P->GetProfile().Experience, 25);
	Enemy->HealthComponent->Die(PC, Player);
	Enemy->GrantDeathRewards(PC);
	TestEqual(TEXT("Death reward is idempotent"), P->GetProfile().Gold, int64(10));
	Fixture.Enemy()->HealthComponent->Die();
	TestEqual(TEXT("Unattributed death has no reward"), P->GetProfile().Gold, int64(10));
	Player->GetHealthComponent()->Die();
	P->GrantExperience(150);
	TestTrue(TEXT("Level-up does not resurrect"), Player->IsDead());
	TestEqual(TEXT("Dead HP remains zero"), Player->GetHealthComponent()->GetCurrentHealth(), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGSaveTest, "UnrealTPS.RPG.SaveRoundTrip", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGSaveTest::RunTest(const FString& Parameters)
{
	RPGTests::FWorldFixture Fixture;
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	const FString Slot = TEXT("RPGTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	URPGSaveSubsystem* Save = NewObject<URPGSaveSubsystem>(GI);
	Save->SlotName = Slot;
	URPGProgressionComponent* P = Fixture.World->SpawnActor<ARPGPlayerState>()->Progression;
	Save->LoadInto(P);
	P->GrantRewards(457, 123);
	P->InvestStat(ERPGStat::Melee);
	TestTrue(TEXT("Disk save succeeds"), Save->SaveProfile(P->GetProfile()));
	URPGSaveSubsystem* Reload = NewObject<URPGSaveSubsystem>(GI);
	Reload->SlotName = Slot;
	URPGProgressionComponent* Restored = Fixture.World->SpawnActor<ARPGPlayerState>()->Progression;
	Reload->LoadInto(Restored);
	TestEqual(TEXT("Level restored"), Restored->GetProfile().Level, 4);
	TestEqual(TEXT("XP restored"), Restored->GetProfile().Experience, 7);
	TestEqual(TEXT("Gold restored"), Restored->GetProfile().Gold, int64(123));
	TestEqual(TEXT("Investment restored"), Restored->GetStat(ERPGStat::Melee), 33.f);
	URPGSaveGame* Unsupported = NewObject<URPGSaveGame>();
	Unsupported->Version = 99;
	UGameplayStatics::SaveGameToSlot(Unsupported, Slot, 0);
	URPGSaveSubsystem* Blocked = NewObject<URPGSaveSubsystem>(GI);
	Blocked->SlotName = Slot;
	Blocked->LoadInto(Restored);
	TestFalse(TEXT("Unsupported save cannot be overwritten"), Blocked->SaveProfile(P->GetProfile()));
	TestFalse(TEXT("Failure is visible"), Blocked->GetLastError().IsEmpty());
	URPGSaveGame* Preserved = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
	TestTrue(TEXT("Original version remains on disk"), Preserved && Preserved->Version == 99);
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	URPGSaveGame* Malformed = NewObject<URPGSaveGame>();
	Malformed->Profile.StatPoints = -1;
	UGameplayStatics::SaveGameToSlot(Malformed, Slot, 0);
	URPGSaveSubsystem* Corrupt = NewObject<URPGSaveSubsystem>(GI);
	Corrupt->SlotName = Slot;
	Corrupt->LoadInto(Restored);
	TestFalse(TEXT("Corrupt profile cannot be overwritten"), Corrupt->SaveProfile(P->GetProfile()));
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	// A directory occupying the file path deterministically simulates a disk write failure.
	const FString BlockedPath = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + TEXT(".sav"));
	IFileManager::Get().MakeDirectory(*BlockedPath, true);
	TestFalse(TEXT("Disk failure reported"), Save->SaveProfile(P->GetProfile()));
	TestFalse(TEXT("Disk failure has UI message"), Save->GetLastError().IsEmpty());
	IFileManager::Get().DeleteDirectory(*BlockedPath, false, false);
	TestTrue(TEXT("Save retries after failure"), Save->SaveProfile(P->GetProfile()));
	TestTrue(TEXT("Successful retry clears error"), Save->GetLastError().IsEmpty());
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGCombatTest, "UnrealTPS.RPG.CombatScaling", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGCombatTest::RunTest(const FString& Parameters)
{
	RPGTests::FWorldFixture Fixture;
	ARPGPlayerController* PC = Fixture.World->SpawnActor<ARPGPlayerController>();
	ATPSCharacter* Player = Fixture.World->SpawnActor<ATPSCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
	PC->Possess(Player);
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	URPGProgressionComponent* P = Player->GetProgression();
	if (!TestNotNull(TEXT("Combat growth exists"), P)) return false;
	AEnemyCharacter* Enemy = Fixture.Enemy(FVector(140, 0, 100));
	Enemy->HealthComponent->SetMaxHealth(1000);
	Player->BeginMeleeAttack(false);
	Player->TraceMeleeHit();
	TestEqual(TEXT("Initial light damage"), Enemy->HealthComponent->GetCurrentHealth(), 975.f);
	P->GrantExperience(100);
	P->InvestStat(ERPGStat::Melee);
	Player->BeginMeleeAttack(false);
	Player->TraceMeleeHit();
	TestEqual(TEXT("Level and investment affect hit damage"), Enemy->HealthComponent->GetCurrentHealth(), 946.f);
	Player->BeginMeleeAttack(false, 2);
	Player->TraceMeleeHit();
	TestTrue(TEXT("Last combo multiplier"), FMath::IsNearlyEqual(Enemy->HealthComponent->GetCurrentHealth(), 905.4f, 0.01f));
	Player->BeginMeleeAttack(true);
	Player->TraceMeleeHit();
	TestTrue(TEXT("Heavy multiplier"), FMath::IsNearlyEqual(Enemy->HealthComponent->GetCurrentHealth(), 806.8f, 0.01f));
	TestEqual(TEXT("Heavy spends once"), Player->GetStamina()->GetCurrent(), 75.f);
	Player->CancelMelee();
	Player->StartHeavyCharge();
	Player->StopHeavyCharge();
	TestEqual(TEXT("Early charge cancellation is free"), Player->GetStamina()->GetCurrent(), 75.f);
	Player->GetStamina()->Spend(75);
	Player->StartHeavyCharge();
	TestFalse(TEXT("Cannot charge without stamina"), Player->bChargingHeavy);
	Player->Dodge();
	TestFalse(TEXT("Cannot dodge without stamina"), Player->bIsDodging);
	Player->GetStamina()->Update(10, false, false, false);
	Player->StartSprint();
	Player->GetCharacterMovement()->Velocity = FVector(720, 0, 0);
	Player->Tick(10);
	TestFalse(TEXT("Exhaustion clears sprint intent"), Player->bIsSprinting);
	TestEqual(TEXT("Exhaustion restores walk speed"), Player->GetCharacterMovement()->MaxWalkSpeed, Player->WalkSpeed);
	Player->GetStamina()->Update(10, false, false, false);
	TestFalse(TEXT("Recovery does not resume sprint"), Player->bIsSprinting);
	Player->GetCharacterMovement()->StopMovementImmediately();
	// Use the actual hitscan route with a target placed on the controller's view ray.
	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	Enemy->SetActorLocation(ViewLocation + ViewRotation.Vector() * 500.f);
	// The fixture does not tick skeletal physics; provide a deterministic hitscan surface.
	Enemy->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	AWeaponBase* Weapon = Fixture.World->SpawnActor<AWeaponBase>(ViewLocation, ViewRotation);
	Weapon->SetOwner(Player);
	Weapon->bDrawDebugTrace = false;
	const float Before = Enemy->HealthComponent->GetCurrentHealth();
	Weapon->Fire();
	TestTrue(TEXT("Ranged level scaling reaches target"), FMath::IsNearlyEqual(Enemy->HealthComponent->GetCurrentHealth(), Before - 22.f, 0.01f));
	P->InvestStat(ERPGStat::Ranged);
	Weapon->Fire();
	TestTrue(TEXT("Ranged investment changes actual shot damage"), FMath::IsNearlyEqual(Enemy->HealthComponent->GetCurrentHealth(), Before - 46.f, 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGSkillProgressionTest, "UnrealTPS.Skills.ProgressionAndMigration", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGSkillProgressionTest::RunTest(const FString& Parameters)
{
	RPGTests::FWorldFixture Fixture;
	URPGProgressionComponent* P = Fixture.World->SpawnActor<ARPGPlayerState>()->Progression;
	TestFalse(TEXT("No free skill at level one"), P->LearnOrUpgradeSkill(ERPGSkill::IceDash));
	P->GrantExperience(250);
	TestTrue(TEXT("Learn dash costs one point"), P->LearnOrUpgradeSkill(ERPGSkill::IceDash));
	TestEqual(TEXT("One point remains"), P->GetProfile().SkillPoints, 1);
	TestTrue(TEXT("Learn nova"), P->LearnOrUpgradeSkill(ERPGSkill::FrostNova));
	TestFalse(TEXT("Insufficient points reject upgrade"), P->LearnOrUpgradeSkill(ERPGSkill::IceDash));
	TestFalse(TEXT("Invalid skill rejected"), P->LearnOrUpgradeSkill(static_cast<ERPGSkill>(3)));
	TestTrue(TEXT("Spent skill points remain a valid profile"), P->GetGrowthData()->IsValidProfile(P->GetProfile()));
	P->GrantExperience(2000);
	P->LearnOrUpgradeSkill(ERPGSkill::IceDash);
	P->LearnOrUpgradeSkill(ERPGSkill::IceDash);
	const int32 Points = P->GetProfile().SkillPoints;
	TestFalse(TEXT("Rank capped at three"), P->LearnOrUpgradeSkill(ERPGSkill::IceDash));
	TestEqual(TEXT("Max rank request does not spend"), P->GetProfile().SkillPoints, Points);
	FRPGProfile Invalid = P->GetProfile();
	Invalid.SkillRanks[0] = 4;
	TestFalse(TEXT("Invalid saved rank rejected"), P->RestoreProfile(Invalid));
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	const FString Slot = TEXT("RPGTest_Skills_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	URPGSaveSubsystem* Save = NewObject<URPGSaveSubsystem>(GI);
	Save->SlotName = Slot;
	URPGProgressionComponent* Restored = Fixture.World->SpawnActor<ARPGPlayerState>()->Progression;
	Save->LoadInto(Restored);
	TestTrue(TEXT("Save learned skills"), Save->SaveProfile(P->GetProfile()));
	URPGSaveSubsystem* Reload = NewObject<URPGSaveSubsystem>(GI);
	Reload->SlotName = Slot;
	Reload->LoadInto(Restored);
	TestEqual(TEXT("Skill rank survives new save subsystem"), Restored->GetSkillRank(ERPGSkill::IceDash), 3);
	TestEqual(TEXT("Unspent points restored"), Restored->GetProfile().SkillPoints, Points);
	URPGSaveGame* Legacy = NewObject<URPGSaveGame>();
	Legacy->Version = 1;
	Legacy->Profile.Level = 3;
	Legacy->Profile.StatPoints = 6;
	Legacy->Profile.SkillPoints = 2;
	Legacy->Profile.Gold = 321;
	UGameplayStatics::SaveGameToSlot(Legacy, Slot, 0);
	URPGSaveSubsystem* Migration = NewObject<URPGSaveSubsystem>(GI);
	Migration->SlotName = Slot;
	Migration->LoadInto(Restored);
	TestEqual(TEXT("Legacy gold preserved"), Restored->GetProfile().Gold, int64(321));
	TestEqual(TEXT("Legacy points preserved"), Restored->GetProfile().SkillPoints, 2);
	TestEqual(TEXT("Legacy skills start unlearned"), Restored->GetSkillRank(ERPGSkill::IceDash), 0);
	const URPGSaveGame* Migrated = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
	TestTrue(TEXT("Migrated save is version three"), Migrated && Migrated->Version == 3);
	const URPGSaveGame* Backup = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot + TEXT("_v1_backup"), 0));
	TestTrue(TEXT("Version one backup remains readable"), Backup && Backup->Version == 1 && Backup->Profile.Gold == 321);
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	UGameplayStatics::DeleteGameInSlot(Slot + TEXT("_v1_backup"), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGSkillCombatTest, "UnrealTPS.Skills.CombatAndControl", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGSkillCombatTest::RunTest(const FString& Parameters)
{
	RPGTests::FWorldFixture Fixture;
	ARPGPlayerController* PC = Fixture.World->SpawnActor<ARPGPlayerController>();
	ATPSCharacter* Player = Fixture.World->SpawnActor<ATPSCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
	PC->Possess(Player);
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	URPGSkillComponent* Skills = Player->GetSkills();
	URPGProgressionComponent* P = Player->GetProgression();
	TestFalse(TEXT("Unlearned skill rejected"), Skills->TryActivateSlot(0));
	TestEqual(TEXT("Rejected cast has no cooldown"), Skills->GetCooldownRemaining(ERPGSkill::IceDash), 0.f);
	P->GrantExperience(250);
	P->LearnOrUpgradeSkill(ERPGSkill::IceDash);
	P->LearnOrUpgradeSkill(ERPGSkill::FrostNova);
	TestFalse(TEXT("Slot three stays empty"), Skills->TryActivateSlot(2));
	TestFalse(TEXT("Slot four stays empty"), Skills->TryActivateSlot(3));
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	TestFalse(TEXT("Airborne cast rejected"), Skills->TryActivateSlot(0));
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	AEnemyCharacter* Enemy = Fixture.Enemy(FVector(250, 0, 100));
	Enemy->HealthComponent->SetMaxHealth(500);
	const float StaminaBefore = Player->GetStamina()->GetCurrent();
	TestTrue(TEXT("Dash activates"), Skills->TryActivateSlot(0));
	TestFalse(TEXT("Cannot cast another skill during dash"), Skills->TryActivateSlot(1));
	Skills->UpdateSkill(0.3f);
	TestTrue(TEXT("Dash moves forward"), Player->GetActorLocation().X > 100);
	TestTrue(TEXT("Dash stops at enemy collision"), Player->GetActorLocation().X < 250);
	TestTrue(TEXT("Dash deals scaled damage"), FMath::IsNearlyEqual(Enemy->HealthComponent->GetCurrentHealth(), 500 - 29 * 1.5f));
	TestEqual(TEXT("Dash applies 30 percent slow"), Enemy->GetSlowMultiplier(), 0.7f);
	TestEqual(TEXT("Skill does not spend stamina"), Player->GetStamina()->GetCurrent(), StaminaBefore);
	TestFalse(TEXT("Cooldown rejects repeat cast"), Skills->TryActivateSlot(0));
	TestTrue(TEXT("Cooldown begins at six seconds"), FMath::IsNearlyEqual(Skills->GetCooldownRemaining(ERPGSkill::IceDash), 6.f));
	Player->SetActorLocation(FVector(0, 0, 100));
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	AEnemyCharacter* FarEnemy = Fixture.Enemy(FVector(450, 0, 100));
	FarEnemy->HealthComponent->SetMaxHealth(500);
	AEnemyCharacter* BehindWall = Fixture.Enemy(FVector(0, 250, 100));
	BehindWall->HealthComponent->SetMaxHealth(500);
	AActor* Wall = Fixture.World->SpawnActor<AActor>();
	UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(70, 10, 150));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->RegisterComponent();
	Wall->SetActorLocation(FVector(0, 125, 100));
	TestTrue(TEXT("Nova activates"), Skills->TryActivateSlot(1));
	Skills->UpdateSkill(0.2f);
	TestTrue(TEXT("Nova freezes nearby enemy"), Enemy->IsFrozen());
	TestTrue(TEXT("Nova applies damage once"), FMath::IsNearlyEqual(Enemy->HealthComponent->GetCurrentHealth(), 500 - 29 * 3.5f));
	Skills->UpdateSkill(0.25f);
	TestTrue(TEXT("Cast tail cannot hit twice"), FMath::IsNearlyEqual(Enemy->HealthComponent->GetCurrentHealth(), 500 - 29 * 3.5f));
	TestFalse(TEXT("Enemy outside radius not frozen"), FarEnemy->IsFrozen());
	TestFalse(TEXT("Wall blocks freeze"), BehindWall->IsFrozen());
	TestEqual(TEXT("Wall blocks damage"), BehindWall->HealthComponent->GetCurrentHealth(), 500.f);
	const float PlayerHealth = Player->GetHealthComponent()->GetCurrentHealth();
	Enemy->CombatComponent->PerformAttack(Enemy, Player);
	TestEqual(TEXT("Frozen enemy cannot attack"), Player->GetHealthComponent()->GetCurrentHealth(), PlayerHealth);
	Enemy->MoveDirectlyTo(FVector(500, 0, 100));
	TestTrue(TEXT("Frozen enemy cannot move"), Enemy->GetVelocity().IsNearlyZero());
	for (int32 I = 0; I < 11; ++I) Fixture.World->Tick(LEVELTICK_TimeOnly, 0.1f);
	Enemy->UpdateCrowdControl();
	TestFalse(TEXT("Freeze expires"), Enemy->IsFrozen());
	TestEqual(TEXT("Slow remains after freeze"), Enemy->GetSlowMultiplier(), 0.7f);
	for (int32 I = 0; I < 51; ++I) Fixture.World->Tick(LEVELTICK_TimeOnly, 0.1f);
	Enemy->UpdateCrowdControl();
	TestEqual(TEXT("Slow expires"), Enemy->GetSlowMultiplier(), 1.f);
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	TestTrue(TEXT("Dash available after cooldown"), Skills->TryActivateSlot(0));
	Player->GetHealthComponent()->Die();
	Skills->UpdateSkill(0.1f);
	TestFalse(TEXT("Death cancels cast"), Skills->IsCasting());
	TestTrue(TEXT("Death is not undone by cast cleanup"), Player->IsDead());
	Enemy->ApplyFreeze(1.f);
	Enemy->HealthComponent->Die(PC, Player);
	TestFalse(TEXT("Frozen death cannot retain freeze"), Enemy->IsFrozen());
	return true;
}
#endif
