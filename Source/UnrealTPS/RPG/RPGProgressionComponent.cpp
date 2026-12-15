#include "RPGProgressionComponent.h"
#include "RPGSaveSubsystem.h"
#include "RPGPlayerController.h"
#include "../Character/TPSCharacter.h"
#include "../World/RPGBossGameMode.h"
#include "../World/RPGSecretPassage.h"
#include "../World/RPGEquipmentActor.h"
#include "GameFramework/PlayerState.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "UObject/ConstructorHelpers.h"

URPGProgressionComponent::URPGProgressionComponent()
{
	static ConstructorHelpers::FObjectFinder<URPGGrowthData> DefaultGrowth(TEXT("/Game/RPG/DA_RPGGrowth.DA_RPGGrowth"));
	GrowthData = DefaultGrowth.Object;
	static ConstructorHelpers::FObjectFinder<URPGEquipmentData> DefaultEquipment(TEXT("/Game/RPG/DA_RPGEquipment.DA_RPGEquipment"));
	EquipmentData = DefaultEquipment.Object;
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

float URPGProgressionComponent::GetStat(ERPGStat Stat) const { return GetGrowthData()->StatValue(Stat, Profile) + (Stat == AttackStat() ? GetEquipmentBonus(ERPGEquipmentSlot::Weapon) : 0.f); }
int32 URPGProgressionComponent::GetRequiredExperience() const { return GetGrowthData()->RequiredExperience(Profile.Level); }
void URPGProgressionComponent::GrantExperience(int32 Amount) { GrantRewards(Amount, 0); }
bool URPGProgressionComponent::GrantGuardianVictory()
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return false;
	if (Profile.bRuinsGuardianDefeated) return false;
	Profile.bRuinsGuardianDefeated = true;
	GrantRewards(500,200);
	return true;
}

bool URPGProgressionComponent::GrantGuardianLoot()
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return false;
	const bool bCore = FMath::RandHelper(100)<GetEquipmentData()->CoreDropPercent && Profile.Materials[2]<MAX_int32;
	if (bCore) ++Profile.Materials[2];
	AddLoot(ERPGEquipmentSlot(FMath::RandHelper(3)), URPGEquipmentData::RollGrade(6,true,FMath::RandHelper(100)), true,
		bCore ? TEXT("  ·  보스 핵 +1") : TEXT(""));
	if (GrantGuardianVictory()) return true;
	Commit();
	return false;
}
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

int32 URPGProgressionComponent::GetSkillRank(ERPGSkill Skill) const
{
	const int32 Index = RPGSkills::SlotOf(Profile.bArcher, Skill);
	return Profile.SkillRanks.IsValidIndex(Index) ? Profile.SkillRanks[Index] : 0;
}

bool URPGProgressionComponent::LearnOrUpgradeSkill(ERPGSkill Skill)
{
	const int32 Index = RPGSkills::SlotOf(Profile.bArcher, Skill);
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Profile.SkillRanks.IsValidIndex(Index)
		|| Profile.SkillPoints < 1 || Profile.SkillRanks[Index] >= 3) return false;
	--Profile.SkillPoints;
	++Profile.SkillRanks[Index];
	Commit();
	return true;
}

void URPGProgressionComponent::Commit()
{
	OnProgressionChanged.Broadcast();
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Standalone)
		if (UGameInstance* GI = GetWorld()->GetGameInstance())
			if (URPGSaveSubsystem* Save = GI->GetSubsystem<URPGSaveSubsystem>()) Save->SaveProfile(Profile);
}

bool URPGProgressionComponent::GatherHerb()
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Profile.Herbs >= 999) return false;
	++Profile.Herbs;
	Commit();
	return true;
}

bool URPGProgressionComponent::AcceptHerbQuest()
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Profile.HerbQuestState != 0) return false;
	Profile.HerbQuestState = 1;
	Commit();
	return true;
}

