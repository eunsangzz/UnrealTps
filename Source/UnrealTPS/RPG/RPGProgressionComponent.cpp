#include "RPGProgressionComponent.h"
#include "RPGSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "UObject/ConstructorHelpers.h"

URPGProgressionComponent::URPGProgressionComponent()
{
	static ConstructorHelpers::FObjectFinder<URPGGrowthData> DefaultGrowth(TEXT("/Game/RPG/DA_RPGGrowth.DA_RPGGrowth"));
	GrowthData = DefaultGrowth.Object;
}

const URPGGrowthData* URPGProgressionComponent::GetGrowthData() const
{
	return GrowthData ? GrowthData.Get() : GetDefault<URPGGrowthData>();
}

void URPGProgressionComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->HasAuthority() && GetWorld()->GetNetMode() == NM_Standalone)
		if (UGameInstance* GI = GetWorld()->GetGameInstance())
			if (URPGSaveSubsystem* Save = GI->GetSubsystem<URPGSaveSubsystem>()) Save->LoadInto(this);
}

float URPGProgressionComponent::GetStat(ERPGStat Stat) const { return GetGrowthData()->StatValue(Stat, Profile); }
int32 URPGProgressionComponent::GetRequiredExperience() const { return GetGrowthData()->RequiredExperience(Profile.Level); }
void URPGProgressionComponent::GrantExperience(int32 Amount) { GrantRewards(Amount, 0); }
void URPGProgressionComponent::GrantGold(int64 Amount) { GrantRewards(0, Amount); }

void URPGProgressionComponent::GrantRewards(int32 Experience, int64 Gold)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Experience < 0 || Gold < 0 || (Experience == 0 && Gold == 0)) return;
	const URPGGrowthData* Data = GetGrowthData();
	Profile.Gold += FMath::Min(Gold, MAX_int64 - Profile.Gold);
	int64 Total = int64(Profile.Experience) + Experience;
	while (Profile.Level < Data->MaxLevel && Total >= GetRequiredExperience())
	{
		Total -= GetRequiredExperience();
		++Profile.Level;
		Profile.StatPoints = int32(FMath::Min<int64>(MAX_int32, int64(Profile.StatPoints) + Data->StatPointsPerLevel));
		Profile.SkillPoints = int32(FMath::Min<int64>(MAX_int32, int64(Profile.SkillPoints) + Data->SkillPointsPerLevel));
	}
	Profile.Experience = Profile.Level >= Data->MaxLevel ? 0 : int32(Total);
	Commit();
}

bool URPGProgressionComponent::InvestStat(ERPGStat Stat)
{
	const int32 Index = static_cast<int32>(Stat);
	if (!GetOwner() || !GetOwner()->HasAuthority() || Profile.StatPoints <= 0 || Index > 3 || !Profile.Investments.IsValidIndex(Index)) return false;
	--Profile.StatPoints;
	++Profile.Investments[Index];
	Commit();
	return true;
}

bool URPGProgressionComponent::RestoreProfile(const FRPGProfile& Saved)
{
	if (!GetGrowthData()->IsValidProfile(Saved)) return false;
	Profile = Saved;
	OnProgressionChanged.Broadcast();
	return true;
}

void URPGProgressionComponent::Commit()
{
	OnProgressionChanged.Broadcast();
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Standalone)
		if (UGameInstance* GI = GetWorld()->GetGameInstance())
			if (URPGSaveSubsystem* Save = GI->GetSubsystem<URPGSaveSubsystem>()) Save->SaveProfile(Profile);
}
