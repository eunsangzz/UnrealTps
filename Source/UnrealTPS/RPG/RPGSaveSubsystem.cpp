#include "RPGSaveSubsystem.h"
#include "RPGProgressionComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void URPGSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if WITH_DEV_AUTOMATION_TESTS
	FString TestSlot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RPGTestSaveSlot="), TestSlot) && TestSlot.StartsWith(TEXT("RPGTest_"))) SlotName = TestSlot;
#endif
}

void URPGSaveSubsystem::ReportError(const FString& Message)
{
	LastError = Message;
	UE_LOG(LogTemp, Warning, TEXT("RPG save: %s"), *Message);
	if (GEngine) GEngine->AddOnScreenDebugMessage(7401, 15.f, FColor::Red, Message);
}

void URPGSaveSubsystem::LoadInto(URPGProgressionComponent* Progression)
{
	if (!Progression) return;
	EnsureLoaded(Progression->GetGrowthData());
	if (!Progression->RestoreProfile(CachedProfile))
	{
		bWriteBlocked = true;
		ReportError(TEXT("Profile does not match growth settings. Autosave disabled."));
	}
}

const FRPGProfile& URPGSaveSubsystem::MenuProfile()
{
	EnsureLoaded(GetDefault<URPGProgressionComponent>()->GetGrowthData());
	return CachedProfile;
}

bool URPGSaveSubsystem::ConfirmCharacter(FGuid CharacterId)
{
	// Preview never changes the cache. Even a failed write must keep the last selection.
	FRPGProfile Next = MenuProfile();
	if (!Next.SelectCharacter(CharacterId) || !WriteProfile(Next)) return false;
	CachedProfile = MoveTemp(Next);
	return true;
}

