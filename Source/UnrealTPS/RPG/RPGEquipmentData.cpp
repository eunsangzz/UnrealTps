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
