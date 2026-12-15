#pragma once

#include "CoreMinimal.h"
#include "DuelBoss.h"
#include "DungeonBoss.generated.h"

enum class EDungeonMove : uint8
{
	MoltenFist, Rift, Eruption, Caldera, StarLance, Meteors, Cross, Eclipse
};

// A zero half-width represents a disc. Marks and damage share these frozen coordinates.
struct FDungeonZone
{
	FVector Center;
	FVector Axis;
	float Reach;
	float HalfWidth;
	bool Contains(const FVector& Point) const;
};

UCLASS(Abstract)
class UNREALTPS_API ADungeonBoss : public ADuelBoss
{
	GENERATED_BODY()
public:
	ADungeonBoss();
	void BeginPlay() override;
	void Tick(float Dt) override;
	void GrantDeathRewards(AController* Credit) override;
	void Engage(ATPSCharacter* Hero);
	void ResetFight();
	int32 Stage() const { return CurrentStage; }
	bool IsEnraged() const override { return CurrentStage==3; }
	bool CanParry() const override;
	bool IsAimLocked() const override { return Phase==EGuardianPhase::Windup; }
	FString DisplayTitle() const override;
	FString GetPatternText() const override;
	float GetWarningProgress() const override;
	void SampleFinisher(float Time) override;
protected:
	void Configure(bool Stars);
private:
	friend class FDungeonJourneyStep;
	friend class FDungeonBossTest;
	void BeginObservation() override;
	void InterruptPattern(EGuardianPhase Next) override;
	void DuelMotion() override;
	void ClearMarks();
	void ShowMarks();
	void Pose(float Progress);
	void CastMove(EDungeonMove Next, int32 PulseIndex=0);
	void Resolve();
	void UpdateCrown();
	void RestorePivot();
	EDungeonMove NextMove() const;
	bool bStars=false;
	int32 CurrentStage=1;
	int32 Sequence=0;
	int32 Pulse=0;
	float Clock=0, CastDuration=0, BaseZ=0;
	FVector Home, Aim;
	EDungeonMove Move=EDungeonMove::MoltenFist;
	TArray<FDungeonZone> Zones;
	UPROPERTY() TObjectPtr<class UTPSLayeredAnimInstance> Motion;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Stun;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Recoil;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Burst;
	UPROPERTY() TObjectPtr<class UParticleSystem> HitFX;
	UPROPERTY() TObjectPtr<class UParticleSystem> StageFX;
	UPROPERTY() TObjectPtr<class USoundBase> Sound;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Marks;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Ink;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Crown;
};

UCLASS()
class UNREALTPS_API AEmberLord : public ADungeonBoss
{
	GENERATED_BODY()
public:
	AEmberLord();
};

UCLASS()
class UNREALTPS_API AStarJudge : public ADungeonBoss
{
	GENERATED_BODY()
public:
	AStarJudge();
};
