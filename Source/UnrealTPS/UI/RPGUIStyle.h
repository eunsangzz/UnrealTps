#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"
#include "RPGUIStyle.generated.h"

class UBorder;
class UFont;
class UWidgetTree;

// The default object owns the brushes referenced by Canvas, Slate and UMG.
UCLASS()
class UNREALTPS_API URPGUIStyle : public UObject
{
	GENERATED_BODY()

public:
	URPGUIStyle();
	static const URPGUIStyle& Get() { return *GetDefault<URPGUIStyle>(); }
	UPROPERTY() TObjectPtr<UFont> HudFont;
	FSlateFontInfo TextFont(int32 Size) const;
	UBorder* MakeWindow(UWidgetTree* Tree) const;
	// Slate uses the source texture dimensions for nine-slice margins.
	static constexpr float FrameScale = .25f;
	static FLinearColor Gold() { return FLinearColor(1.f, .74f, .32f); }

	UPROPERTY() FSlateBrush VitalFrame;
	UPROPERTY() FSlateBrush VitalFill;
	UPROPERTY() FSlateBrush StaminaFill;
	UPROPERTY() FSlateBrush ExperienceFill;
	UPROPERTY() FSlateBrush Heart;
	UPROPERTY() FSlateBrush Coin;
	UPROPERTY() FSlateBrush Star;
	UPROPERTY() FSlateBrush Blade;
	UPROPERTY() FSlateBrush Map;
	UPROPERTY() FSlateBrush Bag;
	UPROPERTY() FSlateBrush Armor;
	UPROPERTY() FSlateBrush Stone;
	UPROPERTY() FSlateBrush WindowFrame;
	UPROPERTY() FSlateBrush Slot;
	UPROPERTY() FSlateBrush SlotFrame;
	UPROPERTY() FSlateBrush WideButton;
	UPROPERTY() FSlateBrush SmallButton;
	UPROPERTY() FSlateBrush Panel;
	UPROPERTY() FSlateBrush Key;
	UPROPERTY() FSlateBrush Dash;
	UPROPERTY() FSlateBrush Nova;
	UPROPERTY() FSlateBrush Barrier;
	UPROPERTY() FSlateBrush Winter;
	UPROPERTY() TArray<FSlateBrush> ArcherIcons;
	const FSlateBrush& SkillIcon(int32 Index, bool Archer=false) const
	{
		if (Archer && ArcherIcons.IsValidIndex(Index)) return ArcherIcons[Index];
		switch (Index)
		{
		case 0: return Dash;
		case 1: return Nova;
		case 2: return Barrier;
		case 3: return Winter;
		default: return this->Slot;
		}
	}
	UPROPERTY() FSlateBrush Close;
	UPROPERTY() FSlateBrush Divider;

	UPROPERTY() FButtonStyle Action;
	UPROPERTY() FButtonStyle Plus;
	UPROPERTY() FButtonStyle Dismiss;
};
