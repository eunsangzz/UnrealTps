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
	bool ReduceActiveCooldowns(double Seconds);
	void ClearPersistentEffects();
	void OnClassChanged();
	void ArrowBlast(FVector Center, float Amount);
	float AbsorbDamage(float Amount);
	UFUNCTION(BlueprintPure) float GetShield() const { return Shield; }
	float GetShieldRemaining() const { return ShieldRemaining; }
	bool IsWinterActive() const { return WinterLeft > 0; }
protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> DashAnimation;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> NovaAnimation;
	UPROPERTY() TObjectPtr<class UParticleSystem> DashEffect;
	UPROPERTY() TObjectPtr<class UParticleSystem> NovaEffect;
	UPROPERTY() TObjectPtr<class UParticleSystemComponent> ActiveEffect;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> BarrierAnimation;
	UPROPERTY() TObjectPtr<class UAnimSequenceBase> WinterAnimation;
	UPROPERTY() TObjectPtr<class UMaterialInterface> IceMaterial;
	UPROPERTY() TObjectPtr<class UStaticMesh> ShellMesh;
	UPROPERTY() TObjectPtr<class UStaticMesh> FloorMesh;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> ShieldAura;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> ShieldMaterial;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> SnowLayers;
	class UStaticMeshComponent* MakeLayer(FVector Center, float Radius, int32 Layer);
	void EndStorm();
	TSet<TWeakObjectPtr<AActor>> HitActors;
	float Shield = 0;
	float ShieldRemaining = 0;
	float WinterDamage = 0;
	float NextPulse = 0;
	int32 WinterLeft = 0;
	FVector WinterCenter = FVector::ZeroVector;
	void UpdateWinter(float Step);
	void EndBarrier();
	friend class FRPGSpecialTest;
	TArray<double> CooldownEnds = {0, 0, 0, 0};
	TArray<double> InactiveCooldowns = {0, 0, 0, 0};
	UPROPERTY() TObjectPtr<UParticleSystem> RainEffect;
	UPROPERTY() TObjectPtr<UParticleSystem> BlastEffect;
	UPROPERTY() TObjectPtr<UParticleSystemComponent> RainVisual;
	FVector RainCenter = FVector::ZeroVector;
	int32 RainLeft = 0;
	float RainDamage = 0;
	float RainDelay = 0;
	void UpdateRain(float Step);
	void EndRain();
	void ReleaseArcherSkill(class ATPSCharacter* Player);
	ERPGSkill ActiveSkill = ERPGSkill::IceDash;
	FVector DashDirection = FVector::ForwardVector;
	float Elapsed = 0;
	float Duration = 0;
	float Range = 0;
	float Damage = 0;
	bool bCasting = false;
	bool bReleased = false;
	FString LastNotice;
	double NoticeEnds = 0;
	void HitEnemies(const FVector& Start, const FVector& End, float Radius, ERPGSkill Source, float Amount);
	bool Reject(const FString& Reason);
};
