#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RPGTownWidget.generated.h"

UCLASS()
class UNREALTPS_API URPGTownWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
private:
	TSharedPtr<class SVerticalBox> Choices;
	TSharedPtr<class STextBlock> Balance;
	TSharedPtr<class STextBlock> Message;
	TWeakObjectPtr<class ARPGTownNPC> Vendor;
	TWeakObjectPtr<class URPGProgressionComponent> Growth;
	FGuid Pending;
	void Refresh();
	void Close();
};
