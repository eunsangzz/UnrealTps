#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "RPGPlayerState.generated.h"

UCLASS()
class UNREALTPS_API ARPGPlayerState : public APlayerState
{
	GENERATED_BODY()
public:
	ARPGPlayerState();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class URPGProgressionComponent> Progression;
};