bool URPGProgressionComponent::CompleteHerbQuest()
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Profile.HerbQuestState != 1 || Profile.Herbs < 3) return false;
	Profile.Herbs -= 3;
	Profile.HerbQuestState = 2;
	// Quest state, consumed items and reward are persisted in one commit.
	GrantRewards(150, 50);
	return true;
}


const URPGEquipmentData* URPGProgressionComponent::GetEquipmentData() const
{
 return EquipmentData ? EquipmentData.Get() : GetDefault<URPGEquipmentData>();
}
float URPGProgressionComponent::GetEquipmentBonus(ERPGEquipmentSlot Slot, const FRPGEquipmentInstance* Replacement) const
{
 const auto* Data = GetEquipmentData();
 float Total = Replacement ? Data->ItemBonus(*Replacement,Slot) : 0.f;
 for (const auto& Item : Profile.Equipment)
  if (Item.bEquipped && (!Replacement || Replacement->Slot!=Item.Slot)) Total += Data->ItemBonus(Item,Slot);
 return Total;
}
void URPGProgressionComponent::MarkCombat()
{
 if (GetWorld()) CombatUntil = GetWorld()->GetTimeSeconds() + 5;
 ++ActionSerial;
}
void URPGProgressionComponent::Notify(const FString& Message, ERPGGrade Grade)
{
 NoticeGrade = Grade;
 EquipmentNotice = Message;
 NoticeUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + 4 : -1;
}
FString URPGProgressionComponent::GetEquipmentNotice() const
{
 return GetWorld() && GetWorld()->GetTimeSeconds() < NoticeUntil ? EquipmentNotice : FString();
}
bool URPGProgressionComponent::CanChangeEquipment() const
{
 const auto* State = Cast<APlayerState>(GetOwner());
 const auto* Player = State ? Cast<ATPSCharacter>(State->GetPawn()) : nullptr;
 if (!GetOwner() || !GetOwner()->HasAuthority() || !GetWorld() || !Player || Player->IsDead() || GetWorld()->GetTimeSeconds() < CombatUntil) return false;
 const auto* Boss = GetWorld()->GetAuthGameMode<ARPGBossGameMode>();
 return !Boss || Boss->CanReturn();
}
bool URPGProgressionComponent::TransferGear(FGuid Id, bool Deposit)
{
	const auto* State = Cast<APlayerState>(GetOwner());
	const auto* Hero = State ? Cast<ATPSCharacter>(State->GetPawn()) : nullptr;
	const auto* PC = Hero ? Cast<ARPGPlayerController>(Hero->GetController()) : nullptr;
	if (!PC || !PC->CanUseTownMenu() || Hero->GetProgression() != this) return false;
	auto* Save = PC->GetGameInstance()->GetSubsystem<URPGSaveSubsystem>();
	if (!Save || !Save->TransferGear(Profile,Id,Deposit)) return false;
	OnProgressionChanged.Broadcast();
	return true;
}

