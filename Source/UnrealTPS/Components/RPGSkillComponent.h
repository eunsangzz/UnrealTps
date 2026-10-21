#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "../RPG/RPGSkillData.h"
#include "RPGSkillComponent.generated.h"

UCLASS(ClassGroup=(RPG), meta=(BlueprintSpawnableComponent))
class UNREALTPS_API URPGSkillComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	URPGSkillComponent();
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<URPGSkillData> SkillData;
	UFUNCTION(BlueprintCallable) bool TryActivateSlot(int32 Slot);
	UFUNCTION(BlueprintPure) float GetCooldownRemaining(ERPGSkill Skill) const;
	UFUNCTION(BlueprintPure) bool IsCasting() const { return bCasting; }
	const URPGSkillData* GetSkillData() const;
	const FString& GetLastNotice() const { return LastNotice; }
	float GetNoticeRemaining() const;
	void UpdateSkill(float DeltaTime);
	void CancelSkill();
protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> DashAnimation;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> NovaAnimation;
	UPROPERTY() TObjectPtr<class UParticleSystem> DashEffect;
	UPROPERTY() TObjectPtr<class UParticleSystem> NovaEffect;
	UPROPERTY() TObjectPtr<class UParticleSystemComponent> ActiveEffect;
	TSet<TWeakObjectPtr<AActor>> HitActors;
	TArray<double> CooldownEnds = {0, 0};
	ERPGSkill ActiveSkill = ERPGSkill::IceDash;
	FVector DashDirection = FVector::ForwardVector;
	float Elapsed = 0;
	float Duration = 0;
	float Range = 0;
	float Damage = 0;
	bool bCasting = false;
	bool bNovaReleased = false;
	FString LastNotice;
	double NoticeEnds = 0;
	void HitEnemies(const FVector& Start, const FVector& End, float Radius);
	bool Reject(const FString& Reason);
};
