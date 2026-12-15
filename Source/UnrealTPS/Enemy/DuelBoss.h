#pragma once

#include "CoreMinimal.h"
#include "EnemyCharacter.h"
#include "DuelBoss.generated.h"

enum class EStaggerHit : uint8;

UENUM()
enum class EGuardianPhase : uint8 { Dormant, Approach, Windup, Charge, Recovery, Dead, ComboLink, Leap, Parried, StaggerEnter, Staggered, FinisherVictim, StaggerRecover };
// Shared combat contract for encounter bosses. Individual bosses own attack shapes and poses.
UCLASS(Abstract)
class UNREALTPS_API ADuelBoss : public AEnemyCharacter
{
	GENERATED_BODY()
public:
	ADuelBoss();
	virtual void ApplyFreeze(float Duration) override;
	virtual void ApplySlow(float Fraction, float Duration) override;
	virtual FString DisplayTitle() const PURE_VIRTUAL(ADuelBoss::DisplayTitle, return FString(););
	virtual FString GetPatternText() const PURE_VIRTUAL(ADuelBoss::GetPatternText, return FString(););
	virtual float GetWarningProgress() const PURE_VIRTUAL(ADuelBoss::GetWarningProgress, return 0.f;);
	virtual bool IsAimLocked() const PURE_VIRTUAL(ADuelBoss::IsAimLocked, return false;);
	virtual bool IsEnraged() const PURE_VIRTUAL(ADuelBoss::IsEnraged, return false;);
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Duel") TObjectPtr<class UStaggerComponent> Stagger;
	virtual bool CanParry() const PURE_VIRTUAL(ADuelBoss::CanParry, return false;);
	bool Fighting(const class ATPSCharacter* Hero) const;
	void RegisterHit(EStaggerHit Hit);
	bool StartFinisher();
	void EndFinisher();
	virtual void SampleFinisher(float Time) PURE_VIRTUAL(ADuelBoss::SampleFinisher, );
	EGuardianPhase GetPhase() const { return Phase; }
protected:
	virtual void BeginObservation() PURE_VIRTUAL(ADuelBoss::BeginObservation, );
	virtual void InterruptPattern(EGuardianPhase Next) PURE_VIRTUAL(ADuelBoss::InterruptPattern, );
	virtual void DuelMotion() PURE_VIRTUAL(ADuelBoss::DuelMotion, );
	virtual bool DeferStagger() const { return false; }
	bool TryDeflect();
	void BeginStagger();
	void TickDuel(float Dt);
	UPROPERTY(EditDefaultsOnly, Category="Duel") float ParryStun=1.2f;
	TWeakObjectPtr<class ATPSCharacter> Target;
	EGuardianPhase Phase=EGuardianPhase::Dormant;
	float PhaseTime=0;
	float RecoilTime=0;
	double FreezeImmuneUntil=0;
};
