#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RPGGrowthData.h"
#include "RPGSkillData.h"
#include "RPGProgressionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FRPGProgressionChanged);

UCLASS(ClassGroup=(RPG), meta=(BlueprintSpawnableComponent))
class UNREALTPS_API URPGProgressionComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	URPGProgressionComponent();
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="RPG") TObjectPtr<URPGGrowthData> GrowthData;
	UPROPERTY(BlueprintAssignable) FRPGProgressionChanged OnProgressionChanged;
	UFUNCTION(BlueprintPure) FRPGProfile GetProfile() const { return Profile; }
	UFUNCTION(BlueprintPure) float GetStat(ERPGStat Stat) const;
	UFUNCTION(BlueprintPure) int32 GetRequiredExperience() const;
	UFUNCTION(BlueprintCallable) void GrantExperience(int32 Amount);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="RPG") TObjectPtr<URPGEquipmentData> EquipmentData;
	const URPGEquipmentData* GetEquipmentData() const;
	float GetEquipmentBonus(ERPGEquipmentSlot Slot) const;
	bool GrantMaterial(ERPGMaterial Material, int32 Amount);
	bool CraftEquipment(ERPGEquipmentSlot Slot);
	bool EnhanceEquipment(FGuid Id);
	bool SetEquipment(FGuid Id, bool Equip);
	bool CanChangeEquipment() const;
	bool CanUseBlacksmith() const;
	void MarkCombat();
	void Notify(const FString& Message);
	FString GetEquipmentNotice() const;
	uint32 GetActionSerial() const { return ActionSerial; }
	UFUNCTION(BlueprintCallable) void GrantGold(int64 Amount);
	UFUNCTION(BlueprintCallable) void GrantRewards(int32 Experience, int64 Gold);
	UFUNCTION(BlueprintCallable) bool InvestStat(ERPGStat Stat);
	UFUNCTION(BlueprintCallable) bool LearnOrUpgradeSkill(ERPGSkill Skill);
	UFUNCTION(BlueprintPure) int32 GetSkillRank(ERPGSkill Skill) const;
	const URPGGrowthData* GetGrowthData() const;
	bool RestoreProfile(const FRPGProfile& Saved);
	bool GatherHerb();
	bool AcceptHerbQuest();
	bool CompleteHerbQuest();
	bool GrantGuardianVictory();
protected:
	virtual void BeginPlay() override;
private:
	UPROPERTY() FRPGProfile Profile;
	void Commit();
	double CombatUntil = -1;
	double NoticeUntil = -1;
	uint32 ActionSerial = 0;
	FString EquipmentNotice;
	bool ResolveEnhancement(FGuid Id, int32 Roll);
	friend class FRPGEquipmentTest;
	friend class FRPGEquipmentVerify;
};
