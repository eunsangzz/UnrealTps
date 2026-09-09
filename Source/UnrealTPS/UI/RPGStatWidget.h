#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RPGStatWidget.generated.h"

UCLASS()
class UNREALTPS_API URPGStatWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
private:
	friend class FRPGPIEVerify;
	UPROPERTY() TObjectPtr<class URPGProgressionComponent> Progression;
	UPROPERTY() TObjectPtr<class UTextBlock> Summary;
	UPROPERTY() TArray<TObjectPtr<class UTextBlock>> Values;
	UPROPERTY() TArray<TObjectPtr<class UButton>> Buttons;
	UFUNCTION() void Refresh();
	UFUNCTION() void InvestHealth();
	UFUNCTION() void InvestMelee();
	UFUNCTION() void InvestRanged();
	UFUNCTION() void InvestStamina();
	UFUNCTION() void Close();
};
