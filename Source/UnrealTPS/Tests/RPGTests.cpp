#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGPlayerState.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../UI/RPGAtlasWidget.h"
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
	TestFalse(TEXT("Invalid skill rejected"), P->LearnOrUpgradeSkill(ERPGSkill::Count));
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
	auto Learned = Restored->GetProfile();
	static_cast<FRPGClassProgress&>(Learned) = P->GetProfileView();
	TestTrue(TEXT("Save learned skills"), Save->SaveProfile(Learned));
	URPGSaveSubsystem* Reload = NewObject<URPGSaveSubsystem>(GI);
	Reload->SlotName = Slot;
	Reload->LoadInto(Restored);
	TestEqual(TEXT("Skill rank survives new save subsystem"), Restored->GetSkillRank(ERPGSkill::IceDash), 3);
	TestEqual(TEXT("Unspent points restored"), Restored->GetProfile().SkillPoints, Points);
	URPGSaveGame* Legacy = NewObject<URPGSaveGame>();
	Legacy->Version = 5;
	Legacy->Profile = P->GetProfile();
	Legacy->Profile.Potions = 2;
	Legacy->Profile.HuntKills = 3;
	TestTrue(TEXT("Save v5 fixture"), UGameplayStatics::SaveGameToSlot(Legacy, Slot, 0));
	auto* V5 = NewObject<URPGSaveSubsystem>(GI);
	V5->SlotName = Slot;
	V5->LoadInto(Restored);
	TestEqual(TEXT("V5 potions retained"), Restored->GetProfile().Potions, 2);
	TestEqual(TEXT("V5 contract retained"), Restored->GetProfile().HuntKills, 3);
	TestEqual(TEXT("No legacy ember grant"), Restored->GetProfile().Embers, 0);
	TestEqual(TEXT("No legacy star grant"), Restored->GetProfile().StarCrystals, 0);
	TestTrue(TEXT("V5 backed up"), UGameplayStatics::DoesSaveGameExist(Slot+TEXT("_v5_backup"),0));
	UGameplayStatics::DeleteGameInSlot(Slot+TEXT("_v5_backup"),0);
	Legacy->Version = 4;
	Legacy->Profile = P->GetProfile();
	auto& Equipped = Legacy->Profile.Equipment.AddDefaulted_GetRef();
	Equipped.Id=FGuid::NewGuid();
	Equipped.bEquipped=true;
	Equipped.Enhancement=8;
	Equipped.Failures=4;
	UGameplayStatics::SaveGameToSlot(Legacy,Slot,0);
	auto* V4 = NewObject<URPGSaveSubsystem>(GI);
	V4->SlotName=Slot;
	V4->LoadInto(Restored);
	const auto& Upgraded=Restored->GetProfileView();
	TestTrue(TEXT("V4 equipment retained"), Upgraded.Equipment.Num()==1 && Upgraded.Equipment[0].Id==Equipped.Id
		&& Upgraded.Equipment[0].bEquipped && Upgraded.Equipment[0].Grade==ERPGGrade::Common && Upgraded.Equipment[0].Failures==4);
	TestEqual(TEXT("V4 stats unchanged"),Restored->GetEquipmentBonus(ERPGEquipmentSlot::Weapon),21.f);
	TestTrue(TEXT("V4 backed up"),UGameplayStatics::DoesSaveGameExist(Slot+TEXT("_v4_backup"),0));
	UGameplayStatics::DeleteGameInSlot(Slot+TEXT("_v4_backup"),0);
	Legacy->Version = 3;
	Legacy->Profile = P->GetProfile();
	Legacy->Profile.SkillRanks.SetNum(2);
	Legacy->Profile.Materials[0] = 17;
	UGameplayStatics::SaveGameToSlot(Legacy, Slot, 0);
	URPGSaveSubsystem* V3 = NewObject<URPGSaveSubsystem>(GI);
	V3->SlotName = Slot;
	V3->LoadInto(Restored);
	TestEqual(TEXT("V3 ranks expand"), Restored->GetProfile().SkillRanks.Num(), 4);
	TestEqual(TEXT("Old dash rank retained"), Restored->GetSkillRank(ERPGSkill::IceDash), 3);
	TestEqual(TEXT("Old nova rank retained"), Restored->GetSkillRank(ERPGSkill::FrostNova), 1);
	TestEqual(TEXT("No free winter on upgrade"), Restored->GetSkillRank(ERPGSkill::EternalWinter), 0);
	TestEqual(TEXT("Materials retained"), Restored->GetProfile().Materials[0], 17);
	TestEqual(TEXT("Points retained"), Restored->GetProfile().SkillPoints, Points);
	const FString V3Slot = Slot + TEXT("_v3_backup");
	const auto* Original = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(V3Slot,0));
	TestTrue(TEXT("Two-slot backup"), Original && Original->Version==3 && Original->Profile.SkillRanks.Num()==2);
	UGameplayStatics::DeleteGameInSlot(V3Slot,0);
	Legacy->Profile = FRPGProfile();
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
	TestTrue(TEXT("Migrated save is current"), Migrated && Migrated->Version == URPGSaveGame::CurrentVersion);
	const URPGSaveGame* Backup = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot + TEXT("_v1_backup"), 0));
	TestTrue(TEXT("Version one backup remains readable"), Backup && Backup->Version == 1 && Backup->Profile.Gold == 321);
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	UGameplayStatics::DeleteGameInSlot(Slot + TEXT("_v1_backup"), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStorageMigrationTest,"UnrealTPS.Menu.StorageMigration", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStorageMigrationTest::RunTest(const FString&)
{
	RPGTests::FWorldFixture Fixture;
	const FString Slot = TEXT("RPGTest_StorageMigration_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	auto Open = [&]()
	{
		auto* Save = NewObject<URPGSaveSubsystem>(Fixture.World->GetGameInstance());
		Save->SlotName = Slot;
		return Save;
	};
	TArray<uint8> Original, Backup;
	FString FixtureName;
	if (FParse::Value(FCommandLine::Get(),TEXT("RPGTestV13Fixture="),FixtureName))
	{
		if (!FixtureName.StartsWith(TEXT("RPGTest_")) || FPaths::GetCleanFilename(FixtureName)!=FixtureName ||
			!UGameplayStatics::LoadDataFromSlot(Original,FixtureName,0)) return false;
	}
	else
	{
		auto* Old = NewObject<URPGSaveGame>();
		Old->Version = 13;
		Old->Profile = FRPGProfile::NewGame();
		Old->Profile.OpenedTreasures = {TEXT("Canyon.Cairn"),TEXT("Secret.Ash")};
		Old->Profile.Equipment.AddDefaulted_GetRef().Id = FGuid::NewGuid();
		Old->Profile.OtherCharacters[0].Equipment.AddDefaulted_GetRef().Id = FGuid::NewGuid();
		if (!UGameplayStatics::SaveGameToMemory(Old,Original)) return false;
	}
	const auto* Legacy = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromMemory(Original));
	if (!TestTrue(TEXT("v13 source"),Legacy && Legacy->Version==13 && UGameplayStatics::SaveDataToSlot(Original,Slot,0))) return false;
	auto* Store = Open();
	auto Profile = Store->MenuProfile();
	const FString BackupName = Slot + TEXT("_v13_backup");
	TestTrue(TEXT("Byte exact v13 backup"),UGameplayStatics::LoadDataFromSlot(Backup,BackupName,0) && Backup==Original);
	TestTrue(TEXT("Migration keeps every character and account field"),!Store->IsWriteBlocked() && Profile.SharedStorage.IsEmpty() &&
		Profile.StorageRevision==0 && FRPGProfile::StaticStruct()->CompareScriptStruct(&Profile,&Legacy->Profile,0));
	auto* Disk = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
	if (!TestTrue(TEXT("New version written"),Disk && Disk->Version==URPGSaveGame::CurrentVersion)) return false;
	auto* Rules = GetDefault<URPGGrowthData>();
	auto& Item = Profile.SharedStorage.AddDefaulted_GetRef();
	Item.Id = FGuid::NewGuid();
	TestTrue(TEXT("Valid stored gear"),Rules->IsValidProfile(Profile));
	Item.bEquipped = true;
	TestFalse(TEXT("Equipped in storage"),Rules->IsValidProfile(Profile));
	Item.bEquipped = false;
	Item.Enhancement = 11;
	TestFalse(TEXT("Broken enhancement"),Rules->IsValidProfile(Profile));
	Item.Enhancement = 0;
	Profile.Equipment.Add(Item);
	TestFalse(TEXT("Duplicate in current bag"),Rules->IsValidProfile(Profile));
	Profile.Equipment.Pop();
	Profile.OtherCharacters[0].Equipment.Add(Item);
	TestFalse(TEXT("Duplicate in inactive bag"),Rules->IsValidProfile(Profile));
	Disk->Profile = Profile;
	UGameplayStatics::SaveGameToSlot(Disk,Slot,0);
	auto* Blocked = Open();
	Blocked->MenuProfile();
	TestTrue(TEXT("Corrupted storage cannot overwrite original"),Blocked->IsWriteBlocked() && !Blocked->SaveProfile(Store->MenuProfile()));
	UGameplayStatics::DeleteGameInSlot(Slot,0);
	UGameplayStatics::DeleteGameInSlot(BackupName,0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSlotMigrationTest,"UnrealTPS.Menu.CharacterSlots", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSlotMigrationTest::RunTest(const FString&)
{
	RPGTests::FWorldFixture Fixture;
	auto* GI = Fixture.World->GetGameInstance();
	const FString Slot = TEXT("RPGTest_Slots_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
	auto Open = [&]()
	{
		auto* Store = NewObject<URPGSaveSubsystem>(GI);
		Store->SlotName = Slot;
		return Store;
	};
	TArray<uint8> Source, Backup;
	FString FixtureName;
	if (FParse::Value(FCommandLine::Get(), TEXT("RPGTestV12Fixture="),FixtureName))
	{
		if (!FixtureName.StartsWith(TEXT("RPGTest_")) || FPaths::GetCleanFilename(FixtureName)!=FixtureName ||
			!UGameplayStatics::LoadDataFromSlot(Source, FixtureName, 0)) return false;
	}
	else
	{
		auto* Old = NewObject<URPGSaveGame>();
		Old->Version = 12;
		auto& P = Old->Profile;
		P.bArcher = true;
		P.Level = 2;
		P.Investments[2] = 3;
		P.SkillRanks[0] = 1;
		P.Experience = 29;
		P.LastTown = 2;
		P.InactiveClass.Experience = 61;
		P.InactiveClass.LastTown = 1;
		P.Gold = 760;
		P.Potions = 3;
		P.Materials = {7,14,2};
		P.TownsVisited = 7;
		P.OpenedTreasures.Add(TEXT("Canyon.Cairn"));
		P.bTrailAccepted = true;
		P.CanyonKills = 2;
		auto& Bow = P.Equipment.AddDefaulted_GetRef();
		Bow.Id = FGuid::NewGuid();
		Bow.bEquipped = true;
		Bow.Enhancement = 6;
		Bow.Failures = 4;
		Bow.Grade = ERPGGrade::Epic;
		Bow.Secondary = ERPGEquipmentSlot::Armor;
		Bow.Special = ERPGSpecialOption::StarReflux;
		P.InactiveClass.Equipment.AddDefaulted_GetRef().Id = FGuid::NewGuid();
		if (!UGameplayStatics::SaveGameToMemory(Old, Source)) return false;
	}
	auto* Legacy = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromMemory(Source));
	if (!TestTrue(TEXT("Valid v12 fixture"), Legacy && Legacy->Version==12)) return false;
	if (!UGameplayStatics::SaveDataToSlot(Source,Slot,0)) return false;
	auto* Store = Open();
	const auto First = Store->MenuProfile();
	const auto& Old = Legacy->Profile;
	const FString BackupSlot = Slot + TEXT("_v12_backup");
	TestTrue(TEXT("Exact backup before migration"),UGameplayStatics::LoadDataFromSlot(Backup,BackupSlot,0) && Source==Backup);
	if (!TestTrue(TEXT("Two valid records"),!Store->IsWriteBlocked() && First.OtherCharacters.Num()==1)) return false;
	const auto ActiveId = First.CharacterId;
	const auto OtherId = First.OtherCharacters[0].CharacterId;
	TestTrue(TEXT("Unique character IDs"), ActiveId.IsValid() && OtherId.IsValid() && ActiveId!=OtherId);
	auto SameProgress = [](const FRPGClassProgress& A,const FRPGClassProgress& B)
	{
		return FRPGClassProgress::StaticStruct()->CompareScriptStruct(&A,&B,0);
	};
	TestTrue(TEXT("Keep selection and inventories"), First.bArcher==Old.bArcher &&
		SameProgress(First,Old) && SameProgress(First.OtherCharacters[0], Old.InactiveClass));
	TestFalse(TEXT("Reject empty ID"),Store->ConfirmCharacter(FGuid()));
	TestFalse(TEXT("Reject unknown ID"),Store->ConfirmCharacter(FGuid::NewGuid()));
	TestTrue(TEXT("Ignore invalid selections"),Store->MenuProfile().CharacterId==ActiveId);
	TestTrue(TEXT("Enter second slot"),Store->ConfirmCharacter(OtherId));
	TestFalse(TEXT("A stale player cannot overwrite the selection"),Store->SaveProfile(First));
	auto Updated = Store->MenuProfile();
	Updated.Gold += 31;
	Updated.Materials[0] += 1;
	Updated.Equipment.AddDefaulted_GetRef().Id = FGuid::NewGuid();
	TestTrue(TEXT("Save changed inventory and account"),Store->SaveProfile(Updated));
	TestTrue(TEXT("Restore original slot"),Store->ConfirmCharacter(ActiveId));
	auto* Session = Open();
	const auto& Reload = Session->MenuProfile();
	TestTrue(TEXT("Stable IDs through save and reload"),Reload.CharacterId==ActiveId &&
		SameProgress(Reload,Old) && Reload.FindCharacter(OtherId) && SameProgress(*Reload.FindCharacter(OtherId),Updated));
	TestTrue(TEXT("Account changes survive both selections"),Reload.Gold==Old.Gold+31 && Reload.Potions==Old.Potions &&
		Reload.Materials==Updated.Materials && Reload.TownsVisited==Old.TownsVisited &&
		Reload.OpenedTreasures==Old.OpenedTreasures && Reload.CanyonKills==Old.CanyonKills && Reload.bTrailAccepted==Old.bTrailAccepted);
	auto* Disk = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
	if (!TestTrue(TEXT("Current roster version saved"),Disk && Disk->Version==URPGSaveGame::CurrentVersion &&
		Disk->Profile.OtherCharacters.Num()==1)) return false;
	Disk->Profile.OtherCharacters[0].CharacterId = ActiveId;
	TestFalse(TEXT("Reject duplicated IDs on save"),Session->SaveProfile(Disk->Profile));
	UGameplayStatics::SaveGameToSlot(Disk,Slot,0);
	auto* Invalid = Open();
	Invalid->MenuProfile();
	TestTrue(TEXT("No write on corrupted roster"), Invalid->IsWriteBlocked() && !Invalid->ConfirmCharacter(ActiveId));
	TestTrue(TEXT("Original backup remains unchanged"),UGameplayStatics::LoadDataFromSlot(Backup,BackupSlot,0) && Source==Backup);
	UGameplayStatics::DeleteGameInSlot(Slot,0);
	UGameplayStatics::DeleteGameInSlot(BackupSlot,0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuSaveTest,"UnrealTPS.Menu.SaveAndSelection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMenuSaveTest::RunTest(const FString&)
{
	RPGTests::FWorldFixture Fixture;
	auto* GI = Fixture.World->GetGameInstance();
	const FString Slot = TEXT("RPGTest_Menu_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
	auto* Legacy = NewObject<URPGSaveGame>();
	Legacy->Version = 11;
	auto& Old = Legacy->Profile;
	Old.TownsVisited = 7;
	Old.Gold = 152;
	Old.Level = 2;
	Old.StatPoints = 3;
	Old.SkillPoints = 1;
	Old.InactiveClass.Experience = 37;
	TestTrue(TEXT("Write v11"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
	auto* Store = NewObject<URPGSaveSubsystem>(GI);
	Store->SlotName = Slot;
	auto Copy = Store->MenuProfile();
	TestTrue(TEXT("Default to Windwood, keep both characters"), Copy.LastTown==0 && Copy.OtherCharacters[0].LastTown==0 &&
		Copy.Level==2 && Copy.OtherCharacters[0].Experience==37 && Copy.Gold==152);
	TestTrue(TEXT("Back up v11"),UGameplayStatics::DoesSaveGameExist(Slot+TEXT("_v11_backup"),0));
	Copy.LastTown = 1;
	Copy.OtherCharacters[0].LastTown = 2;
	TestTrue(TEXT("Save distinct towns"),Store->SaveProfile(Copy));
	Store->SlotName.Empty();
	TestFalse(TEXT("Confirm rejected on write failure"),Store->ConfirmCharacter(Copy.OtherCharacters[0].CharacterId));
	TestFalse(TEXT("Failed selection not published"),Store->MenuProfile().bArcher);
	Store->SlotName = Slot;
	TestTrue(TEXT("Confirm archer"),Store->ConfirmCharacter(Copy.OtherCharacters[0].CharacterId));
	TestTrue(TEXT("Repeated confirmation is idempotent"),Store->ConfirmCharacter(Copy.OtherCharacters[0].CharacterId));
	auto* NewSession = NewObject<URPGSaveSubsystem>(GI);
	NewSession->SlotName = Slot;
	const auto& Reload = NewSession->MenuProfile();
	TestTrue(TEXT("Fresh session restores archer and both towns"),Reload.bArcher && Reload.LastTown==2 &&
		Reload.Experience==37 && Reload.OtherCharacters[0].LastTown==1 && Reload.OtherCharacters[0].Level==2);
	UGameplayStatics::DeleteGameInSlot(Slot,0);
	UGameplayStatics::DeleteGameInSlot(Slot+TEXT("_v11_backup"),0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClassSaveTest, "UnrealTPS.Archer.SplitSave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FClassSaveTest::RunTest(const FString&)
{
	RPGTests::FWorldFixture Fixture;
	auto* GI = Fixture.World->GetGameInstance();
	auto* Growth = Fixture.World->SpawnActor<ARPGPlayerState>()->Progression.Get();
	const FString Slot = TEXT("RPGTest_Classes_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	auto* Legacy = NewObject<URPGSaveGame>();
	Legacy->Version = 10;
	auto& Old = Legacy->Profile;
	Old.bArcher = true;
	Old.Level = 2;
	Old.Experience = 18;
	Old.SkillRanks[0] = 1;
	Old.Investments[1] = 3;
	Old.Gold = 77;
	Old.TownsVisited = 7;
	Old.OpenedTreasures.Add(TEXT("Canyon.Cairn"));
	auto& Item = Old.Equipment.AddDefaulted_GetRef();
	Item.Id = FGuid::NewGuid();
	Item.Enhancement = 5;
	Item.bEquipped = true;
	TestTrue(TEXT("Write shared legacy save"), UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
	auto Load = [&]()
	{
		auto* Store = NewObject<URPGSaveSubsystem>(GI);
		Store->SlotName = Slot;
		Store->LoadInto(Growth);
		TestTrue(TEXT("Valid save"), Store->GetLastError().IsEmpty());
		return Store;
	};
	auto* Store = Load();
	const auto& P = Growth->GetProfileView();
	TestTrue(TEXT("Original backed up"), UGameplayStatics::DoesSaveGameExist(Slot+TEXT("_v10_backup"),0));
	TestTrue(TEXT("Sparrow still selected at level one"), P.bArcher && P.Level==1 && !P.Experience && P.Equipment.IsEmpty()
		&& !Growth->GetSkillRank(ERPGSkill::MultiShot) && !P.SkillPoints && P.Gold==77 && P.TownsVisited==7 && P.OpenedTreasures==Old.OpenedTreasures);
	auto Next = P;
	Next.Level = 2;
	Next.StatPoints = 3;
	Next.SkillRanks[3] = 1;
	Next.Equipment.Add(Item);
	TestFalse(TEXT("Reject identical equipment ids across classes"), Growth->RestoreProfile(Next));
	Next.Equipment[0].Id = FGuid::NewGuid();
	Next.OtherCharacters[0].SkillPoints = 2;
	TestFalse(TEXT("Validate inactive points"), Growth->RestoreProfile(Next));
	Next.OtherCharacters[0].SkillPoints = 0;
	TestTrue(TEXT("Both classes saved"), Store->SaveProfile(Next));
	TestTrue(TEXT("Select sword by ID"), Store->ConfirmCharacter(Next.OtherCharacters[0].CharacterId));
	Load();
	TestTrue(TEXT("Legacy build remains on sword"), !P.bArcher && P.Level==2 && P.Experience==18 && P.Investments[1]==3 &&
		Growth->GetSkillRank(ERPGSkill::IceDash)==1 && !Growth->GetSkillRank(ERPGSkill::MultiShot) && P.Equipment.Num()==1 &&
		P.Equipment[0].Id==Item.Id && P.Equipment[0].Enhancement==5 && P.Equipment[0].bEquipped);
	TestTrue(TEXT("Inactive archer retained"), P.OtherCharacters[0].Level==2 && P.OtherCharacters[0].SkillRanks[3]==1 &&
		P.OtherCharacters[0].Equipment.Num()==1 && P.OtherCharacters[0].Equipment[0].Id==Next.Equipment[0].Id);
	UGameplayStatics::DeleteGameInSlot(Slot,0);
	UGameplayStatics::DeleteGameInSlot(Slot+TEXT("_v10_backup"),0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAtlasSaveTest,"UnrealTPS.Exploration.SaveAndMap",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAtlasSaveTest::RunTest(const FString&)
{
	RPGTests::FWorldFixture Fixture;
	auto* GI=Fixture.World->GetGameInstance();
	auto* P=Fixture.World->SpawnActor<ARPGPlayerState>()->Progression.Get();
	auto* Legacy=NewObject<URPGSaveGame>();
	const FString Slot=TEXT("RPGTest_Atlas_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
	Legacy->Version=8;
	Legacy->Profile.Embers=3;
	Legacy->Profile.Gold=71;
	Legacy->Profile.Orders=3;
	Legacy->Profile.OrdersReady=2;
	TestTrue(TEXT("Write v8"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
	auto* Store=NewObject<URPGSaveSubsystem>(GI);
	Store->SlotName=Slot;
	Store->LoadInto(P);
	const auto& View=P->GetProfileView();
	TestTrue(TEXT("Only proven visits recovered"),View.TownsVisited==3 && View.Gold==71 &&
		View.OrdersReady==2 && View.OpenedTreasures.IsEmpty());
	TestTrue(TEXT("Source backed up"),UGameplayStatics::DoesSaveGameExist(Slot+TEXT("_v8_backup"),0));
	auto Profile=P->GetProfile();
	Profile.TownsVisited=7;
	Profile.OpenedTreasures.Add(TEXT("Canyon.Cairn"));
	Legacy->Version=9;
	Legacy->Profile=Profile;
	TestTrue(TEXT("Write v9"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
	auto* Upgrade=NewObject<URPGSaveSubsystem>(GI);
	Upgrade->SlotName=Slot;
	Upgrade->LoadInto(P);
	TestTrue(TEXT("v9 keeps discoveries and sword class"),!View.bArcher && View.OpenedTreasures==Profile.OpenedTreasures
		&& View.TownsVisited==7 && View.Gold==71 && UGameplayStatics::DoesSaveGameExist(Slot+TEXT("_v9_backup"),0));
	Profile = View;
	TestTrue(TEXT("Save discovery"),Upgrade->ConfirmCharacter(Profile.OtherCharacters[0].CharacterId));
	auto* Reload=NewObject<URPGSaveSubsystem>(GI);
	Reload->SlotName=Slot;
	Reload->LoadInto(P);
	TestTrue(TEXT("Restore class and discoveries"),View.bArcher && View.TownsVisited==7 && View.OpenedTreasures==Profile.OpenedTreasures);
	Profile.OpenedTreasures.Add(TEXT("Canyon.Cairn"));
	TestFalse(TEXT("Reject duplicate keys"),P->RestoreProfile(Profile));
	Profile.OpenedTreasures.Reset();
	Profile.TownsVisited=9;
	TestFalse(TEXT("Reject invalid town"),P->RestoreProfile(Profile));
	UGameplayStatics::DeleteGameInSlot(Slot,0);
	UGameplayStatics::DeleteGameInSlot(Slot+TEXT("_v8_backup"),0);
	UGameplayStatics::DeleteGameInSlot(Slot+TEXT("_v9_backup"),0);
	for (FVector2D Size : {FVector2D(960,540),FVector2D(1280,1024),FVector2D(2560,1080)})
	{
		const double Scale=FMath::Min(Size.X/1280.,Size.Y/720.);
		for (int32 I=0;I<3;++I)
			TestEqual(TEXT("Atlas destination"),URPGAtlasWidget::TownAt(Size*.5+FVector2D(371*(I-1),-214)*Scale,Size),I);
		TestEqual(TEXT("Outside cards"),URPGAtlasWidget::TownAt(Size*.5,Size),INDEX_NONE);
		TestEqual(TEXT("Gap"),URPGAtlasWidget::TownAt(Size*.5+FVector2D(-186,-214)*Scale,Size),INDEX_NONE);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierRules, "UnrealTPS.Quests.FrontierSave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrontierRules::RunTest(const FString&)
{
	RPGTests::FWorldFixture Fixture;
	auto* GI=Fixture.World->GetGameInstance();
	auto* P=Fixture.World->SpawnActor<ARPGPlayerState>()->Progression.Get();
	auto* Legacy=NewObject<URPGSaveGame>();
	const FString Slot=TEXT("RPGTest_Trail_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
	P->AddLoot(ERPGEquipmentSlot::Armor,ERPGGrade::Epic,false,TEXT(""),ERPGSpecialOption::StarReflux);
	Legacy->Profile=P->GetProfile();
	Legacy->Profile.HuntKills=4;
	Legacy->Profile.Gold=210;
	Legacy->Version=7;
	TestTrue(TEXT("Write v7"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
	auto* Store=NewObject<URPGSaveSubsystem>(GI);
	Store->SlotName=Slot;
	Store->LoadInto(P);
	const auto& View=P->GetProfileView();
	TestTrue(TEXT("Keep legacy quests and specials"),View.HuntKills==4 && View.Gold==210 && View.Equipment.Num()==1 &&
		View.Equipment[0].Special==ERPGSpecialOption::StarReflux && !View.bTrailAccepted && !View.Orders);
	TestTrue(TEXT("Backup before migration"),UGameplayStatics::DoesSaveGameExist(Slot+TEXT("_v7_backup"),0));
	P->CreditExpedition(ERPGExpedition::StarSanctum);
	TestFalse(TEXT("Unaccepted clear gives no credit"),View.OrdersReady || View.TrailClears);
	auto Progress=P->GetProfile();
	Progress.bTrailAccepted=true;
	Progress.GroveKills=2;
	Progress.Orders=4;
	TestTrue(TEXT("Accept valid progress"),P->RestoreProfile(Progress));
	P->CreditExpedition(ERPGExpedition::EmberMine);
	TestTrue(TEXT("Other order unaffected"),View.TrailClears==2 && !View.OrdersReady);
	P->CreditExpedition(ERPGExpedition::MoonVault);
	P->CreditExpedition(ERPGExpedition::MoonVault);
	TestTrue(TEXT("Only one credit"),View.TrailClears==6 && View.OrdersReady==4);
	TestTrue(TEXT("Save active orders"),Store->SaveProfile(View));
	auto* Reload=NewObject<URPGSaveSubsystem>(GI);
	Reload->SlotName=Slot;
	P->RestoreProfile(FRPGProfile::NewGame());
	Reload->LoadInto(P);
	TestTrue(TEXT("Resume across sessions"),View.TrailClears==6 && View.OrdersReady==4 && View.GroveKills==2);
	Progress=P->GetProfile();
	Progress.bTrailRewarded=true;
	TestFalse(TEXT("Reject premature reward"),P->RestoreProfile(Progress));
	Progress.bTrailRewarded=false;
	Progress.Orders=0;
	TestFalse(TEXT("Reject orphaned order"),P->RestoreProfile(Progress));
	Progress.OrdersReady=0;
	Progress.CanyonKills=4;
	TestFalse(TEXT("Reject impossible kills"),P->RestoreProfile(Progress));
	UGameplayStatics::DeleteGameInSlot(Slot,0);
	UGameplayStatics::DeleteGameInSlot(Slot+TEXT("_v7_backup"),0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGSpecialTest, "UnrealTPS.Equipment.Special", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGSpecialTest::RunTest(const FString&)
{
	RPGTests::FWorldFixture Fixture;
	auto* PC = Fixture.World->SpawnActor<ARPGPlayerController>();
	auto* Hero = Fixture.World->SpawnActor<ATPSCharacter>(FVector(0,0,100), FRotator::ZeroRotator);
	PC->Possess(Hero);
	auto* P = Hero->GetProgression();
	auto* Skills = Hero->GetSkills();
	using Option = ERPGSpecialOption;
	P->AddLoot(ERPGEquipmentSlot::Weapon, ERPGGrade::Rare, false, TEXT(""), Option::EmberBurst);
	P->AddLoot(ERPGEquipmentSlot::Armor, ERPGGrade::Epic, false, TEXT(""), Option::EmberBurst);
	P->AddLoot(ERPGEquipmentSlot::Boots, ERPGGrade::Epic, false, TEXT(""), Option::StarReflux);
	auto& Gear = P->Profile.Equipment;
	TestFalse(TEXT("Bag grants no power"), P->HasSpecial(Option::EmberBurst) || P->HasSpecial(Option::StarReflux));
	for (auto& Item : Gear) Item.bEquipped = true;
	TestTrue(TEXT("Both options active"), P->HasSpecial(Option::EmberBurst) && P->HasSpecial(Option::StarReflux));
	const float SwordPower = P->AttackPower(), BaseRanged = P->GetStat(ERPGStat::Ranged);
	const float WeaponPower = P->GetEquipmentBonus(ERPGEquipmentSlot::Weapon);
	P->Profile.bArcher = true;
	TestEqual(TEXT("Archer uses ranged and equipment once"), P->AttackPower(), BaseRanged + WeaponPower);
	TestTrue(TEXT("Weapon bonus transferred"), FMath::IsNearlyEqual(P->GetStat(ERPGStat::Melee) + WeaponPower, SwordPower));
	P->Profile.bArcher = false;
	auto Bad = P->GetProfile();
	Bad.Equipment[0].Special = Option::StarReflux;
	TestFalse(TEXT("Rare star gear rejected"), P->GetGrowthData()->IsValidProfile(Bad));
	Bad.Equipment[0].Special = Option(255);
	TestFalse(TEXT("Invalid power rejected"), P->GetGrowthData()->IsValidProfile(Bad));

	auto* GI = Fixture.World->GetGameInstance();
	const FString Slot = TEXT("RPGTest_Options_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	auto* Legacy = NewObject<URPGSaveGame>();
	Legacy->Version = 6;
	Legacy->Profile = P->GetProfile();
	for (auto& Item : Legacy->Profile.Equipment) Item.Special = Option::None;
	TestTrue(TEXT("Write v6"), UGameplayStatics::SaveGameToSlot(Legacy, Slot, 0));
	auto* Saved = NewObject<URPGSaveSubsystem>(GI);
	Saved->SlotName = Slot;
	auto* Other = Fixture.World->SpawnActor<ARPGPlayerState>()->Progression.Get();
	Saved->LoadInto(Other);
	const auto& Old = Other->GetProfileView().Equipment;
	TestTrue(TEXT("Preserve legacy gear without assigning a dungeon"), Old.Num()==3 && Old[0].Id==Gear[0].Id
		&& Old[0].Grade==Gear[0].Grade && Old[0].Secondary==Gear[0].Secondary && Old[0].bEquipped && Old[0].Special==Option::None);
	TestTrue(TEXT("v6 backup"), UGameplayStatics::DoesSaveGameExist(Slot+TEXT("_v6_backup"),0));
	auto WithOptions = Other->GetProfile();
	WithOptions.Equipment = Gear;
	TestTrue(TEXT("Save options"), Saved->SaveProfile(WithOptions));
	auto* Reload = NewObject<URPGSaveSubsystem>(GI);
	Reload->SlotName = Slot;
	Reload->LoadInto(Other);
	TestTrue(TEXT("Restore both powers"), Other->HasSpecial(Option::EmberBurst) && Other->HasSpecial(Option::StarReflux));
	UGameplayStatics::DeleteGameInSlot(Slot,0);
	UGameplayStatics::DeleteGameInSlot(Slot+TEXT("_v6_backup"),0);

	auto* First = Fixture.Enemy(FVector(141, -52, 100));
	auto* Second = Fixture.Enemy(FVector(141, 52, 100));
	auto* Nearby = Fixture.Enemy(FVector(295, 0, 100));
	auto* Far = Fixture.Enemy(FVector(510, 0, 100));
	auto* Blocked = Fixture.Enemy(FVector(124, 215, 100));
	for (auto* Mob : {First, Second, Nearby, Far, Blocked}) Mob->HealthComponent->SetMaxHealth(1000);
	auto* Wall = Fixture.World->SpawnActor<AActor>();
	auto* Box = NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(100, 8, 120));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->RegisterComponent();
	Wall->SetActorLocation(FVector(124, 130, 100));
	const float Attack = P->GetStat(ERPGStat::Melee);
	auto Swing = [&](bool Heavy)
	{
		Hero->bHeavyAttack = Heavy;
		Hero->bCheckedEmber = false;
		Hero->HitActors.Reset();
		Hero->TraceMeleeHit();
		Hero->TraceMeleeHit();
	};
	Swing(false);
	TestEqual(TEXT("No light proc"), Nearby->HealthComponent->GetCurrentHealth(), 1000.f);
	const float Before = First->HealthComponent->GetCurrentHealth();
	Swing(true);
	for (auto* Mob : {First, Second})
		TestTrue(TEXT("Heavy cleave + one burst per victim"), FMath::IsNearlyEqual(Mob->HealthComponent->GetCurrentHealth(), Before-4.4f*Attack, .01f));
	TestEqual(TEXT("One splash despite two items and two direct hits"), Nearby->HealthComponent->GetCurrentHealth(), 1000.f-Attack);
	TestEqual(TEXT("Obstruction"), Blocked->HealthComponent->GetCurrentHealth(), 1000.f);
	TestEqual(TEXT("Range"), Far->HealthComponent->GetCurrentHealth(), 1000.f);
	Gear[0].bEquipped = Gear[1].bEquipped = false;
	TestFalse(TEXT("Removing last source"), P->HasSpecial(Option::EmberBurst));
	Gear[0].bEquipped = Gear[1].bEquipped = true;
	Swing(true);
	TestEqual(TEXT("Swap preserves burst timer"), Nearby->HealthComponent->GetCurrentHealth(), 1000.f-Attack);
	TestTrue(TEXT("Five second timer"), FMath::IsNearlyEqual(Hero->EmberReady-Fixture.World->GetTimeSeconds(),5.0));

	const double Now = Fixture.World->GetTimeSeconds();
	Hero->bIsDodging = true;
	Hero->PerfectWindowEnd = Now+.1;
	Hero->TryPerfectDodge();
	TestEqual(TEXT("No active cooldown consumes no timer"), Hero->RefluxReady, 0.0);
	Skills->CooldownEnds = {Now+6, Now+.5, Now+12, Now+30};
	Hero->TryPerfectDodge();
	TestEqual(TEXT("Same dodge cannot be consumed twice"), Skills->CooldownEnds[0], Now+6);
	Hero->PerfectWindowEnd = Now+.1;
	Hero->TryPerfectDodge();
	TestTrue(TEXT("Reduce all four and clamp at ready"), Skills->CooldownEnds == TArray<double>{Now+4.5, Now, Now+10.5, Now+28.5});
	TestEqual(TEXT("Four second timer"), Hero->RefluxReady, Now+4);
	Hero->PerfectWindowEnd = Now+.1;
	Hero->TryPerfectDodge();
	TestEqual(TEXT("Separate dodge within lockout"), Skills->CooldownEnds[0], Now+4.5);
	Hero->EndPerfectDodge();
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
	TestFalse(TEXT("Unlearned barrier rejected"), Skills->TryActivateSlot(2));
	TestFalse(TEXT("Unlearned winter rejected"), Skills->TryActivateSlot(3));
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
	Player->Dodge();
	TestEqual(TEXT("Perfect dodge avoids damage"), Player->GetHealthComponent()->TakeDamage(10,nullptr,Enemy),0.f);
	TestTrue(TEXT("Timed evasion cue"),Player->ShowPerfectDodge());
	TestTrue(TEXT("Slow motion"),FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(Player),.4f));
	Player->EndDodge();
	Player->EndPerfectDodge();
	TestEqual(TEXT("Normal speed restored"),UGameplayStatics::GetGlobalTimeDilation(Player),1.f);
	TestTrue(TEXT("Dash available after cooldown"), Skills->TryActivateSlot(0));
	Player->GetHealthComponent()->Die();
	Skills->UpdateSkill(0.1f);
	TestFalse(TEXT("Death cancels cast"), Skills->IsCasting());
	TestTrue(TEXT("Death is not undone by cast cleanup"), Player->IsDead());
	Enemy->ApplyFreeze(1.f);
	Enemy->HealthComponent->Die(PC, Player);
	TestFalse(TEXT("Frozen death cannot retain freeze"), Enemy->IsFrozen());
	TestFalse(TEXT("No lingering winter on death"), Skills->IsWinterActive());
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGIceFieldTest, "UnrealTPS.Skills.IceField", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGIceFieldTest::RunTest(const FString&)
{
	RPGTests::FWorldFixture Fixture;
	auto* PC = Fixture.World->SpawnActor<ARPGPlayerController>();
	auto* Player = Fixture.World->SpawnActor<ATPSCharacter>(FVector(0,0,100), FRotator::ZeroRotator);
	PC->Possess(Player);
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	auto* Skills = Player->GetSkills();
	auto* Growth = Player->GetProgression();
	auto* HP = Player->GetHealthComponent();
	Growth->GrantExperience(250);
	TestTrue(TEXT("Learn barrier"),Growth->LearnOrUpgradeSkill(ERPGSkill::IceBarrier));
	TestTrue(TEXT("Learn winter"),Growth->LearnOrUpgradeSkill(ERPGSkill::EternalWinter));
	TestEqual(TEXT("Both points spent"),Growth->GetProfile().SkillPoints,0);
	auto* Target = Fixture.Enemy(FVector(300,0,100));
	Target->HealthComponent->SetMaxHealth(1000);
	auto* Outside = Fixture.Enemy(FVector(0,710,100));
	TestTrue(TEXT("Barrier input"), Skills->TryActivateSlot(2));
	Skills->UpdateSkill(.45f);
	TestEqual(TEXT("Barrier slows nearby units"), Target->GetSlowMultiplier(),.7f);
	TestEqual(TEXT("Barrier is non-damaging"),Target->HealthComponent->GetCurrentHealth(),1000.f);
	const float Shield = HP->GetMaxHealth()*.3f;
	TestTrue(TEXT("Shield scales with max health"),FMath::IsNearlyEqual(Skills->GetShield(),Shield));
	TestFalse(TEXT("Barrier cannot refresh during cooldown"),Skills->TryActivateSlot(2));
	TestEqual(TEXT("Full absorption"),HP->TakeDamage(10),0.f);
	TestTrue(TEXT("Only overflow reaches HP"),FMath::IsNearlyEqual(HP->TakeDamage(Shield),10.f,.001f));
	TestEqual(TEXT("Shield depleted"),Skills->GetShield(),0.f);
	TestTrue(TEXT("Winter input"),Skills->TryActivateSlot(3));
	Skills->UpdateSkill(.35f);
	const float PerPulse = Growth->GetStat(ERPGStat::Melee)*.85f;
	TestTrue(TEXT("Single initial pulse"),FMath::IsNearlyEqual(Target->HealthComponent->GetCurrentHealth(),1000-PerPulse,.001f));
	Skills->UpdateSkill(.55f);
	TestFalse(TEXT("Movement restored during storm"),Skills->IsCasting());
	TestTrue(TEXT("Storm persists"),Skills->IsWinterActive());
	Player->SetActorLocation(FVector(0,1250,100));
	Skills->UpdateSkill(3.5f);
	TestFalse(TEXT("No extra pulse"), Skills->IsWinterActive());
	TestTrue(TEXT("Five pulses at original center"),FMath::IsNearlyEqual(Target->HealthComponent->GetCurrentHealth(),1000-5*PerPulse,.001f));
	TestTrue(TEXT("Final pulse freezes"), Target->IsFrozen());
	TestFalse(TEXT("Storm does not follow player"),Outside->IsFrozen());
	TestFalse(TEXT("Cooldown retained"), Skills->TryActivateSlot(3));
	TestEqual(TEXT("Numbers on actual damage"),Player->GetHitNumbers().Num(),5);
	HP->SetInvulnerable(true);
	HP->TakeDamage(10,nullptr,Target);
	TestFalse(TEXT("Other immunity is not a dodge"),Player->ShowPerfectDodge());
	HP->SetInvulnerable(false);
	for (int32 I=0; I<330; ++I) Fixture.World->Tick(LEVELTICK_TimeOnly,.1f);
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	TestTrue(TEXT("Recast after cooldown"),Skills->TryActivateSlot(2));
	Skills->UpdateSkill(.5f);
	Skills->UpdateSkill(6.1f);
	TestEqual(TEXT("Unspent barrier expires"),Skills->GetShield(),0.f);
	TestTrue(TEXT("Blizzard available again"),Skills->TryActivateSlot(3));
	Skills->UpdateSkill(.4f);
	TestTrue(TEXT("Storm running before death"),Skills->IsWinterActive());
	HP->Die();
	TestFalse(TEXT("Death removes ongoing storm"),Skills->IsWinterActive());
	return true;
}
#endif
