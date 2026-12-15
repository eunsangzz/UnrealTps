#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RPGSkillData.generated.h"

UENUM(BlueprintType)
enum class ERPGSkill : uint8
{
	IceDash, FrostNova, IceBarrier, EternalWinter,
	MultiShot, PiercingShot, ExplosiveArrow, ArrowRain,
	Count UMETA(Hidden)
};

namespace RPGSkills
{
	inline constexpr int32 SlotCount = 4;
	inline constexpr ERPGSkill Sword[] = {ERPGSkill::IceDash, ERPGSkill::FrostNova, ERPGSkill::IceBarrier, ERPGSkill::EternalWinter};
	inline constexpr ERPGSkill Bow[] = {ERPGSkill::MultiShot, ERPGSkill::PiercingShot, ERPGSkill::ExplosiveArrow, ERPGSkill::ArrowRain};
	inline ERPGSkill ForSlot(bool Archer, int32 Slot)
	{
		return Slot >= 0 && Slot < SlotCount ? (Archer ? Bow[Slot] : Sword[Slot]) : ERPGSkill::Count;
	}
	inline int32 SlotOf(bool Archer, ERPGSkill Skill)
	{
		for (int32 Slot = 0; Slot < SlotCount; ++Slot)
			if (ForSlot(Archer, Slot) == Skill) return Slot;
		return INDEX_NONE;
	}
}

USTRUCT(BlueprintType)
struct FRPGSkillDefinition
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float DamageMultiplier = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float DamagePerRank = 0.3f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1")) float Cooldown = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float CooldownReductionPerRank = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float Range = 500.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1")) float CastDuration = 0.3f;
	float GetDamageMultiplier(int32 Rank) const { return DamageMultiplier + DamagePerRank * FMath::Clamp(Rank - 1, 0, 2); }
	float GetCooldown(int32 Rank) const { return FMath::Max(0.1f, Cooldown - CooldownReductionPerRank * FMath::Clamp(Rank - 1, 0, 2)); }
};

UCLASS(BlueprintType)
class UNREALTPS_API URPGSkillData : public UDataAsset
{
	GENERATED_BODY()
public:
	URPGSkillData();
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRPGSkillDefinition IceDash;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRPGSkillDefinition FrostNova;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRPGSkillDefinition IceBarrier;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRPGSkillDefinition EternalWinter;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1")) float BarrierSeconds = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1")) float WinterInterval = .75f;
	static constexpr int32 WinterPulses = 5;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Archer") FRPGSkillDefinition MultiShot;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Archer") FRPGSkillDefinition PiercingShot;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Archer") FRPGSkillDefinition ExplosiveArrow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Archer") FRPGSkillDefinition ArrowRain;
	static constexpr int32 RainPulses = 5;
	static constexpr float RainInterval = .6f;
	static constexpr float RainRadius = 480.f;
	static constexpr float BlastRadius = 320.f;
	float ShieldFraction(int32 Rank) const { return .3f + .1f * FMath::Clamp(Rank - 1, 0, 2); }
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="0.9")) float SlowFraction = 0.3f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float SlowDuration = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float FreezeDuration = 1.f;
	const FRPGSkillDefinition* Find(ERPGSkill Skill) const;
};
