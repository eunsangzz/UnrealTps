#include "RPGProgressionComponent.h"
#include "RPGPlayerController.h"
#include "../World/RPGTownNPC.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Components/RPGSkillComponent.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

void URPGProgressionComponent::AddLoot(ERPGEquipmentSlot Slot, ERPGGrade Grade, bool bGuardian, const FString& Extra, ERPGSpecialOption Special)
{
	FRPGEquipmentInstance Item;
	Item.Id = FGuid::NewGuid();
	Item.Slot = Slot;
	Item.Grade = Grade;
	Item.bGuardian = bGuardian;
	Item.Special = Special;
	if (Grade != ERPGGrade::Common)
		Item.Secondary = ERPGEquipmentSlot((int32(Slot)+1+FMath::RandHelper(2))%3);
	Profile.Equipment.Add(Item);
	Notify(URPGEquipmentData::ItemName(Item) + TEXT(" 획득") + Extra, Grade);
}

void URPGProgressionComponent::GrantFieldVictory(int32 Level, int32 Experience, int64 Gold)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return;
	if (Profile.bTrailAccepted && !Profile.bTrailRewarded)
	{
		const FString Map = GetWorld()->GetMapName();
		if (Map.EndsWith(TEXT("RPG_EmberCanyon")) && Profile.CanyonKills<3) ++Profile.CanyonKills;
		if (Map.EndsWith(TEXT("RPG_StarGrove")) && Profile.GroveKills<3) ++Profile.GroveKills;
	}
	const bool bStone = FMath::RandHelper(100)<GetEquipmentData()->StoneDropPercent && Profile.Materials[1]<MAX_int32;
	if (bStone) ++Profile.Materials[1];
	FString Extra = bStone ? TEXT("강화석 +1") : TEXT("");
	if (Profile.HuntKills>=0 && Profile.HuntKills<URPGEquipmentData::ContractGoal)
	{
		++Profile.HuntKills;
		if (Profile.HuntKills==URPGEquipmentData::ContractGoal)
		{
			if (!Extra.IsEmpty()) Extra += TEXT("  ·  ");
			Extra += TEXT("의뢰 달성! 카일에게 복귀");
		}
	}
	// Field kills, loot, contract progress and XP share one save write.
	if (++Profile.KillsWithoutGear >= URPGEquipmentData::GuaranteedKill || FMath::RandHelper(100)<(Level>=4 ? 40 : 25))
	{
		Profile.KillsWithoutGear = 0;
		const auto Grade = URPGEquipmentData::RollGrade(Level,false,FMath::RandHelper(100));
		AddLoot(ERPGEquipmentSlot(FMath::RandHelper(3)),Grade,false,Extra.IsEmpty() ? Extra : TEXT("  ·  ")+Extra);
	}
	else if (!Extra.IsEmpty()) Notify(Extra);
	if (Experience>0 || Gold>0) GrantRewards(FMath::Max(0,Experience),FMath::Max<int64>(0,Gold));
	else Commit();
}

bool URPGProgressionComponent::CanTrade(ARPGTownNPC* NPC) const
{
	const auto* State = Cast<APlayerState>(GetOwner());
	auto* Pawn = State ? State->GetPawn() : nullptr;
	auto* PC = Pawn ? Cast<ARPGPlayerController>(Pawn->GetController()) : nullptr;
	return PC && IsValid(NPC) && PC->GetTownService()==NPC && NPC->CanInteract_Implementation(Pawn) && CanChangeEquipment();
}

