#pragma once
#include "CoreMinimal.h"
#include "RPGWorldGameMode.h"
#include "../RPG/RPGInteractable.h"
#include "RPGDungeon.generated.h"

UENUM()
enum class EDungeonRoute : uint8 { Mine, Sanctum, Return, Finish };

UCLASS()
class UNREALTPS_API ADungeonPortal : public AActor, public IRPGInteractable
{
	GENERATED_BODY()
public:
	ADungeonPortal();
	UPROPERTY(EditAnywhere) EDungeonRoute Route = EDungeonRoute::Mine;
	virtual void BeginPlay() override;
	virtual bool CanInteract_Implementation(APawn* Player) const override;
	virtual FString GetInteractionText_Implementation(APawn* Player) const override;
	virtual void Interact_Implementation(APawn* Player) override;
	FString Label() const;
private:
	bool bTravelling = false;
	UPROPERTY() TObjectPtr<class UPointLightComponent> Beacon;
};

UCLASS()
class UNREALTPS_API ARPGDungeonMode : public ARPGWorldGameMode
{
	GENERATED_BODY()
public:
	ARPGDungeonMode();
	virtual void StartPlay() override;
	virtual void Tick(float Dt) override;
	virtual void RespawnInTown(AController* Controller) override;
	bool IsSanctum() const { return bStars; }
	bool IsComplete() const { return Room>=3; }
	bool InCombat() const { return bFighting; }
	int32 RoomIndex() const { return Room; }
	int32 Level() const { return (bStars ? 10 : 7)+FMath::Min(2,Room); }
	int32 Remaining() const;
	FVector RoomCenter() const;
	void CheckClear();
private:
	void PrepareRoom();
	void SetDoors();
	bool bStars=false;
	bool bFighting=false;
	int32 Room=0;
	UPROPERTY() TArray<TObjectPtr<class ADungeonSentinel>> Group;
	UPROPERTY() TArray<TObjectPtr<AActor>> Doors;
};
