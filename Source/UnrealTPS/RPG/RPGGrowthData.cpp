#include "RPGGrowthData.h"

int32 URPGGrowthData::RequiredExperience(int32 Level) const
{
	return Level >= MaxLevel ? 0 : static_cast<int32>(FMath::Clamp<int64>(
		int64(InitialExperience) + int64(FMath::Max(0, Level - 1)) * ExperiencePerLevel, 1, MAX_int32));
}

float URPGGrowthData::StatValue(ERPGStat Stat, const FRPGProfile& Profile) const
{
	const int32 Index = static_cast<int32>(Stat);
	if (!Profile.Investments.IsValidIndex(Index) || Index > 3) return 0;
	const FRPGStatGrowth* Values[] = {&Health, &Melee, &Ranged, &Stamina};
	const FRPGStatGrowth& Value = *Values[Index];
	return FMath::Max(0.f, Value.Base + Value.PerLevel * (Profile.Level - 1) + Value.PerPoint * Profile.Investments[Index]);
}

bool URPGGrowthData::IsValidProfile(const FRPGProfile& P) const
{
	if (P.Level < 1 || P.Level > MaxLevel || P.Experience < 0 || P.StatPoints < 0 || P.SkillPoints < 0 || P.Gold < 0 || P.Investments.Num() != 4) return false;
	if (P.Level == MaxLevel ? P.Experience != 0 : P.Experience >= RequiredExperience(P.Level)) return false;
	int64 Spent = P.StatPoints;
	for (int32 Points : P.Investments) { if (Points < 0) return false; Spent += Points; }
	return Spent == int64(P.Level - 1) * StatPointsPerLevel && P.SkillPoints == int64(P.Level - 1) * SkillPointsPerLevel;
}
