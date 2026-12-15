#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RPGEquipmentData.generated.h"

UENUM(BlueprintType)
enum class ERPGEquipmentSlot : uint8 { Weapon, Armor, Boots };
UENUM(BlueprintType)
enum class ERPGMaterial : uint8 { Ore, Stone, Core };

UENUM(BlueprintType)
enum class ERPGGrade : uint8 { Common, Fine, Rare, Epic, Legendary };

UENUM(BlueprintType)
enum class ERPGSpecialOption : uint8 { None, EmberBurst, StarReflux };

USTRUCT(BlueprintType)
struct FRPGEquipmentInstance
{
 GENERATED_BODY()
 UPROPERTY(SaveGame, BlueprintReadOnly) FGuid Id;
 UPROPERTY(SaveGame, BlueprintReadOnly) ERPGEquipmentSlot Slot = ERPGEquipmentSlot::Weapon;
 UPROPERTY(SaveGame, BlueprintReadOnly) int32 Enhancement = 0;
 UPROPERTY(SaveGame, BlueprintReadOnly) ERPGGrade Grade = ERPGGrade::Common;
 // Graded items have one secondary stat, selected once when awarded.
 UPROPERTY(SaveGame, BlueprintReadOnly) ERPGEquipmentSlot Secondary = ERPGEquipmentSlot::Weapon;
 UPROPERTY(SaveGame, BlueprintReadOnly) bool bGuardian = false;
 UPROPERTY(SaveGame, BlueprintReadOnly) ERPGSpecialOption Special = ERPGSpecialOption::None;
 UPROPERTY(SaveGame, BlueprintReadOnly) int32 Failures = 0;
 UPROPERTY(SaveGame, BlueprintReadOnly) bool bEquipped = false;
};

UCLASS(BlueprintType)
class UNREALTPS_API URPGEquipmentData : public UDataAsset
{
 GENERATED_BODY()
public:
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float WeaponBase = 5;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float WeaponPerLevel = 2;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float ArmorBase = 10;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float ArmorPerLevel = 3;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float BootsBase = .03f;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float BootsPerLevel = .007f;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats") float BootsCap = .1f;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crafting", meta=(ClampMin="1")) int32 OreCost = 10;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mining", meta=(ClampMin="1")) int32 OreYield = 2;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mining", meta=(ClampMin="0.1")) float MiningSeconds = 3;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mining", meta=(ClampMin="1")) float RespawnSeconds = 60;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drops", meta=(ClampMin="0", ClampMax="100")) int32 StoneDropPercent = 50;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drops", meta=(ClampMin="0", ClampMax="100")) int32 CoreDropPercent = 30;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enhancement", meta=(ClampMin="1")) int32 StonesPerTargetLevel = 1;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enhancement", meta=(ClampMin="1")) int32 FinalCoreCost = 1;
 float Bonus(ERPGEquipmentSlot Slot, int32 Level) const;
 float ItemBonus(const FRPGEquipmentInstance& Item, ERPGEquipmentSlot Stat, int32 Plus=0) const;
 static FString GradeName(ERPGGrade Grade);
 static FLinearColor GradeColor(ERPGGrade Grade);
 static FString ItemName(const FRPGEquipmentInstance& Item);
 FString ItemStats(const FRPGEquipmentInstance& Item) const;
 static int32 SalePrice(const FRPGEquipmentInstance& Item);
 static ERPGGrade RollGrade(int32 Level, bool bGuardian, int32 Roll);
 static constexpr int32 GuaranteedKill = 4;
 static constexpr int32 ContractGoal = 5;
 static constexpr int32 PotionLimit = 10;
 static constexpr int32 StonePrice = 40;
 static constexpr int32 BrewPrice = 15;
 // Alternative to the normal probability roll. Costs are based on the target rank.
 static int32 EmberCost(int32 Target) { return Target>=4 && Target<=6 ? Target-1 : Target==10 ? 6 : 0; }
 static int32 StarCost(int32 Target) { return Target>=7 && Target<=9 ? Target-4 : Target==10 ? 6 : 0; }
 static int32 Chance(const FRPGEquipmentInstance& Item);
 static bool IsValidInventory(const TArray<FRPGEquipmentInstance>& Items, const TArray<int32>& Materials);
 static FString SlotName(ERPGEquipmentSlot Slot);
 static FString MaterialName(ERPGMaterial Material);
};
