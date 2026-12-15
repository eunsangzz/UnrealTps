#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "RPGGrowthData.h"
#include "RPGSaveSubsystem.generated.h"

UCLASS()
class UNREALTPS_API URPGSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	static constexpr int32 CurrentVersion = 14;
	// UE skips properties equal to the class default. Released v12 files
	// therefore have no Version tag. Keep this read default fixed forever.
	UPROPERTY(SaveGame) int32 Version = 12;
	UPROPERTY(SaveGame) FRPGProfile Profile;
};

UCLASS()
class UNREALTPS_API URPGSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	void LoadInto(class URPGProgressionComponent* Progression);
	bool SaveProfile(const FRPGProfile& Profile);
	const FRPGProfile& MenuProfile();
	bool ConfirmCharacter(FGuid CharacterId);
	bool IsWriteBlocked() const { return bWriteBlocked; }
	const FString& GetLastError() const { return LastError; }
	// Overridable for isolated automation tests; production uses one local profile.
	FString SlotName = TEXT("RPGProfile");
private:
	friend class URPGProgressionComponent;
	bool TransferGear(FRPGProfile& Profile, FGuid Id, bool Deposit);
	bool bLoaded = false;
	bool bWriteBlocked = false;
	UPROPERTY() FRPGProfile CachedProfile;
	FString LastError;
	void EnsureLoaded(const URPGGrowthData* Growth);
	bool WriteProfile(const FRPGProfile& Profile);
	void ReportError(const FString& Message);
};
