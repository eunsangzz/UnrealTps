#include "RPGBossGameMode.h"
#include "../Enemy/RuinsGuardian.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

ARPGBossGameMode::ARPGBossGameMode() { PrimaryActorTick.TickInterval=.025f; }
ADuelBoss* ARPGBossGameMode::GetDuelBoss() const { return Boss; }
void ARPGBossGameMode::StartPlay()
{
	Super::StartPlay();
	SpawnBoss();
	SetGateClosed(false);
}
void ARPGBossGameMode::SpawnBoss()
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Boss=GetWorld()->SpawnActor<ARuinsGuardian>(FVector(600,0,160),FRotator(0,180,0),Params);
}
void ARPGBossGameMode::SetGateClosed(bool Closed)
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		if (It->ActorHasTag(TEXT("BossGate")))
		{
			It->SetActorHiddenInGame(!Closed);
			It->SetActorEnableCollision(Closed);
		}
}
void ARPGBossGameMode::Tick(float Dt)
{
	AGameModeBase::Tick(Dt);
	APlayerController* PC=GetWorld()->GetFirstPlayerController();
	ATPSCharacter* Player=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Player || !Boss) return;
	if (Player->GetActorLocation().Z < -1500.f && !Player->IsDead()) Player->GetHealthComponent()->Die();
	if (Player->IsDead()) { Boss->AbortEncounter(); return; }
	if (Boss->HealthComponent->IsDead())
	{
		bWon=true; bEncounterActive=false; SetGateClosed(false); return;
	}
	if (IsSafePosition(Player->GetActorLocation()))
		Player->GetHealthComponent()->Heal(Player->GetHealthComponent()->GetMaxHealth()*.1f*Dt);
	if (!bEncounterActive && !bWon && Player->GetActorLocation().X > -1650.f && Player->GetActorLocation().SizeSquared2D()<FMath::Square(1900.f))
	{
		bEncounterActive=true; SetGateClosed(true); Boss->Activate(Player);
	}
}
void ARPGBossGameMode::RespawnInTown(AController* PC)
{
	ATPSCharacter* Player=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Player || !Player->IsDead()) return;
	if (Boss) Boss->Destroy();
	bEncounterActive=false; bWon=false;
	SetGateClosed(false);
	// Recreating both pawns clears attack timers, status effects, stamina and skill cooldowns.
	Super::RespawnInTown(PC);
	SpawnBoss();
}
