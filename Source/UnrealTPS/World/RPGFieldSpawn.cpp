#include "RPGFieldSpawn.h"
#include "RPGWorldGameMode.h"
#include "RPGRegion.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "../Enemy/EnemyCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Components/EnemyCombatComponent.h"
#include "../Components/EnemyPerceptionComponent.h"
#include "GameFramework/PlayerController.h"

ARPGFieldSpawn::ARPGFieldSpawn()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SpawnRoot")));
	EnemyClass = AMeleeEnemyCharacter::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
}
void ARPGFieldSpawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!HasAuthority() || !EnemyClass) return;
	if (IsValid(CurrentEnemy) && !CurrentEnemy->HealthComponent->IsDead()) return;
	const double Now = GetWorld()->GetTimeSeconds();
	if (SpawnCount > 0 && !bWaitingForRespawn)
	{
		bWaitingForRespawn = true;
		NextSpawnTime = Now + RespawnDelay;
	}
	if (Now < NextSpawnTime) return;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		if (const APlayerController* PC = It->Get())
			if (const APawn* Pawn = PC->GetPawn())
				if (FVector::DistSquared2D(Pawn->GetActorLocation(), GetActorLocation()) < FMath::Square(PlayerExclusionRadius)) return;
	ARPGWorldGameMode* Mode = GetWorld()->GetAuthGameMode<ARPGWorldGameMode>();
	ARPGRegion* Region = Mode ? Mode->GetRegionAt(GetActorLocation()) : nullptr;
	if (!Region || Region->bSafeZone) return;
	const int32 Level = FMath::Clamp(EnemyLevel, Region->MinLevel, Region->MaxLevel);
	AEnemyCharacter* Enemy = GetWorld()->SpawnActorDeferred<AEnemyCharacter>(EnemyClass, GetActorTransform(), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy) return;
	if (LocalSkin && Enemy->GetMesh()->GetSkeletalMeshAsset() &&
		LocalSkin->GetSkeleton()==Enemy->GetMesh()->GetSkeletalMeshAsset()->GetSkeleton())
		Enemy->GetMesh()->SetSkeletalMeshAsset(LocalSkin);
	Enemy->FieldRegion = Region;
	Enemy->FieldLeashRadius = LeashRadius;
	Enemy->EnemyLevel = Level;
	Enemy->HealthComponent->MaxHealth = 60.f + 20.f * (Level - 1);
	Enemy->CombatComponent->AttackDamage = 8.f + 2.f * (Level - 1);
	Enemy->ExperienceReward = 25 + 10 * (Level - 1);
	Enemy->GoldReward = 10 + 3 * (Level - 1);
	Enemy->PerceptionComponent->bDrawDetectionRange = false;
	Enemy->FinishSpawning(GetActorTransform());
	CurrentEnemy = Enemy;
	++SpawnCount;
	bWaitingForRespawn = false;
}
