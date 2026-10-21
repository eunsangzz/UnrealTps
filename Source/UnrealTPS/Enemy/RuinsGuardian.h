#pragma once
#include "CoreMinimal.h"
#include "EnemyCharacter.h"
#include "RuinsGuardian.generated.h"

UENUM()
enum class EGuardianPhase : uint8 { Dormant, Approach, Windup, Charge, Recovery, Dead, ComboLink, Leap };
UENUM()
enum class EGuardianAttack : uint8 { Slam, Charge, Shockwave, LeapSlam };

UCLASS()
class UNREALTPS_API ARuinsGuardian : public AEnemyCharacter
{
	GENERATED_BODY()
public:
	ARuinsGuardian();
	virtual void Tick(float DeltaSeconds) override;
	virtual void ApplyFreeze(float Duration) override;
	virtual void ApplySlow(float Fraction, float Duration) override;
	virtual void GrantDeathRewards(AController* InstigatedBy) override;
	void Activate(class ATPSCharacter* Player);
	void AbortEncounter();
	EGuardianPhase GetPhase() const { return Phase; }
	EGuardianAttack GetAttack() const { return Attack; }
	bool IsEnraged() const;
	bool GrantedFirstReward() const { return bFirstReward; }
	FString GetPatternText() const;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	friend class FGuardianMechanicsTest;
	friend class FGuardianCombatProbe;
	friend class FGuardianVisualStep;
	friend class FGuardianLeapTest;
	bool StartLeap();
	void TickLeap(float DeltaTime);
	void ResetLeap(bool ReturnToStart);
	FVector LeapPosition(float Alpha) const;
	void BeginAttack(EGuardianAttack NextAttack);
	void BeginObservation();
	void ObservePlayer(float DeltaTime);
	EGuardianAttack SelectAttack(float Distance) const;
	void BeginComboStrike();
	void TickCombo(float DeltaTime);
	bool IsInsideComboShape(const FVector2D& LocalPoint, float Padding=0.f) const;
	void FinishAttack();
	void TryHit(const FVector& From, const FVector& To);
	void UpdateTelegraph();
	void PlayMotion(class UAnimSequenceBase* Animation, bool Loop);
	void Impact(const FVector& Position);
	void TurnToward(const FVector& Direction, float DeltaTime, float TurnRate=0.f);
	float GetRecoveryDuration() const { return bAttackEnraged ? .65f : .9f; }
	UFUNCTION() void OnBossDamaged(class UHealthComponent* Component, float Amount, AController* InstigatorController, AActor* Causer);
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Telegraph;
	UPROPERTY() TObjectPtr<class UMaterialInterface> TelegraphMaterial;
	UPROPERTY() TObjectPtr<class UParticleSystem> ImpactFX;
	UPROPERTY() TObjectPtr<class USoundBase> ImpactSound;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> ShockAnimation;
	TWeakObjectPtr<class ATPSCharacter> Target;
	TArray<TWeakObjectPtr<class UParticleSystemComponent>> LiveEffects;
	TArray<TWeakObjectPtr<class UAudioComponent>> LiveSounds;
	EGuardianPhase Phase = EGuardianPhase::Dormant;
	EGuardianAttack Attack = EGuardianAttack::Slam;
	FVector AttackOrigin = FVector::ZeroVector;
	FVector AttackDirection = FVector::ForwardVector;
	float PhaseTime = 0;
	float WarningDuration = 0;
	float ChargeRemaining = 0;
	// Snapshot per attack: phase changes cannot alter a warning that is already on the floor.
	float AttackRangeScale = 1.f;
	float AttackChargeSpeed = 1350.f;
	float ObservationElapsed = 0.f;
	float OrbitDirection = 1.f;
	int32 ComboSequenceCount = 0;
	int32 ComboVariant = 0;
	int32 ComboStrike = 0;
	bool bComboActive = false;
	bool bAttackEnraged = false;
	int32 PatternCount = 0;
	bool bHitThisAttack = false;
	bool bFirstReward = false;
	double FreezeImmuneUntil = 0;
	float LeapCooldown = 0.f;
	FVector LeapStart = FVector::ZeroVector;
	FVector LeapLanding = FVector::ZeroVector;
	FVector LeapMeshLocation = FVector::ZeroVector;
	uint8 LeapPreviousMovementMode = 0;
	uint8 LeapPreviousCustomMode = 0;
	bool bLeapInFlight = false;
	bool bLeapIgnoredTarget = false;
};
