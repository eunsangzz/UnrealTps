#pragma once
#include "CoreMinimal.h"
#include "RPGWorldGameMode.h"
#include "RPGBossGameMode.generated.h"

UCLASS()
class UNREALTPS_API ARPGBossGameMode : public ARPGWorldGameMode
{
	GENERATED_BODY()
public:
	ARPGBossGameMode();
	virtual void StartPlay() override;
	ADuelBoss* GetDuelBoss() const override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void RespawnInTown(AController* PlayerController) override;
	class ARuinsGuardian* GetBoss() const { return Boss; }
	bool CanReturn() const { return !bEncounterActive; }
	bool HasWon() const { return bWon; }
private:
	void SpawnBoss();
	void SetGateClosed(bool Closed);
	UPROPERTY() TObjectPtr<class ARuinsGuardian> Boss;
	bool bEncounterActive = false;
	bool bWon = false;
};