bool URPGProgressionComponent::SellGear(ARPGTownNPC* NPC, FGuid Id)
{
	if (!CanTrade(NPC) || NPC->Service!=ERPGTownRole::Merchant) return false;
	const int32 Index = Profile.Equipment.IndexOfByPredicate([Id](const auto& Item){ return Id == Item.Id; });
	if (Index==INDEX_NONE || Profile.Equipment[Index].bEquipped) return false;
	const int32 Price = URPGEquipmentData::SalePrice(Profile.Equipment[Index]);
	if (Profile.Gold>MAX_int64-Price) { Notify(TEXT("골드 보유 한도에 도달했습니다.")); return false; }
	Notify(FString::Printf(TEXT("%s 판매  ·  골드 +%d"), *URPGEquipmentData::ItemName(Profile.Equipment[Index]),Price));
	Profile.Equipment.RemoveAt(Index);
	Profile.Gold += Price;
	Commit();
	return true;
}
bool URPGProgressionComponent::BuyStone(ARPGTownNPC* NPC)
{
	if (!CanTrade(NPC) || NPC->Service!=ERPGTownRole::Merchant) return false;
	if (Profile.Gold<URPGEquipmentData::StonePrice || Profile.Materials[1]==MAX_int32)
	{ Notify(TEXT("골드와 강화석 보유량을 확인하세요.")); return false; }
	Profile.Gold -= URPGEquipmentData::StonePrice;
	++Profile.Materials[1];
	Notify(TEXT("강화석 1개를 구매했습니다."));
	Commit();
	return true;
}
bool URPGProgressionComponent::BrewPotion(ARPGTownNPC* NPC)
{
	if (!CanTrade(NPC) || NPC->Service!=ERPGTownRole::Alchemist) return false;
	if (Profile.Potions>=URPGEquipmentData::PotionLimit) { Notify(TEXT("물약 가방이 가득 찼습니다.")); return false; }
	if (Profile.Gold<URPGEquipmentData::BrewPrice || !Profile.Herbs)
	{ Notify(TEXT("약초와 골드가 부족합니다.")); return false; }
	Profile.Gold -= URPGEquipmentData::BrewPrice;
	--Profile.Herbs;
	++Profile.Potions;
	Notify(TEXT("회복 물약 +1  ·  Q로 사용"));
	Commit();
	return true;
}
float URPGProgressionComponent::PotionCooldown() const
{
	return GetWorld() ? float(FMath::Max(0.,PotionReady-GetWorld()->GetTimeSeconds())) : 0.f;
}
bool URPGProgressionComponent::UsePotion()
{
	auto* State = Cast<APlayerState>(GetOwner());
	auto* Player = State ? Cast<ATPSCharacter>(State->GetPawn()) : nullptr;
	auto* PC = Player ? Cast<ARPGPlayerController>(Player->GetController()) : nullptr;
	if (!PC || !State->HasAuthority() || Player->IsDead() || Player->GetSkills()->IsCasting()
		|| PC->HasAnyRPGMenu() || UGameplayStatics::IsGamePaused(this)) return false;
	if (Profile.Potions==0) { Notify(TEXT("세라에게 조제하거나 작은 마을의 약사에게 구입하세요.")); return false; }
	if (PotionCooldown()>0) return false;
	auto* HP = Player->GetHealthComponent();
	const float Restored = HP->Heal(HP->GetMaxHealth()*.35f);
	if (Restored<=0) { Notify(TEXT("체력이 가득 찼습니다.")); return false; }
	--Profile.Potions;
	PotionReady = GetWorld()->GetTimeSeconds()+12;
	Notify(FString::Printf(TEXT("회복 물약  ·  체력 +%.0f"),Restored));
	Commit();
	return true;
}
bool URPGProgressionComponent::ManageHunt(ARPGTownNPC* NPC, ERPGEquipmentSlot Slot)
{
	if (!CanTrade(NPC) || NPC->Service!=ERPGTownRole::Ranger || uint8(Slot)>2) return false;
	if (Profile.HuntKills<0)
	{
		Profile.HuntSlot = Slot;
		Profile.HuntKills = 0;
		Notify(TEXT("사냥 의뢰 수락  ·  필드에서 적을 처치하세요."));
	}
	else
	{
		if (Profile.HuntKills!=URPGEquipmentData::ContractGoal || Profile.HuntSlot!=Slot) return false;
		Profile.HuntKills = -1;
		AddLoot(Slot,ERPGGrade::Rare,false,TEXT("  ·  의뢰 보상"));
	}
	Commit();
	return true;
}

