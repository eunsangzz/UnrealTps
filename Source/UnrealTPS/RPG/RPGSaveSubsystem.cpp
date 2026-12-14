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
	bool bMigrate = false;
	if (!bLoaded)
	{
		bLoaded = true;
		if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
		{
			URPGSaveGame* Saved = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
			if (Saved && Saved->Version == 1) Saved->Profile.SkillRanks = {0, 0};
			if (Saved && (Saved->Version == 1 || Saved->Version == 2)) { Saved->Profile.Equipment.Empty(); Saved->Profile.Materials = {0, 0, 0}; }
			// Expand only valid legacy arrays. Preserve rank order and the unspent point balance.
			if (Saved && Saved->Version >= 1 && Saved->Version <= 3 && Saved->Profile.SkillRanks.Num() == 2)
				Saved->Profile.SkillRanks.AddZeroed(2);
			// v1-v4 lack grade, contract, pity and potion fields. Their struct defaults
			// preserve every existing item's original stats, GUID and enhancement.
			if (!Saved || Saved->Version < 1 || Saved->Version > URPGSaveGame::CurrentVersion || !Progression->GetGrowthData()->IsValidProfile(Saved->Profile))
			{
				bWriteBlocked = true;
				ReportError(TEXT("Profile is damaged or incompatible. Original save preserved; autosave disabled."));
			}
			else
			{
				CachedProfile = Saved->Profile;
				if (Saved->Version < URPGSaveGame::CurrentVersion)
				{
					const FString BackupSlot = SlotName + FString::Printf(TEXT("_v%d_backup"), Saved->Version);
					TArray<uint8> OriginalBytes;
					if (!UGameplayStatics::DoesSaveGameExist(BackupSlot, 0)
						&& (!UGameplayStatics::LoadDataFromSlot(OriginalBytes, SlotName, 0)
							|| !UGameplayStatics::SaveDataToSlot(OriginalBytes, BackupSlot, 0)))
					{
						bWriteBlocked = true;
						ReportError(TEXT("Could not back up legacy profile. Original save preserved; autosave disabled."));
					}
					else bMigrate = true;
				}
			}
		}
	}
	if (!Progression->RestoreProfile(CachedProfile))
	{
		bWriteBlocked = true;
		ReportError(TEXT("Profile does not match growth settings. Autosave disabled."));
	}
	else if (bMigrate) SaveProfile(CachedProfile);
}

bool URPGSaveSubsystem::SaveProfile(const FRPGProfile& Profile)
{
	// Never overwrite an uninspected existing profile.
	if (!bLoaded) return false;
	CachedProfile = Profile;
	if (bWriteBlocked) return false;
	URPGSaveGame* Saved = NewObject<URPGSaveGame>(this);
	Saved->Profile = Profile;
	if (!UGameplayStatics::SaveGameToSlot(Saved, SlotName, 0))
	{
		ReportError(TEXT("Could not save RPG progress. Progress remains available for this session."));
		return false;
	}
	LastError.Empty();
	return true;
}
