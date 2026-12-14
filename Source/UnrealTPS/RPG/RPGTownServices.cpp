#include "RPGProgressionComponent.h"
#include "RPGPlayerController.h"
#include "../World/RPGTownNPC.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Components/RPGSkillComponent.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

void URPGProgressionComponent::AddLoot(ERPGEquipmentSlot Slot, ERPGGrade Grade, bool bGuardian, const FString& Extra)
{
	FRPGEquipmentInstance Item;
	Item.Id = FGuid::NewGuid();
	Item.Slot = Slot;
	Item.Grade = Grade;
	Item.bGuardian = bGuardian;
	if (Grade != ERPGGrade::Common)
		Item.Secondary = ERPGEquipmentSlot((int32(Slot)+1+FMath::RandHelper(2))%3);
	Profile.Equipment.Add(Item);
	Notify(URPGEquipmentData::ItemName(Item) + TEXT(" 획득") + Extra, Grade);
}

void URPGProgressionComponent::GrantFieldVictory(int32 Level, int32 Experience, int64 Gold)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return;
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
	if (Profile.Potions==0) { Notify(TEXT("연금술사 세라에게 회복 물약을 조제하세요.")); return false; }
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
		Notify(TEXT("사냥 의뢰 수락  ·  초원 또는 폐허에서 사냥하세요."));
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
