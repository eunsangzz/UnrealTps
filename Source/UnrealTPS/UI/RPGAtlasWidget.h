#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RPGAtlasWidget.generated.h"

// The HUD draws the chart using the same terrain texture as the minimap.
UCLASS()
class UNREALTPS_API URPGAtlasWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	static int32 TownAt(FVector2D Point, FVector2D Size);
	static constexpr float CardLeft = 90;
	static constexpr float CardTop = 112;
	static constexpr float CardStride = 371;
	static constexpr float CardWidth = 357;
	static constexpr float CardHeight = 68;
protected:
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
};