bool URPGProgressionComponent::CanUseBlacksmith() const
{
 if (!CanChangeEquipment()) return false;
 const auto* State = Cast<APlayerState>(GetOwner());
 auto* Player = State ? Cast<ATPSCharacter>(State->GetPawn()) : nullptr;
 if (!Player || !Player->IsInSafeArea()) return false;
 for (TActorIterator<ARPGEquipmentActor> It(GetWorld()); It; ++It)
 {
  if (!It->bBlacksmith || !It->CanInteract_Implementation(Player)) continue;
  FHitResult Hit;
  FCollisionQueryParams Params(SCENE_QUERY_STAT(BlacksmithAccess),false,Player);
  const bool Blocked = GetWorld()->LineTraceSingleByChannel(Hit,Player->GetActorLocation(),It->GetActorLocation()+FVector(0,0,50),ECC_Visibility,Params);
  if (!Blocked || Hit.GetActor() == *It) return true;
 }
 return false;
}
bool URPGProgressionComponent::GrantMaterial(ERPGMaterial Material, int32 Amount)
{
 const int32 Index = int32(Material);
 if (!GetOwner() || !GetOwner()->HasAuthority() || !Profile.Materials.IsValidIndex(Index) || Amount <= 0 || Profile.Materials[Index] > MAX_int32 - Amount) return false;
 Profile.Materials[Index] += Amount;
 Notify(FString::Printf(TEXT("%s +%d"),*URPGEquipmentData::MaterialName(Material),Amount));
 Commit();
 return true;
}
bool URPGProgressionComponent::CraftEquipment(ERPGEquipmentSlot Slot)
{
 if (uint8(Slot) > 2 || !CanUseBlacksmith()) { Notify(TEXT("가까운 대장장이에게 제작을 요청하세요.")); return false; }
 const int32 Cost = FMath::Max(1,GetEquipmentData()->OreCost);
 if (Profile.Materials[0] < Cost) { Notify(TEXT("제작용 광석이 부족합니다.")); return false; }
 FRPGEquipmentInstance Item;
 Item.Id = FGuid::NewGuid(); Item.Slot = Slot;
 Profile.Materials[0] -= Cost;
 Profile.Equipment.Add(Item);
 Notify(URPGEquipmentData::SlotName(Slot) + TEXT(" 제작 완료 · 가방에서 우클릭하여 착용"));
 Commit();
 return true;
}
bool URPGProgressionComponent::SetEquipment(FGuid Id, bool Equip)
{
 if (!CanChangeEquipment()) { Notify(TEXT("전투 중에는 교체할 수 없습니다. 공격/피격 후 5초 동안 기다리세요.")); return false; }
 auto* Item = Profile.Equipment.FindByPredicate([Id](const auto& I){ return I.Id == Id; });
 if (!Item || Item->bEquipped == Equip) return false;
 if (Equip) for (auto& Other : Profile.Equipment) if (Other.Slot == Item->Slot) Other.bEquipped = false;
 Item->bEquipped = Equip;
 Notify(URPGEquipmentData::SlotName(Item->Slot) + (Equip ? TEXT(" 착용") : TEXT(" 해제")));
 Commit();
 return true;
}
bool URPGProgressionComponent::EnhanceEquipment(FGuid Id)
{
 return ResolveEnhancement(Id,FMath::RandHelper(100));
}
bool URPGProgressionComponent::TemperEquipment(FGuid Id)
{
 return ResolveEnhancement(Id,0,true);
}
bool URPGProgressionComponent::ResolveEnhancement(FGuid Id, int32 Roll, bool bTemper)
{
 if (!CanUseBlacksmith() || Roll < 0 || Roll >= 100) return false;
 auto* Item = Profile.Equipment.FindByPredicate([Id](const auto& I){ return I.Id == Id; });
 if (!Item || Item->Enhancement >= 10) return false;
 const int32 Target = Item->Enhancement + 1;
 const int64 Cost64 = int64(Target) * FMath::Max(1,GetEquipmentData()->StonesPerTargetLevel);
 const int32 Cores = Target == 10 ? FMath::Max(1,GetEquipmentData()->FinalCoreCost) : 0;
 if (Cost64 > MAX_int32 || Profile.Materials[1] < Cost64 || Profile.Materials[2] < Cores) { Notify(TEXT("강화 재료가 부족합니다.")); return false; }
 if (bTemper)
 {
  const int32 Embers=URPGEquipmentData::EmberCost(Target), Stars=URPGEquipmentData::StarCost(Target);
  if (Target<4 || Profile.Embers<Embers || Profile.StarCrystals<Stars)
  { Notify(TEXT("던전 결정이 부족합니다.")); return false; }
  Profile.Embers-=Embers;
  Profile.StarCrystals-=Stars;
 }
 Profile.Materials[1] -= int32(Cost64); Profile.Materials[2] -= Cores;
 const bool Success = bTemper || Roll < URPGEquipmentData::Chance(*Item);
 if (Success) { ++Item->Enhancement; Item->Failures = 0; }
 else ++Item->Failures;
 Notify(Success ? FString::Printf(TEXT("강화 성공! %s +%d"),*URPGEquipmentData::SlotName(Item->Slot),Item->Enhancement)
  : FString::Printf(TEXT("강화 실패 · 단계 유지 · 다음 성공 확률 %d%%"),URPGEquipmentData::Chance(*Item)));
 Commit();
 return true;
}

