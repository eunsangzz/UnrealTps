#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "RPGEquipmentWidget.generated.h"

UCLASS()
class UNREALTPS_API URPGEquipmentWidget : public UUserWidget
{
 GENERATED_BODY()
public:
 // 0 equipment, 1 inventory, 2 blacksmith. Assigned before adding to viewport.
 int32 Kind = 0;
 UFUNCTION() void Refresh();
 void SetEnhancementTab(bool Enabled) { bEnhanceTab=Enabled; Refresh(); }
protected:
 virtual TSharedRef<SWidget> RebuildWidget() override;
 virtual void NativeConstruct() override;
 virtual void NativeDestruct() override;
 virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
 virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
 virtual void ReleaseSlateResources(bool ReleaseChildren) override;
private:
 void CreatePreview();
 FReply SelectItem(FGuid Id);
 TSharedPtr<class SVerticalBox> Items;
 TSharedPtr<class SVerticalBox> EquipmentSlots[3];
 TSharedPtr<class STextBlock> Totals;
 TSharedPtr<class STextBlock> Notice;
 TSharedPtr<class SImage> PreviewImage;
 UPROPERTY() TObjectPtr<class URPGProgressionComponent> Progression;
 UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> PreviewTarget;
 UPROPERTY() TObjectPtr<AActor> PreviewActor;
 FSlateBrush PreviewBrush;
 bool bEnhanceTab = false;
 bool bRefreshPending = false;
};
