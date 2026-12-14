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
	const FRPGProfile& GetProfileView() const { return Profile; }
	UFUNCTION(BlueprintPure) float GetStat(ERPGStat Stat) const;
	UFUNCTION(BlueprintPure) int32 GetRequiredExperience() const;
	UFUNCTION(BlueprintCallable) void GrantExperience(int32 Amount);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="RPG") TObjectPtr<URPGEquipmentData> EquipmentData;
	const URPGEquipmentData* GetEquipmentData() const;
	float GetEquipmentBonus(ERPGEquipmentSlot Slot, const FRPGEquipmentInstance* Replacement=nullptr) const;
	bool SellGear(class ARPGTownNPC* NPC, FGuid Id);
	bool BuyStone(ARPGTownNPC* NPC);
	bool BrewPotion(ARPGTownNPC* NPC);
	bool UsePotion();
	float PotionCooldown() const;
	bool ManageHunt(ARPGTownNPC* NPC, ERPGEquipmentSlot Slot);
	ERPGGrade GetNoticeGrade() const { return NoticeGrade; }
	bool GrantMaterial(ERPGMaterial Material, int32 Amount);
	bool CraftEquipment(ERPGEquipmentSlot Slot);
	bool EnhanceEquipment(FGuid Id);
	bool TemperEquipment(FGuid Id);
	bool SetEquipment(FGuid Id, bool Equip);
	bool CanChangeEquipment() const;
	bool CanUseBlacksmith() const;
	void MarkCombat();
	void Notify(const FString& Message, ERPGGrade Grade=ERPGGrade::Common);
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
	friend class ARuinsGuardian;
	friend class ADungeonSentinel;
	void GrantDungeonLoot(bool bStars, int32 Level, bool bElite);
	friend class AEnemyCharacter;
	bool GrantGuardianLoot();
	void GrantFieldVictory(int32 Level, int32 Experience, int64 Gold);
	void AddLoot(ERPGEquipmentSlot Slot, ERPGGrade Grade, bool bGuardian, const FString& Extra);
	bool CanTrade(ARPGTownNPC* NPC) const;
	double PotionReady = 0;
	ERPGGrade NoticeGrade = ERPGGrade::Common;
	double CombatUntil = -1;
	double NoticeUntil = -1;
	uint32 ActionSerial = 0;
	FString EquipmentNotice;
	bool ResolveEnhancement(FGuid Id, int32 Roll, bool bTemper=false);
	friend class FRPGEquipmentTest;
	friend class FRPGEquipmentVerify;
};
