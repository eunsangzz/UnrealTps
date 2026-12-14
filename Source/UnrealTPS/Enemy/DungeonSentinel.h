#pragma once
#include "CoreMinimal.h"
#include "EnemyCharacter.h"
#include "DungeonSentinel.generated.h"

enum class EDungeonCast : uint8 { Fault, Quake, Starfall, Fan };

UCLASS()
class UNREALTPS_API ADungeonSentinel : public AEnemyCharacter
{
	GENERATED_BODY()
public:
	ADungeonSentinel();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GrantDeathRewards(AController* Credit) override;
	void Setup(int32 Level, int32 Index, bool bFinal);
	void Engage();
	void ResetFight();
	bool IsElite() const { return bElite; }
	bool IsCasting() const { return Windup>0.f; }
	EDungeonCast CurrentPattern() const { return CastType; }
	FString Title() const;
	FString Warning() const;
	static bool InPattern(EDungeonCast Pattern, FVector Delta, FVector Facing, bool Elite);
protected:
	bool bCaster=false;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> Alternate;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> Fallen;
private:
	void StartCast(class ATPSCharacter* Player);
	void Strike(ATPSCharacter* Player);
	void ShowWarning(float Progress);
	void HideWarning();
	FVector Home;
	FVector Origin;
	FVector Aim;
	EDungeonCast CastType=EDungeonCast::Fault;
	bool bActive=false;
	bool bElite=false;
	bool bPaid=false;
	int32 Sequence=0;
	int32 Order=0;
	float HoverBase=0.f;
	float Windup=0.f;
	float CastLength=0.f;
	float Rest=0.f;
	float Recovery=0.f;
	UPROPERTY() TObjectPtr<class UTPSLayeredAnimInstance> Motion;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Marks;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Inks;
	UPROPERTY() TObjectPtr<class UParticleSystem> Spark;
	UPROPERTY() TObjectPtr<class USoundBase> Impact;
};

UCLASS()
class UNREALTPS_API AStarOracle : public ADungeonSentinel
{
	GENERATED_BODY()
public:
	AStarOracle();
};
