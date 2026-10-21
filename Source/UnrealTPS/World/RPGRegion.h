#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RPGRegion.generated.h"

UCLASS()
class UNREALTPS_API ARPGRegion : public AActor
{
	GENERATED_BODY()
public:
	ARPGRegion();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UBoxComponent> Bounds;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region") FText RegionName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region") bool bSafeZone = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region", meta=(ClampMin="1")) int32 MinLevel = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region", meta=(ClampMin="1")) int32 MaxLevel = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region") FLinearColor RegionColor = FLinearColor(0.5f, 0.8f, 0.3f);
	UFUNCTION(BlueprintPure) bool ContainsPosition(FVector Position) const;
};
