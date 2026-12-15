// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EnemyTypes.h"
#include "EnemyCharacter.generated.h"

class ATPSAIController;
class UAnimationAsset;
class UAnimMontage;
class UAnimSequenceBase;
class UBlendSpace;
class UEnemyCombatComponent;
class UEnemyPerceptionComponent;
class UHealthComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnEnemyStateChangedSignature,
	EEnemyState, PreviousState,
	EEnemyState, NewState);

UCLASS()
class UNREALTPS_API AEnemyCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEnemyCharacter();
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG|Field") TObjectPtr<class ARPGRegion> FieldRegion;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG|Field") int32 EnemyLevel = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG|Field") float FieldLeashRadius = 1200.f;
	bool IsReturningHome() const { return bReturningHome; }
	void ReturnHome();
	bool IsAllowedFieldTarget(const AActor* Target) const;

	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintPure, Category = "Enemy")
	EEnemyState GetEnemyState() const { return CurrentState; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	EEnemyType GetEnemyType() const { return EnemyType; }

	UFUNCTION(BlueprintPure, Category = "Enemy|Perception")
	float GetSightDistance() const;

	UFUNCTION(BlueprintPure, Category = "Enemy|AI")
	AActor* GetTargetActor() const;

	UFUNCTION(BlueprintPure, Category = "Enemy|AI")
	const FVector& GetLastKnownTargetLocation() const;

	UFUNCTION(BlueprintPure, Category = "Enemy|AI")
	const FVector& GetPatrolDestination() const { return PatrolDestination; }

	UFUNCTION(BlueprintPure, Category = "Enemy|AI")
	float GetPatrolAcceptanceRadius() const { return PatrolAcceptanceRadius; }

	UFUNCTION(BlueprintPure, Category = "Enemy|AI")
	float GetAttackRange() const;

	UFUNCTION(BlueprintPure, Category = "Enemy|AI")
	float GetPatrolSpeed() const { return PatrolSpeed; }

	UFUNCTION(BlueprintPure, Category = "Enemy|AI")
	float GetChaseSpeed() const { return ChaseSpeed; }

	void SetAIState(EEnemyState NewState);
	void SetAITarget(AActor* NewTarget);
	void ClearAITarget();
	void SelectPatrolDestination();
	bool HasReachedPatrolDestination() const;
	bool RequestAIMove(const FVector& Destination, float AcceptanceRadius);
	void MoveDirectlyTo(const FVector& Destination);
	void PerformAttack();
	UFUNCTION(BlueprintCallable, Category="Combat|Status") virtual void ApplySlow(float Fraction, float Duration);
	UFUNCTION(BlueprintCallable, Category="Combat|Status") virtual void ApplyFreeze(float Duration);
	UFUNCTION(BlueprintPure, Category="Combat|Status") bool IsFrozen() const;
	UFUNCTION(BlueprintPure, Category="Combat|Status") float GetSlowMultiplier() const;
	void UpdateCrowdControl();
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG|Rewards", meta=(ClampMin="0")) int32 ExperienceReward = 25;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG|Rewards", meta=(ClampMin="0")) int32 GoldReward = 10;
 virtual void GrantDeathRewards(AController* InstigatedBy);
	void PlayAttackAnimation();
	bool CanSeeTarget(const AActor* Target) const;
	bool IsTargetInAttackRange() const;
	bool HasLineOfSightToTarget(const AActor* Target) const;
	bool ShouldLoseTarget() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Health")
	TObjectPtr<UHealthComponent> HealthComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Combat")
	TObjectPtr<UEnemyCombatComponent> CombatComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Perception")
	TObjectPtr<UEnemyPerceptionComponent> PerceptionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Damage")
	TObjectPtr<UPointLightComponent> DamageFlashLight;

	UPROPERTY(BlueprintAssignable, Category = "Enemy|Events")
	FOnEnemyStateChangedSignature OnEnemyStateChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	EEnemyType EnemyType = EEnemyType::Melee;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	EEnemyState CurrentState = EEnemyState::Idle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Damage", meta = (ClampMin = "0.01"))
	float DamageFlashDuration = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Death", meta = (ClampMin = "0.0"))
	float CorpseLifetime = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Patrol", meta = (ClampMin = "0.0"))
	float PatrolRadius = 1800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Patrol", meta = (ClampMin = "0.0"))
	float PatrolAcceptanceRadius = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Movement", meta = (ClampMin = "0.0"))
	float PatrolSpeed = 360.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Movement", meta = (ClampMin = "0.0"))
	float ChaseSpeed = 600.0f;

private:
	void UpdateFieldLeash();
	bool bReturningHome = false;
	double ReturnStarted = 0;
	bool bRewardGranted = false;
	double SlowEnds = 0;
	double FreezeEnds = 0;
	float SlowFraction = 0;
	bool bWasFrozen = false;
protected:
	void ClearFreezeForDuel() { FreezeEnds=0; UpdateCrowdControl(); }
private:
	UPROPERTY() TObjectPtr<class UParticleSystem> FrozenEffectTemplate;
	UPROPERTY() TObjectPtr<class UParticleSystemComponent> FrozenEffect;
	void ConfigureForEnemyType();
	void DrawDetectionRange() const;
	void ChangeState(EEnemyState NewState);
	bool RequestNavigationMove(const FVector& Destination, float AcceptanceRadius);
	void InitializeAnimation();
	void UpdateLocomotionAnimation();
	void PlayHitAnimation(const AActor* Source);
	void StartDamageFlash();
	void EndDamageFlash();
	void SetDamageMaterialParameters(const FLinearColor& Color, float Strength);
	void PlayDeathAnimation();
	void PlayActionAnimation(UAnimSequenceBase* Animation, bool bRestoreLocomotion);
	void RestoreLocomotionAnimation();

	UFUNCTION()
	void HandleDeath(UHealthComponent* Component, AController* InstigatedBy, AActor* DamageCauser);

	UFUNCTION()
	void HandleDamaged(UHealthComponent* Component, float DamageAmount, AController* InstigatedBy, AActor* DamageCauser);

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UBlendSpace> LocomotionBlendSpace;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> LocomotionAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> MoveAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> AttackAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimMontage> AttackMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> HitAnimation;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> HitBack;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> HitLeft;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> HitRight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> DeathAnimation;

	bool bUseSingleNodeLocomotion = false;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DamageMaterials;

	FVector SpawnLocation = FVector::ZeroVector;
	FVector PatrolDestination = FVector::ZeroVector;
	FVector LastMoveRequestDestination = FVector(FLT_MAX);
	bool bPlayingActionAnimation = false;
	FTimerHandle AnimationTimerHandle;
	FTimerHandle DamageFlashTimerHandle;
};

UCLASS()
class UNREALTPS_API AMeleeEnemyCharacter : public AEnemyCharacter
{
	GENERATED_BODY()

public:
	AMeleeEnemyCharacter();
};

UCLASS()
class UNREALTPS_API ARangedEnemyCharacter : public AEnemyCharacter
{
	GENERATED_BODY()

public:
	ARangedEnemyCharacter();
};
