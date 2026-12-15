#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DuelComponents.generated.h"

class ATPSCharacter;
class ADuelBoss;
class UAnimSequenceBase;
class UParticleSystem;
class USoundBase;
struct FMinimalViewInfo;

UENUM(BlueprintType)
enum class EDuelAction : uint8
{
	Idle, ParryWindow, ParryFailed, ParrySuccess, CounterDash, CounterStrike, Finisher
};

UENUM()
enum class EStaggerHit : uint8 { Parry, Counter, Heavy, ComboEnd };

// Driven by the enemy's combat clock. The owner decides when it is safe to collapse.
UCLASS(ClassGroup=RPG)
class UNREALTPS_API UStaggerComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	bool Add(EStaggerHit Hit);
	void Update(float Dt);
	void Break();
	void Recover();
	void Reset();
	UFUNCTION(BlueprintPure) float GetFraction() const { return Value / FMath::Max(Maximum,1.f); }
	UFUNCTION(BlueprintPure) float GetRemaining() const { return Remaining; }
	UFUNCTION(BlueprintPure) float GetImmunity() const { return Immunity; }
	bool IsFull() const { return Value >= Maximum; }
	bool IsBroken() const { return bBroken; }

	UPROPERTY(EditDefaultsOnly, Category="Stagger", meta=(ClampMin="1")) float Maximum=100.f;
	UPROPERTY(EditDefaultsOnly, Category="Stagger") float Parry=30.f;
	UPROPERTY(EditDefaultsOnly, Category="Stagger") float Counter=20.f;
	UPROPERTY(EditDefaultsOnly, Category="Stagger") float Heavy=12.f;
	UPROPERTY(EditDefaultsOnly, Category="Stagger") float ComboEnd=5.f;
	UPROPERTY(EditDefaultsOnly, Category="Stagger",meta=(ClampMin="1")) float Duration=5.f;
	UPROPERTY(EditDefaultsOnly, Category="Stagger") float ImmunitySeconds=5.f;
	UPROPERTY(EditDefaultsOnly, Category="Stagger") float DamageScale=1.3f;
private:
	float Value=0, Remaining=0, Immunity=0;
	bool bBroken=false;
};

UCLASS(ClassGroup=RPG)
class UNREALTPS_API UParryComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UParryComponent();
	bool Start(ADuelBoss* Boss);
	bool Deflect(ADuelBoss* Boss);
	void Update(float Dt);
	void Reset();
	bool HandleClick();
	UFUNCTION(BlueprintPure) EDuelAction GetAction() const { return Action; }
	UFUNCTION(BlueprintPure) bool CanCounter() const { return Action==EDuelAction::ParrySuccess && !bQueued && Time<CounterWindow; }
	bool IsCountering() const { return Action==EDuelAction::CounterDash || Action==EDuelAction::CounterStrike; }
	bool Busy() const { return Action!=EDuelAction::Idle; }
	float GetTime() const { return Time; }
	void PlayIce(const FVector& At, float Scale, float Pitch, bool bBurst=false);
	UPROPERTY(EditDefaultsOnly, Category="Parry",meta=(ClampMin="0.01")) float Window=.20f;
	UPROPERTY(EditDefaultsOnly, Category="Parry") float Cost=15.f;
	UPROPERTY(EditDefaultsOnly, Category="Parry") float Recovery=.35f;
	UPROPERTY(EditDefaultsOnly, Category="Parry") float HalfAngle=75.f;
	UPROPERTY(EditDefaultsOnly, Category="Parry") float CounterWindow=.9f;
	UPROPERTY(EditDefaultsOnly, Category="Parry") float CounterRange=900.f;
	UPROPERTY(EditDefaultsOnly, Category="Parry") float CounterScale=2.5f;
	UPROPERTY(EditDefaultsOnly, Category="Motion") TObjectPtr<UAnimSequenceBase> Ready;
	UPROPERTY(EditDefaultsOnly, Category="Motion") TObjectPtr<UAnimSequenceBase> Deflection;
	UPROPERTY(EditDefaultsOnly, Category="Motion") TObjectPtr<UAnimSequenceBase> Dash;
	UPROPERTY(EditDefaultsOnly, Category="Motion") TObjectPtr<UAnimSequenceBase> Riposte;
	UPROPERTY(EditDefaultsOnly, Category="Motion") TObjectPtr<UParticleSystem> Ice;
	UPROPERTY(EditDefaultsOnly, Category="Motion") TObjectPtr<UParticleSystem> Trail;
	UPROPERTY(EditDefaultsOnly, Category="Motion") TObjectPtr<UParticleSystem> Shatter;
	UPROPERTY(EditDefaultsOnly, Category="Audio") TObjectPtr<USoundBase> ParrySound;
	UPROPERTY(EditDefaultsOnly, Category="Audio") TObjectPtr<USoundBase> RushSound;
	UPROPERTY(EditDefaultsOnly, Category="Audio") TObjectPtr<USoundBase> ShatterSound;
private:
	friend class UCombatFinisherComponent;
	void Lock(ADuelBoss* Boss, EDuelAction Next);
	void BeginCounter();
	void AdvanceCounter(float Previous);
	EDuelAction Action=EDuelAction::Idle;
	TWeakObjectPtr<ADuelBoss> Enemy;
	float Time=0, DashLength=0, DashTime=0, LastTrail=0;
	bool bQueued=false;
	FVector Direction=FVector::ForwardVector;
};

UCLASS(ClassGroup=RPG)
class UNREALTPS_API UCombatFinisherComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UCombatFinisherComponent();
	bool CanStart(const ADuelBoss* Boss) const;
	bool Start(ADuelBoss* Boss);
	void Update(float Dt);
	void Reset();
	void FrameCamera(FMinimalViewInfo& View) const;
	float GetTime() const { return Elapsed; }
	UPROPERTY(EditDefaultsOnly, Category="Finisher") float Range=250.f;
	UPROPERTY(EditDefaultsOnly, Category="Finisher") float Power=6.f;
	UPROPERTY(EditDefaultsOnly, Category="Finisher") TObjectPtr<UAnimSequenceBase> Strike;
	static constexpr float Contact=1.10f;
	static constexpr float Duration=2.f;
private:
	TWeakObjectPtr<ADuelBoss> Enemy;
	float Elapsed=0;
	FVector Approach, StartLocation, Side;
	FRotator HeroFacing, EnemyFacing;
	bool bLethal=false;
};