namespace
{
	bool BackupProfile(const FString& SlotName, int32 Version)
	{
		TArray<uint8> Original, Copy;
		if (!UGameplayStatics::LoadDataFromSlot(Original, SlotName, 0)) return false;
		FString Name = SlotName + FString::Printf(TEXT("_v%d_backup"), Version);
		if (UGameplayStatics::DoesSaveGameExist(Name, 0))
		{
			if (UGameplayStatics::LoadDataFromSlot(Copy, Name, 0) && Copy == Original) return true;
			// A different legacy file may have been restored under the same name.
			Name += TEXT("_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
		}
		return UGameplayStatics::SaveDataToSlot(Original, Name, 0) &&
			UGameplayStatics::LoadDataFromSlot(Copy, Name, 0) && Copy == Original;
	}
}

void URPGSaveSubsystem::EnsureLoaded(const URPGGrowthData* Growth)
{
	bool bMigrate = false;
	if (!bLoaded)
	{
		bLoaded = true;
		CachedProfile = FRPGProfile::NewGame();
		if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
		{
			URPGSaveGame* Saved = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
			if (Saved && Saved->Version < 10) Saved->Profile.bArcher = false;
			if (Saved && Saved->Version == 1) Saved->Profile.SkillRanks = {0, 0};
			if (Saved && (Saved->Version == 1 || Saved->Version == 2)) { Saved->Profile.Equipment.Empty(); Saved->Profile.Materials = {0, 0, 0}; }
			// Expand only valid legacy arrays. Preserve rank order and the unspent point balance.
			if (Saved && Saved->Version >= 1 && Saved->Version <= 3 && Saved->Profile.SkillRanks.Num() == 2)
				Saved->Profile.SkillRanks.AddZeroed(2);
			// Pre-v8 profiles start at Kyle with no contracts, independent of past boss drops.
			if (Saved && Saved->Version >= 1 && Saved->Version < 8)
			{
				auto& P = Saved->Profile;
				P.bTrailAccepted = P.bTrailRewarded = false;
				P.CanyonKills = P.GroveKills = P.TrailClears = P.Orders = P.OrdersReady = 0;
			}
			// Older saves track some visits indirectly through regional rewards and quest progress.
			if (Saved && Saved->Version >= 1 && Saved->Version < 9)
			{
				auto& P = Saved->Profile;
				P.TownsVisited = 1;
				if (P.Embers || P.CanyonKills || ((P.TrailClears | P.OrdersReady) & 3)) P.TownsVisited |= 2;
				if (P.StarCrystals || P.GroveKills || ((P.TrailClears | P.OrdersReady) & 12)) P.TownsVisited |= 4;
				P.OpenedTreasures.Reset();
			}
			// Pre-v7 gear has no reliable dungeon provenance.
			if (Saved && Saved->Version >= 1 && Saved->Version < 7)
				for (auto& Item : Saved->Profile.Equipment) Item.Special = ERPGSpecialOption::None;
			// The single legacy build owns ice skills. Keep it on Aurora even if
			// the last selected appearance was Sparrow, and preserve that selection.
			if (Saved && Saved->Version >= 1 && Saved->Version < 11)
			{
				auto& P = Saved->Profile;
				P.InactiveClass = FRPGClassProgress();
				if (P.bArcher)
				{
					Swap(static_cast<FRPGClassProgress&>(P), P.InactiveClass);
				}
			}
			if (Saved && Saved->Version >= 1 && Saved->Version < 12)
			{
				Saved->Profile.LastTown = 0;
				Saved->Profile.InactiveClass.LastTown = 0;
			}
			if (Saved && Saved->Version >= 1 && Saved->Version < 13)
				Saved->Profile.ImportLegacyCharacters();
			// v1-v4 lack grade, contract, pity and potion fields. Their struct defaults
			// preserve every existing item's original stats, GUID and enhancement.
			if (!Saved || Saved->Version < 1 || Saved->Version > URPGSaveGame::CurrentVersion || !Growth->IsValidProfile(Saved->Profile))
			{
				bWriteBlocked = true;
				ReportError(TEXT("Profile is damaged or incompatible. Original save preserved; autosave disabled."));
			}
			else
			{
				CachedProfile = Saved->Profile;
				if (Saved->Version < URPGSaveGame::CurrentVersion)
				{
					if (!BackupProfile(SlotName, Saved->Version))
					{
						bWriteBlocked = true;
						ReportError(TEXT("Could not back up legacy profile. Original save preserved; autosave disabled."));
					}
					else bMigrate = true;
				}
			}
		}
	}
	if (bMigrate) WriteProfile(CachedProfile);
}

bool URPGSaveSubsystem::SaveProfile(const FRPGProfile& Profile)
{
	// Never overwrite an uninspected existing profile.
	if (!bLoaded || bWriteBlocked) return false;
	if (Profile.CharacterId != CachedProfile.CharacterId || Profile.StorageRevision != CachedProfile.StorageRevision ||
		!GetDefault<URPGProgressionComponent>()->GetGrowthData()->IsValidProfile(Profile))
	{
		ReportError(TEXT("Invalid or stale character save rejected."));
		return false;
	}
	for (const auto* Slot : Profile.Roster())
	{
		const auto* Original = CachedProfile.FindCharacter(Slot->CharacterId);
		if (!Original || Original->bArcher != Slot->bArcher)
		{
			ReportError(TEXT("Character identity mismatch. Original save preserved."));
			return false;
		}
	}
	CachedProfile = Profile;
	return WriteProfile(Profile);
}

bool URPGSaveSubsystem::TransferGear(FRPGProfile& Profile, FGuid Id, bool Deposit)
{
	// Never publish the candidate to either live copy until the whole account is saved.
	if (!bLoaded || bWriteBlocked || !Id.IsValid() || Profile.StorageRevision == MAX_int64 ||
		!FRPGProfile::StaticStruct()->CompareScriptStruct(&Profile,&CachedProfile,0)) return false;

	FRPGProfile Next = Profile;
	auto& From = Deposit ? Next.Equipment : Next.SharedStorage;
	auto& To = Deposit ? Next.SharedStorage : Next.Equipment;
	const int32 Index = From.IndexOfByPredicate([Id](const auto& Item){ return Item.Id == Id; });
	if (Index == INDEX_NONE || From[Index].bEquipped) return false;
	To.Add(From[Index]);
	From.RemoveAt(Index);
	++Next.StorageRevision;
	if (!GetDefault<URPGProgressionComponent>()->GetGrowthData()->IsValidProfile(Next) || !WriteProfile(Next)) return false;
	CachedProfile = Next;
	Profile = MoveTemp(Next);
	return true;
}

bool URPGSaveSubsystem::WriteProfile(const FRPGProfile& Profile)
{
	if (!bLoaded || bWriteBlocked) return false;
	URPGSaveGame* Saved = NewObject<URPGSaveGame>(this);
	Saved->Version = URPGSaveGame::CurrentVersion;
	Saved->Profile = Profile;
	if (!UGameplayStatics::SaveGameToSlot(Saved, SlotName, 0))
	{
		ReportError(TEXT("Could not save RPG progress. Progress remains available for this session."));
		return false;
	}
	// A successful retry should also dismiss the earlier failure from the HUD.
	if (GEngine && !LastError.IsEmpty()) GEngine->RemoveOnScreenDebugMessage(7401);
	LastError.Empty();
	return true;
}
