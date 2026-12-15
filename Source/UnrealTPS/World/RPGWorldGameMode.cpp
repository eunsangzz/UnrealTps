#include "RPGWorldGameMode.h"
#include "RPGRegion.h"
#include "RPGTreasure.h"
#include "RPGSecretPassage.h"
#include "../RPG/RPGProgressionComponent.h"
#include "Kismet/GameplayStatics.h"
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
FName ARPGWorldGameMode::TownLevel(int32 Town)
{
	static const FName Maps[] = {TEXT("RPG_Adventure"),TEXT("RPG_EmberCanyon"),TEXT("RPG_StarGrove")};
	return Town>=0 && Town<3 ? Maps[Town] : NAME_None;
}
void ARPGWorldGameMode::StartPlay()
{
	for (TActorIterator<ARPGRegion> It(GetWorld()); It; ++It) Regions.Add(*It);
	Super::StartPlay();
	const FName Here(*UGameplayStatics::GetCurrentLevelName(this,true));
	for (int32 I=0;I<3;++I) if (Here==TownLevel(I)) TownIndex=I;
	if (GetNetMode()==NM_Standalone)
	{
		auto* Hero=Cast<ATPSCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
		if (auto* Growth=Hero ? Hero->GetProgression() : nullptr)
		{
			if (!UGameplayStatics::HasOption(OptionsString,TEXT("CaveExit")) && IsSafePosition(Hero->GetActorLocation()))
				Growth->DiscoverTown(TownIndex);
			ARPGTreasure::Populate(GetWorld(),Growth->GetProfileView());
			if (const auto* Cave=FSecretCave::InRegion(TownIndex))
			{
				const FRotator Facing(0,Cave->Yaw,0);
				SecretPassage=GetWorld()->SpawnActor<ARPGSecretPassage>(Cave->Entrance,Facing);
				if (UGameplayStatics::HasOption(OptionsString,TEXT("CaveExit")))
				{
					const FRotator Away(0,Cave->Yaw+180,0);
					const FVector Exit=Cave->Entrance+Away.Vector()*550+FVector(0,0,110);
					if (Hero->TeleportTo(Exit,Away) && Hero->GetController())
						Hero->GetController()->SetControlRotation(Away);
				}
			}
		}
	}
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
				{
					if (auto* Hero = Cast<ATPSCharacter>(Pawn); Hero && !Hero->IsDead() && Hero->GetProgression())
						Hero->GetProgression()->DiscoverTown(TownIndex);
					if (UHealthComponent* Health = Pawn->FindComponentByClass<UHealthComponent>())
						Health->Heal(Health->GetMaxHealth() * TownHealthRegenFractionPerSecond * DeltaTime);
				}
				if (Pawn->GetActorLocation().Z < -1500.f)
				{
					PC->UnPossess();
					Pawn->Destroy();
					RestartPlayer(PC);
				}
			}
}
