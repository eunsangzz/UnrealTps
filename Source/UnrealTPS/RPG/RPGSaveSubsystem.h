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
	static constexpr int32 CurrentVersion = 6;
	UPROPERTY(SaveGame) int32 Version = CurrentVersion;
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
	const FString& GetLastError() const { return LastError; }
	// Overridable for isolated automation tests; production uses one local profile.
	FString SlotName = TEXT("RPGProfile");
private:
	bool bLoaded = false;
	bool bWriteBlocked = false;
	UPROPERTY() FRPGProfile CachedProfile;
	FString LastError;
	void ReportError(const FString& Message);
};
