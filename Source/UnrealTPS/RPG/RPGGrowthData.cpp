#include "RPGGrowthData.h"
#include "RPGSkillData.h"

int32 URPGGrowthData::RequiredExperience(int32 Level) const
{
	return Level >= MaxLevel ? 0 : static_cast<int32>(FMath::Clamp<int64>(
		int64(InitialExperience) + int64(FMath::Max(0, Level - 1)) * ExperiencePerLevel, 1, MAX_int32));
}

FRPGProfile FRPGProfile::NewGame()
{
	FRPGProfile Profile;
	Profile.ImportLegacyCharacters();
	return Profile;
}

void FRPGProfile::ImportLegacyCharacters()
{
	CharacterId = FGuid::NewGuid();
	OtherCharacters.Reset();
	auto& Other = OtherCharacters.AddDefaulted_GetRef();
	static_cast<FRPGClassProgress&>(Other) = MoveTemp(InactiveClass);
	Other.bArcher = !bArcher;
	Other.CharacterId = FGuid::NewGuid();
	InactiveClass = FRPGClassProgress();
}

const FRPGCharacterSlot* FRPGProfile::FindCharacter(FGuid Id) const
{
	if (!Id.IsValid()) return nullptr;
	if (Id == CharacterId) return this;
	return OtherCharacters.FindByPredicate([Id](const auto& Slot){ return Slot.CharacterId == Id; });
}

bool FRPGProfile::SelectCharacter(FGuid Id)
{
	if (!Id.IsValid()) return false;
	if (Id == CharacterId) return true;
	for (auto& Slot : OtherCharacters)
	{
		if (Slot.CharacterId != Id) continue;
		Swap(static_cast<FRPGCharacterSlot&>(*this), Slot);
		return true;
	}
	return false;
}

TArray<const FRPGCharacterSlot*> FRPGProfile::Roster() const
{
	TArray<const FRPGCharacterSlot*> Cards = { this };
	for (const auto& Slot : OtherCharacters) Cards.Add(&Slot);
	// Keep Aurora on the left, independent of which slot was last played.
	Cards.Sort([](const FRPGCharacterSlot& A, const FRPGCharacterSlot& B)
	{
		return A.bArcher != B.bArcher ? !A.bArcher : A.CharacterId < B.CharacterId;
	});
	return Cards;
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
	if (!(P.TownsVisited & 1) || P.TownsVisited>7) return false;
	TSet<FName> Keys;
	for (FName Id : P.OpenedTreasures)
	{
		if (Id.IsNone() || Keys.Contains(Id)) return false;
		Keys.Add(Id);
	}
	if (P.CanyonKills>3 || P.GroveKills>3 || P.TrailClears>15 || P.Orders>15 || (P.OrdersReady & ~P.Orders)
		|| (!P.bTrailAccepted && (P.CanyonKills || P.GroveKills || P.TrailClears))
		|| (P.bTrailRewarded && !P.TrailReady())) return false;
	if (P.Embers < 0 || P.StarCrystals < 0) return false;
	if (P.Potions < 0 || P.Potions > URPGEquipmentData::PotionLimit || P.HuntKills < -1 ||
		P.HuntKills > URPGEquipmentData::ContractGoal || uint8(P.HuntSlot)>2) return false;
	if (P.Herbs < 0 || P.Herbs > 999 || P.HerbQuestState < 0 || P.HerbQuestState > 2) return false;
	if (P.Gold < 0) return false;
	auto ValidClass = [&](const FRPGClassProgress& Class)
	{
		if (Class.LastTown > 2 || !(P.TownsVisited & (1 << Class.LastTown))) return false;
		if (!URPGEquipmentData::IsValidInventory(Class.Equipment, P.Materials)) return false;
		if (Class.KillsWithoutGear < 0 || Class.KillsWithoutGear >= URPGEquipmentData::GuaranteedKill) return false;
		if (Class.Level < 1 || Class.Level > MaxLevel || Class.Experience < 0 || Class.StatPoints < 0 || Class.SkillPoints < 0 || Class.Investments.Num() != 4) return false;
		if (Class.Level == MaxLevel ? Class.Experience != 0 : Class.Experience >= RequiredExperience(Class.Level)) return false;
		int64 Spent = Class.StatPoints;
		for (int32 Points : Class.Investments) { if (Points < 0) return false; Spent += Points; }
		if (Class.SkillRanks.Num() != RPGSkills::SlotCount) return false;
		int64 SpentSkills = Class.SkillPoints;
		for (int32 Rank : Class.SkillRanks) { if (Rank < 0 || Rank > 3) return false; SpentSkills += Rank; }
		return Spent == int64(Class.Level - 1) * StatPointsPerLevel && SpentSkills == int64(Class.Level - 1) * SkillPointsPerLevel;
	};
	// The two launch characters must both be present before enabling selection.
	if (P.OtherCharacters.Num() != 1 || P.OtherCharacters[0].bArcher == P.bArcher) return false;
	if (P.StorageRevision < 0 || !URPGEquipmentData::IsValidInventory(P.SharedStorage,P.Materials)) return false;
	TSet<FGuid> Characters, Equipment;
	for (const auto& Item : P.SharedStorage)
	{
		if (Item.bEquipped) return false;
		Equipment.Add(Item.Id);
	}
	for (const auto* Slot : P.Roster())
	{
		if (!Slot->CharacterId.IsValid() || Characters.Contains(Slot->CharacterId) || !ValidClass(*Slot)) return false;
		Characters.Add(Slot->CharacterId);
		for (const auto& Item : Slot->Equipment)
		{
			if (Equipment.Contains(Item.Id)) return false;
			Equipment.Add(Item.Id);
		}
	}
	return true;
}
