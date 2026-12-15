#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RPGFieldSpawn.generated.h"

UCLASS()
class UNREALTPS_API ARPGFieldSpawn : public AActor
{
	GENERATED_BODY()
public:
	ARPGFieldSpawn();
	virtual void Tick(float DeltaTime) override;
	UPROPERTY(EditAnywhere, Category="Field") TObjectPtr<class USkeletalMesh> LocalSkin;
	UPROPERTY(EditAnywhere, Category="Field") TSubclassOf<class AEnemyCharacter> EnemyClass;
	UPROPERTY(EditAnywhere, Category="Field", meta=(ClampMin="1", ClampMax="50")) int32 EnemyLevel = 1;
	UPROPERTY(EditAnywhere, Category="Field", meta=(ClampMin="0.1")) float RespawnDelay = 30.f;
	UPROPERTY(EditAnywhere, Category="Field", meta=(ClampMin="0")) float PlayerExclusionRadius = 1000.f;
	UPROPERTY(EditAnywhere, Category="Field", meta=(ClampMin="100")) float LeashRadius = 1200.f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly) TObjectPtr<class AEnemyCharacter> CurrentEnemy;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly) int32 SpawnCount = 0;
private:
	double NextSpawnTime = 0;
	bool bWaitingForRespawn = false;
};
