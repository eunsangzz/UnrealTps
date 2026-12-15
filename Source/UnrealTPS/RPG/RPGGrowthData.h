#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RPGEquipmentData.h"
#include "RPGGrowthData.generated.h"

UENUM(BlueprintType)
enum class ERPGStat : uint8 { Health, Melee, Ranged, Stamina };

// These values are also stable bit positions in the save profile.
UENUM(BlueprintType)
enum class ERPGExpedition : uint8 { CinderPit=0, EmberMine=1, MoonVault=2, StarSanctum=3 };

USTRUCT(BlueprintType)
struct FRPGClassProgress
{
	GENERATED_BODY()
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Level = 1;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Experience = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 StatPoints = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 SkillPoints = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<int32> Investments = {0, 0, 0, 0};
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<int32> SkillRanks = {0, 0, 0, 0};
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FRPGEquipmentInstance> Equipment;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 KillsWithoutGear = 0;
	// Same stable indices as TownsVisited and ARPGWorldGameMode::TownLevel.
	UPROPERTY(SaveGame, BlueprintReadOnly) uint8 LastTown = 0;
};

USTRUCT(BlueprintType)
struct FRPGCharacterSlot : public FRPGClassProgress
{
	GENERATED_BODY()
	UPROPERTY(SaveGame, BlueprintReadOnly) FGuid CharacterId;
	UPROPERTY(SaveGame, BlueprintReadOnly) bool bArcher = false;
};

// The selected slot is the base of the gameplay profile. Moving a slot never
// moves the account fields below, and there is only one copy of each inventory.
USTRUCT(BlueprintType)
struct FRPGProfile : public FRPGCharacterSlot
{
	GENERATED_BODY()
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FRPGCharacterSlot> OtherCharacters;
	// Only read during migration. Keep the original name for UE tagged saves.
	UPROPERTY(SaveGame) FRPGClassProgress InactiveClass;
	static FRPGProfile NewGame();
	void ImportLegacyCharacters();
	const FRPGCharacterSlot* FindCharacter(FGuid Id) const;
	bool SelectCharacter(FGuid Id);
	TArray<const FRPGCharacterSlot*> Roster() const;

	// Shared by the roster. The revision rejects late saves even after a round trip.
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FRPGEquipmentInstance> SharedStorage;
	UPROPERTY(SaveGame) int64 StorageRevision = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int64 Gold = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<int32> Materials = {0, 0, 0};
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Herbs = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Potions = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Embers = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 StarCrystals = 0;
	// -1 = no contract. The selected slot is locked until the reward is collected.
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 HuntKills = -1;
	UPROPERTY(SaveGame, BlueprintReadOnly) ERPGEquipmentSlot HuntSlot = ERPGEquipmentSlot::Weapon;
	// 0: not accepted, 1: collecting, 2: reward claimed.
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 HerbQuestState = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) bool bRuinsGuardianDefeated = false;
	UPROPERTY(SaveGame, BlueprintReadOnly) bool bTrailAccepted = false;
	UPROPERTY(SaveGame, BlueprintReadOnly) bool bTrailRewarded = false;
	UPROPERTY(SaveGame, BlueprintReadOnly) uint8 CanyonKills = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) uint8 GroveKills = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) uint8 TrailClears = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) uint8 Orders = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) uint8 OrdersReady = 0;
	// Town bits: Windwood, Hearth, Moonwell. Chest IDs are stable across map rebuilds.
	UPROPERTY(SaveGame, BlueprintReadOnly) uint8 TownsVisited = 1;
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FName> OpenedTreasures;
	bool TrailReady() const { return CanyonKills==3 && GroveKills==3 && TrailClears==15; }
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