bool URPGProgressionComponent::HasSpecial(ERPGSpecialOption Option) const
{
	return Option != ERPGSpecialOption::None && Profile.Equipment.ContainsByPredicate(
		[Option](const FRPGEquipmentInstance& Item) { return Item.bEquipped && Item.Special == Option; });
}

void URPGProgressionComponent::GrantDungeonLoot(bool bStars, int32 Level, bool bElite, bool bBoss)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return;
	if (bBoss) CreditExpedition(bStars ? ERPGExpedition::StarSanctum : ERPGExpedition::EmberMine);
	else if (bElite) CreditExpedition(bStars ? ERPGExpedition::MoonVault : ERPGExpedition::CinderPit);
	const int32 Rank = FMath::Clamp(Level - (bStars ? 10 : 7),0,2);
	const int32 Gems = bElite ? 3 : 1;
	const int32 Stones = (bStars ? 3 : 2) + Rank;
	int32& Bag = bStars ? Profile.StarCrystals : Profile.Embers;
	Bag += FMath::Min(MAX_int32-Bag,Gems);
	Profile.Materials[1] += FMath::Min(MAX_int32-Profile.Materials[1],Stones);
	const FString Supplies = FString::Printf(TEXT("%s +%d  ·  강화석 +%d"), bStars ? TEXT("별빛 결정") : TEXT("잿불 결정"), Gems, Stones);
	if (bElite)
	{
		const auto Grade = bBoss && (bStars || FMath::RandHelper(100)<25) ? ERPGGrade::Epic : ERPGGrade::Rare;
		const auto Special = !bBoss ? ERPGSpecialOption::None
			: bStars ? ERPGSpecialOption::StarReflux : ERPGSpecialOption::EmberBurst;
		AddLoot(ERPGEquipmentSlot(FMath::RandHelper(3)), Grade, false, TEXT("  ·  ")+Supplies, Special);
	}
	else Notify(Supplies);
	GrantRewards((bStars ? 165 : 115) + Rank*25 + (bElite ? 140 : 0), 30+Rank*10+(bStars ? 15 : 0));
}

void URPGProgressionComponent::DiscoverTown(int32 Index)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Index<0 || Index>2) return;
	const bool NewTown = (Profile.TownsVisited & (1<<Index)) == 0;
	if (!NewTown && Profile.LastTown == Index) return;
	Profile.LastTown = uint8(Index);
	Profile.TownsVisited |= 1<<Index;
	if (NewTown) Notify(Index==1 ? TEXT("화롯골 발견  ·  M으로 빠른 이동 가능") : TEXT("달샘 마을 발견  ·  M으로 빠른 이동 가능"));
	Commit();
}

bool URPGProgressionComponent::ClaimTreasure(FName Key)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Key.IsNone() || Profile.OpenedTreasures.Contains(Key)) return false;
	if (const auto* Cave=FSecretCave::ByChest(Key))
	{
		if (FSecretCave::Inside(GetWorld())!=Cave) return false;
		Profile.OpenedTreasures.Add(Key);
		AchievementTime=GetWorld()->GetTimeSeconds();
		Commit();
		return true;
	}
	if (Profile.Gold>MAX_int64-80 || Profile.Materials[1]>MAX_int32-2)
	{
		Notify(TEXT("골드 또는 강화석 보유 한도를 확인하세요."));
		return false;
	}
	Profile.OpenedTreasures.Add(Key);
	Profile.Gold+=80;
	Profile.Materials[1]+=2;
	Notify(TEXT("숨겨진 보물상자  ·  골드 +80  ·  강화석 +2"),ERPGGrade::Legendary);
	Commit();
	return true;
}
