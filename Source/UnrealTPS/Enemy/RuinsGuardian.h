#pragma once
#include "CoreMinimal.h"
#include "DuelBoss.h"
#include "RuinsGuardian.generated.h"

UENUM()
enum class EGuardianAttack : uint8 { Slam, Charge, Shockwave, LeapSlam };

UCLASS()
class UNREALTPS_API ARuinsGuardian : public ADuelBoss
{
	GENERATED_BODY()
public:
	ARuinsGuardian();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GrantDeathRewards(AController* InstigatedBy) override;
	void Activate(class ATPSCharacter* Player);
	bool CanParry() const override;
	void SampleFinisher(float Time) override;
	bool DeferStagger() const override { return bLeapInFlight; }
	FString DisplayTitle() const override;
	void AbortEncounter();
	EGuardianAttack GetAttack() const { return Attack; }
	bool IsEnraged() const override;
	bool GrantedFirstReward() const { return bFirstReward; }
	FString GetPatternText() const override;
	float GetWarningProgress() const override;
	bool IsAimLocked() const override;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	friend class FGuardianMechanicsTest;
	friend class FGuardianDuelTest;
	friend class FGuardianDuelView;
	void InterruptPattern(EGuardianPhase Next) override;
	void DuelMotion() override;
	UPROPERTY(EditDefaultsOnly, Category="Duel") TObjectPtr<UAnimSequenceBase> Recoil;
	UPROPERTY(EditDefaultsOnly, Category="Duel") TObjectPtr<UAnimSequenceBase> BraceHit;
	UPROPERTY(EditDefaultsOnly, Category="Duel") TObjectPtr<UAnimSequenceBase> Collapse;
	UPROPERTY(EditDefaultsOnly, Category="Duel") TObjectPtr<UAnimSequenceBase> Kneel;
	UPROPERTY(EditDefaultsOnly, Category="Duel") TObjectPtr<UAnimSequenceBase> Rise;
	friend class FGuardianCombatProbe;
	friend class FGuardianVisualStep;
	friend class FGuardianLeapTest;
	bool FindLanding(FVector& OutLanding) const;
	bool StartLeap();
	void TickLeap(float DeltaTime);
	void ResetLeap(bool ReturnToStart);
	FVector LeapPosition(float Alpha) const;
	void BeginAttack(EGuardianAttack NextAttack);
	void BeginObservation() override;
	void ObservePlayer(float DeltaTime);
	EGuardianAttack SelectAttack(float Distance) const;
	void BeginComboStrike();
	void TickCombo(float DeltaTime);
	bool IsInsideComboShape(const FVector2D& LocalPoint, float Padding=0.f) const;
	void FinishAttack();
	void TryHit(const FVector& From, const FVector& To);
	void UpdateTelegraph();
	void TickPattern(float DeltaTime);
	void UpdateMotion();
	void UpdateFootwork();
	float ComboInterval() const;
	float LockTime() const;
	FVector2D AttackDimensions() const;
	float MeasureChargePath() const;
	void Impact(const FVector& Position);
	void TurnToward(const FVector& Direction, float DeltaTime, float TurnRate=0.f);
	float GetRecoveryDuration() const { return bAttackEnraged ? .65f : .9f; }
	UFUNCTION() void OnBossDamaged(class UHealthComponent* Component, float Amount, AController* InstigatorController, AActor* Causer);
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Telegraph;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> TelegraphMaterial;
	UPROPERTY(Transient) TObjectPtr<class UTPSLayeredAnimInstance> Motion;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> SweepAnimation;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> BraceAnimation;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> SprintAnimation;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> StepLeft;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> StepRight;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> StepBack;
	UPROPERTY() TObjectPtr<class UParticleSystem> ImpactFX;
	UPROPERTY() TObjectPtr<class USoundBase> ImpactSound;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> ShockAnimation;
	TArray<TWeakObjectPtr<class UParticleSystemComponent>> LiveEffects;
	TArray<TWeakObjectPtr<class UAudioComponent>> LiveSounds;
	EGuardianAttack Attack = EGuardianAttack::Slam;
	FVector AttackOrigin = FVector::ZeroVector;
	FVector AttackDirection = FVector::ForwardVector;
	float WarningDuration = 0;
	float ChargeRemaining = 0;
	float ChargeReach = 0;
	float RecoveryDuration = 0;
	bool bLeapLanded = false;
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
	float LeapCooldown = 0.f;
	FVector LeapStart = FVector::ZeroVector;
	FVector LeapLanding = FVector::ZeroVector;
	FVector LeapMeshLocation = FVector::ZeroVector;
	uint8 LeapPreviousMovementMode = 0;
	uint8 LeapPreviousCustomMode = 0;
	bool bLeapInFlight = false;
	bool bLeapIgnoredTarget = false;
};
