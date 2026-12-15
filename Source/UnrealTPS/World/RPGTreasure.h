#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../RPG/RPGInteractable.h"
#include "RPGTreasure.generated.h"

struct FRPGProfile;

UCLASS()
class UNREALTPS_API ARPGTreasure : public AActor, public IRPGInteractable
{
	GENERATED_BODY()
public:
	ARPGTreasure();
	static void Populate(UWorld* World, const FRPGProfile& Profile);
	static FIntPoint Progress(UWorld* World, const FRPGProfile& Profile);
	virtual bool CanInteract_Implementation(APawn* Player) const override;
	virtual FString GetInteractionText_Implementation(APawn* Player) const override;
	virtual void Interact_Implementation(APawn* Player) override;
	FName GetKey() const { return Key; }
private:
	void ShowOpened();
	FName Key;
	UPROPERTY() TObjectPtr<USceneComponent> Hinge;
	UPROPERTY() TObjectPtr<class UPointLightComponent> Glow;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Clasp;
};
