#include "RPGAtlasWidget.h"
#include "../RPG/RPGPlayerController.h"
#include "Widgets/Layout/SBox.h"
#include "InputCoreTypes.h"

TSharedRef<SWidget> URPGAtlasWidget::RebuildWidget()
{
	SetIsFocusable(true);
	SetVisibility(ESlateVisibility::Visible);
	return SNew(SBox);
}

int32 URPGAtlasWidget::TownAt(FVector2D Point, FVector2D Size)
{
	const double Scale=FMath::Min(Size.X/1280.,Size.Y/720.);
	if (Scale<=0) return INDEX_NONE;
	const auto Local=(Point-Size*.5)/Scale+FVector2D(640,360);
	if (Local.Y<CardTop || Local.Y>CardTop+CardHeight) return INDEX_NONE;
	for (int32 I=0;I<3;++I)
	{
		const double Offset=Local.X-CardLeft-I*CardStride;
		if (Offset>=0 && Offset<=CardWidth) return I;
	}
	return INDEX_NONE;
}

FReply URPGAtlasWidget::NativeOnMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event)
{
	if (Event.GetEffectingButton()==EKeys::LeftMouseButton)
	{
		const int32 Town=TownAt(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()),Geometry.GetLocalSize());
		if (auto* PC=Cast<ARPGPlayerController>(GetOwningPlayer())) PC->TravelTo(Town);
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(Geometry,Event);
}

FReply URPGAtlasWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key=Event.GetKey();
	if (Key==EKeys::One || Key==EKeys::Two || Key==EKeys::Three)
	{
		if (!Event.IsRepeat())
			if (auto* PC=Cast<ARPGPlayerController>(GetOwningPlayer()))
				PC->TravelTo(Key==EKeys::One ? 0 : Key==EKeys::Two ? 1 : 2);
		return FReply::Handled();
	}
	if (Event.GetKey()==EKeys::M || Event.GetKey()==EKeys::Escape)
	{
		if (!Event.IsRepeat())
			if (auto* PC=Cast<ARPGPlayerController>(GetOwningPlayer())) PC->CloseMenus();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry,Event);
}
