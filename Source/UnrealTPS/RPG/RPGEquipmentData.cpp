#include "RPGEquipmentData.h"

float URPGEquipmentData::Bonus(ERPGEquipmentSlot Slot, int32 Level) const
{
 Level = FMath::Clamp(Level, 0, 10);
 switch (Slot)
 {
 case ERPGEquipmentSlot::Weapon: return FMath::Max(0.f, WeaponBase + WeaponPerLevel * Level);
 case ERPGEquipmentSlot::Armor: return FMath::Max(0.f, ArmorBase + ArmorPerLevel * Level);
 case ERPGEquipmentSlot::Boots: return FMath::Clamp(BootsBase + BootsPerLevel * Level, 0.f, FMath::Clamp(BootsCap, 0.f, 1.f));
 default: return 0;
 }
}
int32 URPGEquipmentData::Chance(const FRPGEquipmentInstance& Item)
{
 if (Item.Enhancement < 0 || Item.Enhancement >= 10) return 0;
 return FMath::Min(100, (Item.Enhancement < 3 ? 20 : 5) + FMath::Clamp(Item.Failures, 0, 19) * (Item.Enhancement < 3 ? 10 : 5));
}
bool URPGEquipmentData::IsValidInventory(const TArray<FRPGEquipmentInstance>& Items, const TArray<int32>& Materials)
{
 if (Materials.Num() != 3) return false;
 for (int32 Count : Materials) if (Count < 0) return false;
 TSet<FGuid> Ids;
 TSet<ERPGEquipmentSlot> Slots;
 for (const auto& Item : Items)
 {
  if (!Item.Id.IsValid() || Ids.Contains(Item.Id) || uint8(Item.Slot) > 2 || Item.Enhancement < 0 || Item.Enhancement > 10
   || Item.Failures < 0 || Item.Failures > (Item.Enhancement < 3 ? 8 : Item.Enhancement < 10 ? 19 : 0)) return false;
  if (uint8(Item.Grade)>uint8(ERPGGrade::Legendary) || uint8(Item.Secondary)>2
      || (Item.Grade!=ERPGGrade::Common && Item.Slot==Item.Secondary)
      || (Item.bGuardian && Item.Grade<ERPGGrade::Rare)) return false;
  if (Item.Special != ERPGSpecialOption::None &&
      (Item.bGuardian || uint8(Item.Special) > uint8(ERPGSpecialOption::StarReflux)
       || (Item.Grade != ERPGGrade::Epic && !(Item.Special == ERPGSpecialOption::EmberBurst && Item.Grade == ERPGGrade::Rare)))) return false;
  Ids.Add(Item.Id);
  if (Item.bEquipped) { if (Slots.Contains(Item.Slot)) return false; Slots.Add(Item.Slot); }
 }
 return true;
}
FString URPGEquipmentData::SlotName(ERPGEquipmentSlot Slot)
{
 switch (Slot) { case ERPGEquipmentSlot::Weapon: return TEXT("무기"); case ERPGEquipmentSlot::Armor: return TEXT("갑옷"); case ERPGEquipmentSlot::Boots: return TEXT("신발"); default: return TEXT("?"); }
}
FString URPGEquipmentData::MaterialName(ERPGMaterial Material)
{
 switch (Material) { case ERPGMaterial::Ore: return TEXT("제작용 광석"); case ERPGMaterial::Stone: return TEXT("일반 강화석"); case ERPGMaterial::Core: return TEXT("보스 핵"); default: return TEXT("?"); }
}

ERPGGrade URPGEquipmentData::RollGrade(int32 Level, bool bGuardian, int32 Roll)
{
 if (bGuardian) return Roll<10 ? ERPGGrade::Legendary : Roll<45 ? ERPGGrade::Epic : ERPGGrade::Rare;
 if (Level>=4) return Roll<6 ? ERPGGrade::Epic : Roll<36 ? ERPGGrade::Rare : Roll<80 ? ERPGGrade::Fine : ERPGGrade::Common;
 return Roll<10 ? ERPGGrade::Rare : Roll<45 ? ERPGGrade::Fine : ERPGGrade::Common;
}

float URPGEquipmentData::ItemBonus(const FRPGEquipmentInstance& Item, ERPGEquipmentSlot Stat, int32 Plus) const
{
 const int32 Tier = int32(Item.Grade);
 if (Stat==Item.Slot)
 {
  const float Step = Stat==ERPGEquipmentSlot::Weapon ? 2.f : Stat==ERPGEquipmentSlot::Armor ? 3.f : .005f;
  return Bonus(Stat,Item.Enhancement+Plus) + Tier*Step;
 }
 if (Stat!=Item.Secondary || Tier==0) return 0.f;
 const float Unit = Stat==ERPGEquipmentSlot::Weapon ? 1.f : Stat==ERPGEquipmentSlot::Armor ? 2.f : .004f;
 return Unit*(Tier+(Item.bGuardian ? 1 : 0));
}

FString URPGEquipmentData::GradeName(ERPGGrade Grade)
{
 switch (Grade)
 {
 case ERPGGrade::Fine: return TEXT("고급");
 case ERPGGrade::Rare: return TEXT("희귀");
 case ERPGGrade::Epic: return TEXT("영웅");
 case ERPGGrade::Legendary: return TEXT("전설");
 default: return TEXT("일반");
 }
}
FLinearColor URPGEquipmentData::GradeColor(ERPGGrade Grade)
{
 switch (Grade)
 {
 case ERPGGrade::Fine: return FLinearColor(.26f,1.f,.45f);
 case ERPGGrade::Rare: return FLinearColor(.21f,.63f,1.f);
 case ERPGGrade::Epic: return FLinearColor(.79f,.38f,1.f);
 case ERPGGrade::Legendary: return FLinearColor(1.f,.51f,.08f);
 default: return FLinearColor(.82f,.86f,.91f);
 }
}
FString URPGEquipmentData::ItemName(const FRPGEquipmentInstance& Item)
{
 const TCHAR* Prefix = Item.Special == ERPGSpecialOption::EmberBurst ? TEXT("잿불 ")
                     : Item.Special == ERPGSpecialOption::StarReflux ? TEXT("별빛 ")
                     : Item.bGuardian ? TEXT("수호자의 ") : TEXT("");
 return FString::Printf(TEXT("[%s] %s%s +%d"),*GradeName(Item.Grade),Prefix,*SlotName(Item.Slot),Item.Enhancement);
}
FString URPGEquipmentData::ItemStats(const FRPGEquipmentInstance& Item) const
{
 auto Line = [&](ERPGEquipmentSlot Stat)
 {
  const float Value = ItemBonus(Item,Stat);
  if (Stat==ERPGEquipmentSlot::Boots) return FString::Printf(TEXT("이동 속도 +%.1f%%"),Value*100.f);
  return FString::Printf(TEXT("%s +%.0f"),Stat==ERPGEquipmentSlot::Armor ? TEXT("방어력") : TEXT("무기 공격력"),Value);
 };
 FString Result = Line(Item.Slot);
 if (Item.Grade!=ERPGGrade::Common) Result += TEXT("  ·  ") + Line(Item.Secondary);
 return Result;
}
int32 URPGEquipmentData::SalePrice(const FRPGEquipmentInstance& Item)
{
 constexpr int32 Prices[] = {20,45,95,190,400};
 return Prices[FMath::Clamp(int32(Item.Grade),0,4)] + Item.Enhancement*12 + (Item.bGuardian ? 50 : 0);
}
