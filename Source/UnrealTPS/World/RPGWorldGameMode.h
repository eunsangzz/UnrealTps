#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RPGWorldGameMode.generated.h"

UCLASS()
class UNREALTPS_API ARPGWorldGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ARPGWorldGameMode();
	virtual void StartPlay() override;
	virtual void Tick(float DeltaTime) override;
	UFUNCTION(BlueprintPure) class ARPGRegion* GetRegionAt(FVector Position) const;
	UFUNCTION(BlueprintPure) bool IsSafePosition(FVector Position) const;
	UFUNCTION(BlueprintCallable) virtual void RespawnInTown(AController* PlayerController);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Town", meta=(ClampMin="0", ClampMax="1"))
	float TownHealthRegenFractionPerSecond = 0.1f;
private:
	UPROPERTY() TArray<TObjectPtr<class ARPGRegion>> Regions;
};
