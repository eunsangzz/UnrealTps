#include "RPGWorldGameMode.h"
#include "RPGRegion.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../RPG/RPGPlayerState.h"
#include "../RPG/RPGPlayerController.h"
#include "../UI/TPSHUD.h"

ARPGWorldGameMode::ARPGWorldGameMode()
{
	DefaultPawnClass = ATPSCharacter::StaticClass();
	PlayerStateClass = ARPGPlayerState::StaticClass();
	PlayerControllerClass = ARPGPlayerController::StaticClass();
	HUDClass = ATPSHUD::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
}
void ARPGWorldGameMode::StartPlay()
{
	for (TActorIterator<ARPGRegion> It(GetWorld()); It; ++It) Regions.Add(*It);
	Super::StartPlay();
	if (UNavigationSystemV1* Navigation = UNavigationSystemV1::GetCurrent(GetWorld())) Navigation->Build();
}
ARPGRegion* ARPGWorldGameMode::GetRegionAt(FVector Position) const
{
	ARPGRegion* Found = nullptr;
	for (ARPGRegion* Region : Regions)
		if (IsValid(Region) && Region->ContainsPosition(Position))
		{
			if (Region->bSafeZone) return Region;
			Found = Region;
		}
	return Found;
}
bool ARPGWorldGameMode::IsSafePosition(FVector Position) const
{
	const ARPGRegion* Region = GetRegionAt(Position);
	return Region && Region->bSafeZone;
}
void ARPGWorldGameMode::RespawnInTown(AController* PlayerController)
{
	ATPSCharacter* Pawn = PlayerController ? Cast<ATPSCharacter>(PlayerController->GetPawn()) : nullptr;
	if (!Pawn || !Pawn->IsDead()) return;
	PlayerController->UnPossess();
	Pawn->Destroy();
	RestartPlayer(PlayerController);
}
void ARPGWorldGameMode::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Falling outside the playable floor cannot strand a character indefinitely.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		if (APlayerController* PC = It->Get())
			if (APawn* Pawn = PC->GetPawn())
			{
				if (IsSafePosition(Pawn->GetActorLocation()))
					if (UHealthComponent* Health = Pawn->FindComponentByClass<UHealthComponent>())
						Health->Heal(Health->GetMaxHealth() * TownHealthRegenFractionPerSecond * DeltaTime);
				if (Pawn->GetActorLocation().Z < -1500.f)
				{
					PC->UnPossess();
					Pawn->Destroy();
					RestartPlayer(PC);
				}
			}
}
