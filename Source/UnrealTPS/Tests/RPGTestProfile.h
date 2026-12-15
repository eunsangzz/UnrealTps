#pragma once
#include "../RPG/RPGGrowthData.h"

// Reset the isolated test fixture without replacing its character identities.
inline FRPGProfile RPGTestFreshProfile(const FRPGProfile& Existing)
{
	FRPGProfile Fresh;
	Fresh.CharacterId = Existing.CharacterId;
	Fresh.bArcher = Existing.bArcher;
	for (const auto& Slot : Existing.OtherCharacters)
	{
		auto& Other = Fresh.OtherCharacters.AddDefaulted_GetRef();
		Other.CharacterId = Slot.CharacterId;
		Other.bArcher = Slot.bArcher;
	}
	return Fresh;
}
