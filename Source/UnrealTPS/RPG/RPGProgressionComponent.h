#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RPGGrowthData.h"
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
	UFUNCTION(BlueprintCallable) void GrantGold(int64 Amount);
	UFUNCTION(BlueprintCallable) void GrantRewards(int32 Experience, int64 Gold);
	UFUNCTION(BlueprintCallable) bool InvestStat(ERPGStat Stat);
	const URPGGrowthData* GetGrowthData() const;
	bool RestoreProfile(const FRPGProfile& Saved);
protected:
	virtual void BeginPlay() override;
private:
	UPROPERTY() FRPGProfile Profile;
	void Commit();
};
