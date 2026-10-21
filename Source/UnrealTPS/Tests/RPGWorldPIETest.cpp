#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/AutomationCommon.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "NavMesh/RecastNavMesh.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Kismet/GameplayStatics.h"
#include "../World/RPGWorldGameMode.h"
#include "../World/RPGRegion.h"
#include "../World/RPGFieldSpawn.h"
#include "../Character/TPSCharacter.h"
#include "../Enemy/EnemyCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Components/EnemyPerceptionComponent.h"
#include "../Components/EnemyCombatComponent.h"
#include "Components/BoxComponent.h"
#include "AIController.h"
#include "BrainComponent.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGPlayerController.h"

static TWeakObjectPtr<ARPGFieldSpawn> RespawnSubject;
static TWeakObjectPtr<AEnemyCharacter> LeashSubject;
static int64 GoldBeforeDeath;
static TWeakObjectPtr<AEnemyCharacter> ProximitySubject;
static FVector PostReturnLocation;
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRPGWorldVerify, FAutomationTestBase*, Test, int32, Stage);
bool FRPGWorldVerify::Update()
{
 UWorld* World = GEditor->PlayWorld;
 if (!World || !World->HasBegunPlay()) return false;
 ARPGPlayerController* PC = Cast<ARPGPlayerController>(World->GetFirstPlayerController());
 ATPSCharacter* Player = PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
 if (!Player) return false;
 ARPGWorldGameMode* Mode = World->GetAuthGameMode<ARPGWorldGameMode>();
 if (!Test->TestNotNull(TEXT("Adventure game mode"), Mode)) return true;
 if (Stage == 0)
 {
  int32 Regions = 0, Spawns = 0;
  for (TActorIterator<ARPGRegion> It(World); It; ++It) ++Regions;
  Test->TestEqual(TEXT("One town and two fields"), Regions, 3);
  Test->TestTrue(TEXT("Starts safely in town"), Player->IsInSafeArea());
  Test->TestFalse(TEXT("Town blocks skills"), Player->CanStartSkill());
  Test->TestEqual(TEXT("Town blocks incoming damage"), Player->GetHealthComponent()->TakeDamage(20), 0.f);
  for (TActorIterator<ARPGFieldSpawn> It(World); It; ++It)
  {
   ++Spawns;
   if (!Test->TestNotNull(TEXT("Field enemy spawned"), It->CurrentEnemy.Get())) continue;
   AEnemyCharacter* Enemy = It->CurrentEnemy;
   Test->TestTrue(TEXT("Level in region range"), Enemy->EnemyLevel >= Enemy->FieldRegion->MinLevel && Enemy->EnemyLevel <= Enemy->FieldRegion->MaxLevel);
   Test->TestEqual(TEXT("Level-scaled health"), Enemy->HealthComponent->MaxHealth, 60.f + 20.f * (Enemy->EnemyLevel - 1));
   Test->TestEqual(TEXT("Cannot attack from town"), Enemy->HealthComponent->TakeDamage(5, PC, Player), 0.f);
   if (Enemy->EnemyLevel == 1) RespawnSubject = *It;
  }
  Test->TestEqual(TEXT("Twelve field spawn points"), Spawns, 12);
  if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World))
  {
   Test->AddInfo(FString::Printf(TEXT("Navigation world bounds %s, building %d"),*Nav->GetNavigableWorldBounds().ToString(),Nav->IsNavigationBuildInProgress()));
   for (TActorIterator<ARecastNavMesh> It(World);It;++It)
    Test->AddInfo(FString::Printf(TEXT("Recast %s mode %d tiles %d bounds %s"),*It->GetName(),int32(It->GetRuntimeGenerationMode()),It->GetNavMeshTilesCount(),*It->GetNavMeshBounds().ToString()));
   FNavLocation Projected;
   for (FVector Point : {FVector(500,0,80), FVector(4500,500,80), FVector(9200,0,80), FVector(12000,0,80)})
    Test->TestTrue(FString::Printf(TEXT("Road navigation at %s"),*Point.ToString()), Nav->ProjectPointToNavigation(Point, Projected, FVector(100,100,200)));
   UNavigationPath* Path = Nav->FindPathToLocationSynchronously(World, FVector(2000,0,80), FVector(12000,0,80));
   Test->TestTrue(TEXT("Continuous path from town through both fields"), Path && Path->IsValid() && !Path->IsPartial());
  }
  else Test->AddError(TEXT("Missing navigation system"));
  PC->SetControlRotation(FRotator(-12,25,0));
 }
 if (Stage == 1 && RespawnSubject.IsValid())
 {
  FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Automation/RPGVillage.png"),true,false);
 }
 if (Stage == 2 && RespawnSubject.IsValid())
 {
  Player->SetActorLocation(RespawnSubject->GetActorLocation() + FVector(300,0,0));
  Player->GetHealthComponent()->SetInvulnerable(true);
  Test->TestFalse(TEXT("Meadow permits combat"), Player->IsInSafeArea());
  RespawnSubject->RespawnDelay = 0.5f;
  auto* Enemy = RespawnSubject->CurrentEnemy.Get();
  const int64 Before = Player->GetProgression()->GetProfile().Gold;
  Enemy->HealthComponent->Die(PC,Player);
  Enemy->HealthComponent->Die(PC,Player);
  Test->TestEqual(TEXT("One gold reward despite duplicate death"),Player->GetProgression()->GetProfile().Gold,Before + Enemy->GoldReward);
 }
 if (Stage == 3 && RespawnSubject.IsValid())
 {
  Test->TestEqual(TEXT("Nearby player defers respawn"),RespawnSubject->SpawnCount,1);
  Player->SetActorLocation(FVector(6200,500,110));
  PC->SetControlRotation(FRotator(-8,0,0));
 }
 if (Stage == 4 && RespawnSubject.IsValid())
 {
  Test->TestEqual(TEXT("Respawns after leaving exclusion radius"),RespawnSubject->SpawnCount,2);
  LeashSubject = RespawnSubject->CurrentEnemy;
  LeashSubject->SetActorLocation(FVector(2000,0,110));
  FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Automation/RPGMeadow.png"),true,false);
 }
 if (Stage == 5)
 {
  if (LeashSubject.IsValid()) Test->TestTrue(TEXT("Escaped enemy returns home"),LeashSubject->IsReturningHome());
  Player->SetActorLocation(FVector(12000,-350,110));
  PC->SetControlRotation(FRotator(-8,8,0));
  ARPGRegion* Region = Mode->GetRegionAt(Player->GetActorLocation());
  Test->TestTrue(TEXT("Second field has levels four through six"),Region && Region->MinLevel == 4 && Region->MaxLevel == 6);
 }
 if (Stage == 6)
 {
  FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Automation/RPGRuins.png"),true,false);
 }
 if (Stage == 7)
 {
  GoldBeforeDeath = Player->GetProgression()->GetProfile().Gold;
  Player->GetHealthComponent()->Die();
 }
 if (Stage == 8)
 {
  Test->TestTrue(TEXT("Player died in field"),Player->IsDead());
  Mode->RespawnInTown(PC);
 }
 if (Stage == 9)
 {
  Test->TestTrue(TEXT("Death returns player to town"),Player->IsInSafeArea() && !Player->IsDead());
  Test->TestEqual(TEXT("Death preserves gold"),Player->GetProgression()->GetProfile().Gold,GoldBeforeDeath);
  Test->TestEqual(TEXT("Respawn restores health"),Player->GetHealthComponent()->GetHealthPercent(),1.f);
 }
 if (Stage == 10)
 {
  UHealthComponent* Health = Player->GetHealthComponent();
  Player->SetActorLocation(FVector(6000,500,110));
  Health->TakeDamage(Health->GetMaxHealth() * 0.5f);
  const float WoundedHealth = Health->GetCurrentHealth();
  Mode->Tick(0.5f);
  Test->TestEqual(TEXT("Field does not regenerate health"),Health->GetCurrentHealth(),WoundedHealth);
  Player->SetActorLocation(FVector(0,0,110));
  Mode->Tick(0.5f);
  Test->TestTrue(TEXT("Town heals ten percent per second"),FMath::IsNearlyEqual(Health->GetCurrentHealth(),WoundedHealth + Health->GetMaxHealth() * 0.05f));
  Mode->Tick(20.f);
  Test->TestEqual(TEXT("Town regeneration caps at maximum health"),Health->GetHealthPercent(),1.f);
  Player->SetActorLocation(FVector(6000,500,110));
  Health->SetInvulnerable(true);
  const FTransform EnemyTransform(FRotator::ZeroRotator,FVector(6800,500,110));
  AEnemyCharacter* Enemy = World->SpawnActorDeferred<AEnemyCharacter>(AEnemyCharacter::StaticClass(),EnemyTransform);
  if (!Test->TestNotNull(TEXT("Proximity test enemy"),Enemy)) return true;
  Enemy->FieldRegion = Mode->GetRegionAt(EnemyTransform.GetLocation());
  Enemy->FinishSpawning(EnemyTransform);
  ProximitySubject = Enemy;
  UEnemyPerceptionComponent* Perception = Enemy->FindComponentByClass<UEnemyPerceptionComponent>();
  AActor* Wall = World->SpawnActor<AActor>();
  UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
  Wall->SetRootComponent(Box);
  Box->SetBoxExtent(FVector(40,200,200));
  Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
  Box->SetCollisionResponseToAllChannels(ECR_Ignore);
  Box->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
  Box->RegisterComponent();
  Wall->SetActorLocation(FVector(6400,500,150));
  Test->TestFalse(TEXT("Obstacle blocks actual line of sight"),Enemy->HasLineOfSightToTarget(Player));
  Test->TestTrue(TEXT("Nearby player detected behind enemy and wall"),Enemy->CanSeeTarget(Player));
  UEnemyCombatComponent* Combat = Enemy->FindComponentByClass<UEnemyCombatComponent>();
  const float OriginalRange = Combat->AttackRange;
  Combat->AttackRange = 1800.f;
  Enemy->SetAITarget(Player);
  Test->TestFalse(TEXT("Blocked ranged enemy must chase instead of stopping to attack"),Enemy->IsTargetInAttackRange());
  Combat->AttackRange = OriginalRange;
  Perception->SetTarget(Player,nullptr);
  const float OriginalGrace = Perception->LoseSightGraceDuration;
  Perception->LoseSightGraceDuration = -1.f;
  Test->TestFalse(TEXT("Nearby hidden player retained after sight memory expires"),Perception->ShouldLoseTarget(Enemy));
  Perception->LoseSightGraceDuration = OriginalGrace;
  Player->SetActorLocation(FVector(5600,500,110));
  Test->TestFalse(TEXT("Player behind enemy outside proximity is not detected"),Enemy->CanSeeTarget(Player));
  Player->SetActorLocation(FVector(0,0,110));
  Test->TestFalse(TEXT("Town player is not a chase target"),Enemy->IsAllowedFieldTarget(Player));
  Player->SetActorLocation(FVector(6000,500,110));
  Enemy->ClearAITarget();
  Wall->Destroy();
 }
 if (Stage == 11 && ProximitySubject.IsValid())
 {
  Test->TestTrue(TEXT("AI automatically acquires nearby player"),ProximitySubject->GetTargetActor() == Player);
  Test->TestTrue(TEXT("AI moves toward nearby player"),FVector::Dist2D(ProximitySubject->GetActorLocation(),Player->GetActorLocation()) < 700.f);
  ProximitySubject->FieldRegion = Mode->GetRegionAt(ProximitySubject->GetActorLocation());
  Player->SetActorLocation(FVector(0,0,110));
  ProximitySubject->SetActorLocation(FVector(8100,500,110));
 }
 if (Stage == 12 && ProximitySubject.IsValid())
 {
  auto* Enemy = ProximitySubject.Get();
  auto* AI = Cast<AAIController>(Enemy->GetController());
  Test->AddInfo(FString::Printf(TEXT("After return: returning=%d state=%d paused=%d running=%d tick=%d location=%s"),Enemy->IsReturningHome(),int32(Enemy->GetEnemyState()),AI->BrainComponent->IsPaused(),AI->BrainComponent->IsRunning(),AI->BrainComponent->IsComponentTickEnabled(),*Enemy->GetActorLocation().ToString()));
  Test->TestFalse(TEXT("Enemy finishes returning home"),Enemy->IsReturningHome());
  Test->TestTrue(TEXT("Enemy resumes patrol after returning"),Enemy->GetEnemyState() == EEnemyState::Patrol);
  PostReturnLocation = Enemy->GetActorLocation();
 }
 if (Stage == 13 && ProximitySubject.IsValid())
 {
  Test->TestTrue(TEXT("Patrol moves after return"),FVector::Dist2D(PostReturnLocation,ProximitySubject->GetActorLocation()) > 30.f);
  Player->SetActorLocation(FVector(6200,500,110));
 }
 if (Stage == 14 && ProximitySubject.IsValid())
 {
  Test->TestTrue(TEXT("Enemy reacquires player after return"),ProximitySubject->GetTargetActor() == Player);
  Test->TestTrue(TEXT("Enemy chases or attacks after return"),ProximitySubject->GetEnemyState() == EEnemyState::Chase || ProximitySubject->GetEnemyState() == EEnemyState::Attack);
  Test->TestTrue(TEXT("Enemy approaches player after return"),FVector::Dist2D(ProximitySubject->GetActorLocation(),Player->GetActorLocation()) < 550.f);
  // This time only the player leaves: controller/character tick order must
  // not erase the reason to return. Freeze recovery must not strand the AI.
  Player->SetActorLocation(FVector(0,0,110));
  ProximitySubject->ApplyFreeze(0.5f);
 }
 if (Stage == 15 && ProximitySubject.IsValid())
 {
  Test->TestFalse(TEXT("Repeated return completes after freeze"),ProximitySubject->IsReturningHome());
  Test->TestFalse(TEXT("Return freeze expires"),ProximitySubject->IsFrozen());
  Test->TestTrue(TEXT("Repeated return resumes patrol"),ProximitySubject->GetEnemyState() == EEnemyState::Patrol);
  Player->SetActorLocation(FVector(6200,500,110));
 }
 if (Stage == 16 && ProximitySubject.IsValid())
 {
  Test->TestTrue(TEXT("Reacquires player after second return"),ProximitySubject->GetTargetActor() == Player);
  Test->TestTrue(TEXT("Moves to player after second return"),FVector::Dist2D(ProximitySubject->GetActorLocation(),Player->GetActorLocation()) < 550.f);
  ProximitySubject->Destroy();
 }
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGWorldPIETest,"UnrealTPS.World.PIERegions",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRPGWorldPIETest::RunTest(const FString& Parameters)
{
 FString Slot;
 if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_")))
 { AddWarning(TEXT("Run with a unique RPGTestSaveSlot to protect the local profile.")); return true; }
 UGameplayStatics::DeleteGameInSlot(Slot,0);
 ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/RPG_Adventure")));
 ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
 ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(8.f));
 for (int32 Stage=0; Stage<17; ++Stage)
 {
  ADD_LATENT_AUTOMATION_COMMAND(FRPGWorldVerify(this,Stage));
  ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Stage == 11 || Stage == 14 ? 5.f : 2.f));
 }
 ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
 return true;
}
#endif
