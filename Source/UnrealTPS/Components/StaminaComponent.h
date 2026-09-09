#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StaminaComponent.generated.h"

UCLASS(ClassGroup=(RPG), meta=(BlueprintSpawnableComponent))
class UNREALTPS_API UStaminaComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta=(ClampMin="0")) float SprintCost = 15;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta=(ClampMin="0")) float DodgeCost = 20;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta=(ClampMin="0")) float HeavyCost = 30;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta=(ClampMin="0")) float RecoveryDelay = 1.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta=(ClampMin="0")) float RecoveryRate = 20;
	UFUNCTION(BlueprintPure) float GetCurrent() const { return Current; }
	UFUNCTION(BlueprintPure) float GetMaximum() const { return Maximum; }
	bool CanSpend(float Amount) const;
	bool Spend(float Amount);
	void SetMaximum(float Value, bool bDead = false);
	void Update(float DeltaTime, bool bSprinting, bool bRecoveryBlocked, bool bDead);
private:
	float Current = 100;
	float Maximum = 100;
	float TimeSinceSpend = 0;
};
