#include "RPGUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "Misc/Paths.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	void LoadBrush(FSlateBrush& Brush, const TCHAR* Name, int32 W=34, int32 H=34, float Slice=0.f, const TCHAR* Folder=TEXT("Fab"))
	{
		const FString Path = FString::Printf(TEXT("/Game/RPG/UI/%s/T_%s.T_%s"), Folder, Name, Name);
		ConstructorHelpers::FObjectFinder<UTexture2D> Texture(*Path);
		Brush.SetResourceObject(Texture.Object);
		Brush.SetImageSize(FVector2D(W, H));
		Brush.DrawAs = Slice > 0.f ? ESlateBrushDrawType::Box : ESlateBrushDrawType::Image;
		Brush.Margin = FMargin(Slice);
	}

	FButtonStyle ButtonSkin(FSlateBrush Base, bool bIcon=false)
	{
		FButtonStyle Result;
		const float Pad = bIcon ? 0.f : 14.f;
		Result.SetNormalPadding(FMargin(Pad,Pad*.75f));
		Result.SetPressedPadding(FMargin(Pad,Pad*.75f+1.f,Pad,FMath::Max(0.f,Pad*.75f-1.f)));
		Result.SetNormal(Base);
		Base.TintColor = FSlateColor(FLinearColor(1.65f,1.43f,1.15f));
		Result.SetHovered(Base);
		Base.TintColor = FSlateColor(FLinearColor(.65f,.73f,.92f));
		Result.SetPressed(Base);
		Base.TintColor = FSlateColor(FLinearColor(.55f,.55f,.56f));
		Result.SetDisabled(Base);
		return Result;
	}
}

URPGUIStyle::URPGUIStyle()
{
	// Use one family for Canvas measurement, Slate and UMG, including on machines without Korean fonts.
	HudFont = CreateDefaultSubobject<UFont>(TEXT("RoundUI"));
	HudFont->FontCacheType = EFontCacheType::Runtime;
	HudFont->LegacyFontSize = 10;
	HudFont->LegacyFontName = TEXT("Bold");
	const FString Fonts = FPaths::ProjectContentDir() / TEXT("RPG/UI/Fonts");
	auto& Faces = HudFont->GetMutableInternalCompositeFont().DefaultTypeface.Fonts;
	Faces.Emplace(TEXT("Bold"), Fonts / TEXT("NanumSquareRoundB.ttf"), EFontHinting::AutoLight, EFontLoadingPolicy::LazyLoad);
	Faces.Emplace(TEXT("ExtraBold"), Fonts / TEXT("NanumSquareRoundEB.ttf"), EFontHinting::AutoLight, EFontLoadingPolicy::LazyLoad);

	LoadBrush(VitalFrame, TEXT("VitalFrame"));
	LoadBrush(VitalFill, TEXT("VitalFill"));
	LoadBrush(StaminaFill, TEXT("StaminaFill"));
	LoadBrush(ExperienceFill, TEXT("ExperienceFill"));
	LoadBrush(Heart, TEXT("Heart"));
	LoadBrush(Coin, TEXT("Coin"));
	LoadBrush(Star, TEXT("Star"));
	LoadBrush(Blade, TEXT("Blade"));
	LoadBrush(Map, TEXT("Map"));
	LoadBrush(Bag, TEXT("Bag"));
	LoadBrush(Armor, TEXT("Armor"));
	LoadBrush(Stone, TEXT("Stone"), 96, 96, .1f);
	LoadBrush(WindowFrame, TEXT("WindowFrame"), 225, 225, .16f);
	LoadBrush(Slot, TEXT("Slot"), 60, 60, .15f);
	LoadBrush(SlotFrame, TEXT("SlotFrame"));
	LoadBrush(WideButton, TEXT("WideButton"), 156, 44, .125f);
	// Only slice across the width. Stacking the full-height bevels obscures multiline text.
	WideButton.Margin = FMargin(.064f, 0.f);
	LoadBrush(SmallButton, TEXT("SmallButton"), 70, 42);
	LoadBrush(Panel, TEXT("Panel"), 144, 46, .13f);
	LoadBrush(Key, TEXT("Key"));
	LoadBrush(Dash, TEXT("Dash"), 76, 76);
	LoadBrush(Nova, TEXT("Nova"), 76, 76);
	LoadBrush(Barrier, TEXT("Barrier"), 76, 76);
	LoadBrush(Winter, TEXT("Winter"), 76, 76);
	for (auto* Name : {TEXT("MultiShot"), TEXT("PiercingShot"), TEXT("ExplosiveArrow"), TEXT("ArrowRain")})
		LoadBrush(ArcherIcons.AddDefaulted_GetRef(), Name, 76, 76, 0.f, TEXT("Archer"));
	LoadBrush(Close, TEXT("Close"), 36, 36);
	LoadBrush(Divider, TEXT("Divider"), 192, 40);
	Action = ButtonSkin(WideButton);
	Plus = ButtonSkin(SmallButton);
	Dismiss = ButtonSkin(Close,true);
}

FSlateFontInfo URPGUIStyle::TextFont(int32 Size) const
{
	return FSlateFontInfo(HudFont.Get(), Size, Size >= 18 ? TEXT("ExtraBold") : TEXT("Bold"));
}

UBorder* URPGUIStyle::MakeWindow(UWidgetTree* Tree) const
{
	UOverlay* Root = Tree->ConstructWidget<UOverlay>();
	Tree->RootWidget = Root;
	UBorder* Back = Tree->ConstructWidget<UBorder>();
	Back->SetBrush(Stone);
	Back->SetBrushColor(FLinearColor(.53f,.59f,.68f,.99f));
	Back->SetPadding(FMargin(24,26));
	UOverlaySlot* ContentSlot = Root->AddChildToOverlay(Back);
	ContentSlot->SetPadding(FMargin(13));
	ContentSlot->SetHorizontalAlignment(HAlign_Fill);
	ContentSlot->SetVerticalAlignment(VAlign_Fill);
	UImage* Rim = Tree->ConstructWidget<UImage>();
	Rim->SetBrush(WindowFrame);
	UScaleBox* Scale = Tree->ConstructWidget<UScaleBox>();
	Scale->SetStretch(EStretch::UserSpecified);
	Scale->SetUserSpecifiedScale(FrameScale);
	Scale->SetVisibility(ESlateVisibility::HitTestInvisible);
	UScaleBoxSlot* Inner = CastChecked<UScaleBoxSlot>(Scale->AddChild(Rim));
	Inner->SetHorizontalAlignment(HAlign_Fill);
	Inner->SetVerticalAlignment(VAlign_Fill);
	UOverlaySlot* RimSlot = Root->AddChildToOverlay(Scale);
	RimSlot->SetHorizontalAlignment(HAlign_Fill);
	RimSlot->SetVerticalAlignment(VAlign_Fill);
	return Back;
}
