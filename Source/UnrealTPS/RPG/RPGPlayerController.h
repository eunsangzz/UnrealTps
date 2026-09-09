#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "RPGPlayerController.generated.h"

UCLASS()
class UNREALTPS_API ARPGPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	void ToggleStats();
	void CloseStats();
	bool IsStatsOpen() const { return StatWidget != nullptr; }
protected:
	virtual void SetupInputComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UPROPERTY() TObjectPtr<class URPGStatWidget> StatWidget;
	bool bPreviousCursor = false;
};
