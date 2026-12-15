#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../RPG/RPGSkillData.h"
#include "SparrowArrow.generated.h"

UCLASS(Transient, NotBlueprintable)
class ASparrowArrow : public AActor
{
	GENERATED_BODY()
public:
	ASparrowArrow();
	static FVector AimPoint(class ATPSCharacter* Hero, FVector Start, float Range);
	void LaunchSkill(ERPGSkill Skill, float Damage, float Range);
	void Launch(bool bHeavy, bool bComboEnd, float Power);
	virtual void Tick(float DeltaSeconds) override;
private:
	UPROPERTY() TObjectPtr<class UParticleSystemComponent> Trail;
	UPROPERTY() TObjectPtr<class UParticleSystem> Impact;
	UPROPERTY() TObjectPtr<class UParticleSystem> Release;
	ERPGSkill Source = ERPGSkill::Count;
	TArray<TWeakObjectPtr<AActor>> Pierced;
	float Remaining = 3200.f;
	float Attack = 0.f;
	bool bCharged = false;
	bool bThird = false;
};
