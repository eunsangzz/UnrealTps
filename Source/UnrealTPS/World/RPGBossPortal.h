#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../RPG/RPGInteractable.h"
#include "RPGBossPortal.generated.h"

UCLASS()
class UNREALTPS_API ARPGBossPortal : public AActor, public IRPGInteractable
{
	GENERATED_BODY()
public:
	ARPGBossPortal();
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bReturnToTown=false;
	virtual bool CanInteract_Implementation(APawn* Player) const override;
	virtual void Interact_Implementation(APawn* Player) override;
	virtual FString GetInteractionText_Implementation(APawn* Player) const override;
private:
	UPROPERTY() TObjectPtr<class USphereComponent> InteractionSphere;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Crystal;
	UPROPERTY() TObjectPtr<class UPointLightComponent> Glow;
	bool bTravelling=false;
};
