#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RPGSecretPassage.generated.h"

class ATPSCharacter;
struct FRPGProfile;

// An achievement has one source, its saved chest key. The two states cannot diverge.
struct FSecretCave
{
	int32 Region;
	FName Level;
	FName Chest;
	const TCHAR* Name;
	const TCHAR* Achievement;
	FVector Entrance;
	double Yaw;
	FVector Cache;

	static TConstArrayView<FSecretCave> All();
	static const FSecretCave* Inside(const UWorld* World);
	static const FSecretCave* ByChest(FName Key);
	static const FSecretCave* InRegion(int32 Index);
};

UCLASS()
class UNREALTPS_API ARPGSecretPassage : public AActor
{
	GENERATED_BODY()
public:
	ARPGSecretPassage();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	void OnHeavyContact(ATPSCharacter* Hero, FVector End, float Radius);
	void OnRoll(ATPSCharacter* Hero, FVector Direction);
	bool IsOpen() const { return OpenUntil>0; }
private:
	const FSecretCave* Cave=nullptr;
	TWeakObjectPtr<ATPSCharacter> Traveller;
	double OpenUntil=0;
	FVector Previous=FVector::ZeroVector;
	bool bTravelling=false;
	bool bHintShown=false;
	bool CanReach(ATPSCharacter* Hero) const;
	void Open(ATPSCharacter* Hero);
	void Close();
	UPROPERTY() TObjectPtr<class UBoxComponent> Gate;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Veil;
	UPROPERTY() TObjectPtr<class UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<class UMaterialInterface> Flame;
	UPROPERTY() TObjectPtr<class UMaterialInterface> Moon;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Sigils;
};
