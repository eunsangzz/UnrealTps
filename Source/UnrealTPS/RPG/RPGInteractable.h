#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "RPGInteractable.generated.h"

UINTERFACE(BlueprintType, Blueprintable)
class UNREALTPS_API URPGInteractable : public UInterface
{
	GENERATED_BODY()
};

// NPCs and pickups can implement this when those content systems are added.
class UNREALTPS_API IRPGInteractable
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Interaction") bool CanInteract(APawn* Interactor) const;
	virtual bool CanInteract_Implementation(APawn* Interactor) const;
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Interaction") void Interact(APawn* Interactor);
	virtual void Interact_Implementation(APawn* Interactor);
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Interaction") FString GetInteractionText(APawn* Interactor) const;
	virtual FString GetInteractionText_Implementation(APawn* Interactor) const;
};
