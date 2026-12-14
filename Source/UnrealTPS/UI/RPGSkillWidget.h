#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RPGSkillWidget.generated.h"

UCLASS()
class UNREALTPS_API URPGSkillWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
private:
	friend class FRPGSkillPIEVerify;
	UPROPERTY() TObjectPtr<class URPGProgressionComponent> Progression;
	UPROPERTY() TObjectPtr<class UTextBlock> Header;
	UPROPERTY() TArray<TObjectPtr<class UTextBlock>> Details;
	UPROPERTY() TArray<TObjectPtr<class UTextBlock>> ButtonLabels;
	UPROPERTY() TArray<TObjectPtr<class UButton>> Buttons;
	UFUNCTION() void Refresh();
	UFUNCTION() void UpgradeDash();
	UFUNCTION() void UpgradeNova();
	UFUNCTION() void UpgradeBarrier();
	UFUNCTION() void UpgradeWinter();
	UFUNCTION() void Close();
};
