#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RPGEquipmentData.h"
#include "RPGGrowthData.generated.h"

UENUM(BlueprintType)
enum class ERPGStat : uint8 { Health, Melee, Ranged, Stamina };

USTRUCT(BlueprintType)
struct FRPGProfile
{
	GENERATED_BODY()
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Level = 1;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Experience = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 StatPoints = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 SkillPoints = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int64 Gold = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<int32> Investments = {0, 0, 0, 0};
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<int32> SkillRanks = {0, 0, 0, 0};
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FRPGEquipmentInstance> Equipment;
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<int32> Materials = {0, 0, 0};
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Herbs = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Potions = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Embers = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 StarCrystals = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 KillsWithoutGear = 0;
	// -1 = no contract. The selected slot is locked until the reward is collected.
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 HuntKills = -1;
	UPROPERTY(SaveGame, BlueprintReadOnly) ERPGEquipmentSlot HuntSlot = ERPGEquipmentSlot::Weapon;
	// 0: not accepted, 1: collecting, 2: reward claimed.
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 HerbQuestState = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) bool bRuinsGuardianDefeated = false;
};

USTRUCT(BlueprintType)
struct FRPGStatGrowth
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Base = 100;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float PerLevel = 10;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float PerPoint = 10;
	FRPGStatGrowth() = default;
	FRPGStatGrowth(float B, float L, float P) : Base(B), PerLevel(L), PerPoint(P) {}
};

UCLASS(BlueprintType)
class UNREALTPS_API URPGGrowthData : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", ClampMax="10000")) int32 MaxLevel = 50;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) int32 InitialExperience = 100;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) int32 ExperiencePerLevel = 50;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) int32 StatPointsPerLevel = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) int32 SkillPointsPerLevel = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRPGStatGrowth Health = FRPGStatGrowth(100, 10, 10);
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRPGStatGrowth Melee = FRPGStatGrowth(25, 2, 2);
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRPGStatGrowth Ranged = FRPGStatGrowth(20, 2, 2);
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRPGStatGrowth Stamina = FRPGStatGrowth(100, 5, 5);
	int32 RequiredExperience(int32 Level) const;
	float StatValue(ERPGStat Stat, const FRPGProfile& Profile) const;
	bool IsValidProfile(const FRPGProfile& Profile) const;
};