bool URPGProgressionComponent::BuyPotion(ARPGTownNPC* NPC)
{
	if (!CanTrade(NPC) || NPC->Service!=ERPGTownRole::Apothecary) return false;
	if (Profile.Potions>=URPGEquipmentData::PotionLimit) { Notify(TEXT("물약 가방이 가득 찼습니다.")); return false; }
	if (Profile.Gold<OutpostPrice) { Notify(TEXT("골드가 부족합니다.")); return false; }
	Profile.Gold -= OutpostPrice;
	++Profile.Potions;
	Notify(TEXT("회복 물약 +1  ·  Q로 사용"));
	Commit();
	return true;
}

FString URPGProgressionComponent::TripName(ERPGExpedition Trip)
{
	switch (Trip)
	{
	case ERPGExpedition::CinderPit: return TEXT("숯불 갱도");
	case ERPGExpedition::EmberMine: return TEXT("잿불 광산");
	case ERPGExpedition::MoonVault: return TEXT("달그늘 묘실");
	case ERPGExpedition::StarSanctum: return TEXT("별빛 성소");
	default: return {};
	}
}

FString URPGProgressionComponent::TrailObjective() const
{
	if (!Profile.bTrailAccepted) return TEXT("바람숲 마을에서 카일과 대화 [F]");
	if (Profile.bTrailRewarded) return TEXT("두 마을의 불빛  ·  완료");
	if (Profile.TrailReady()) return TEXT("바람숲 마을의 카일에게 보고");
	// Suggest the nearest unfinished branch without requiring a specific clear order.
	const FString Map=GetWorld()->GetMapName();
	const bool Stars=Map.EndsWith(TEXT("StarGrove")) || Map.EndsWith(TEXT("MoonVault")) || Map.EndsWith(TEXT("StarSanctum"));
	for (bool Blue : {Stars,!Stars})
	{
		const int32 Kills=Blue ? Profile.GroveKills : Profile.CanyonKills;
		if (Kills<3) return FString::Printf(TEXT("%s 필드 적 처치  %d / 3"),Blue ? TEXT("별내림 숲") : TEXT("불씨 협곡"),Kills);
		for (int32 I=Blue ? 2 : 0; I<(Blue ? 4 : 2); ++I)
			if (!(Profile.TrailClears & (1<<I))) return TripName(ERPGExpedition(I))+TEXT(" 돌파");
	}
	return {};
}

bool URPGProgressionComponent::ManageTrail(ARPGTownNPC* NPC)
{
	if (!CanTrade(NPC) || NPC->Service!=ERPGTownRole::Ranger || Profile.bTrailRewarded) return false;
	if (!Profile.bTrailAccepted)
	{
		Profile.bTrailAccepted=true;
		Notify(TEXT("두 마을의 불빛  ·  M으로 길과 목표 확인"));
		Commit();
		return true;
	}
	if (!Profile.TrailReady()) return false;
	Profile.bTrailRewarded=true;
	Notify(TEXT("두 마을의 불빛 완료  ·  경험치 +800  ·  골드 +500"));
	GrantRewards(800,500);
	return true;
}

bool URPGProgressionComponent::ManageOrder(ARPGTownNPC* NPC, ERPGExpedition Trip)
{
	if (!CanTrade(NPC) || NPC->Service!=ERPGTownRole::Ranger || uint8(Trip)>3) return false;
	const uint8 Bit=1<<uint8(Trip);
	if (!(Profile.Orders & Bit))
	{
		Profile.Orders |= Bit;
		Notify(TripName(Trip)+TEXT(" 토벌 의뢰 수락"));
		Commit();
		return true;
	}
	if (!(Profile.OrdersReady & Bit)) return false;
	Profile.Orders &= ~Bit;
	Profile.OrdersReady &= ~Bit;
	Notify(FString::Printf(TEXT("%s 토벌 보상  ·  골드 +%d"),*TripName(Trip),OrderGold(Trip)));
	GrantGold(OrderGold(Trip));
	return true;
}

// The caller commits this together with the final enemy's loot.
void URPGProgressionComponent::CreditExpedition(ERPGExpedition Trip)
{
	const uint8 Bit=1<<uint8(Trip);
	if (Profile.bTrailAccepted) Profile.TrailClears |= Bit;
	Profile.OrdersReady |= Profile.Orders & Bit;
}
