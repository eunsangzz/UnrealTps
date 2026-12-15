#include "RPGStatWidget.h"
#include "RPGUIStyle.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBoxSlot.h"
#include "../RPG/RPGPlayerState.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "InputCoreTypes.h"

TSharedRef<SWidget> URPGStatWidget::RebuildWidget()
{
	SetIsFocusable(true);
	if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this);
	if (!WidgetTree->RootWidget)
	{
		const URPGUIStyle& UI = URPGUIStyle::Get();
		UBorder* Panel = UI.MakeWindow(WidgetTree);
		UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
		Panel->SetContent(Scroll);
		UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
		Scroll->AddChild(Rows);
		Summary = WidgetTree->ConstructWidget<UTextBlock>();
		Summary->SetColorAndOpacity(FSlateColor(UI.Gold()));
		Summary->SetFont(UI.TextFont(19));
		Summary->SetAutoWrapText(true);
		Rows->AddChildToVerticalBox(Summary)->SetPadding(FMargin(0, 0, 0, 14));
		for (int32 Index = 0; Index < 4; ++Index)
		{
			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
			Rows->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 4));
			const FSlateBrush* Symbols[] = { &UI.Heart, &UI.Blade, &UI.Star, &UI.Armor };
			UImage* Icon = WidgetTree->ConstructWidget<UImage>();
			Icon->SetBrush(*Symbols[Index]);
			Row->AddChildToHorizontalBox(Icon)->SetVerticalAlignment(VAlign_Center);
			UTextBlock* Value = WidgetTree->ConstructWidget<UTextBlock>();
			Value->SetAutoWrapText(true);
			Value->SetFont(UI.TextFont(19));
			UBorder* Tip = WidgetTree->ConstructWidget<UBorder>();
			Tip->SetBrush(UI.Slot);
			Tip->SetPadding(FMargin(14, 10));
			UTextBlock* TipText = WidgetTree->ConstructWidget<UTextBlock>();
			TipText->SetFont(UI.TextFont(14));
			TipText->SetText(FText::FromString(TEXT("괄호 안 숫자는 투자한 스탯 포인트입니다.")));
			Tip->SetContent(TipText);
			Value->SetToolTip(Tip);
			Values.Add(Value);
			UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(Value);
			ValueSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			ValueSlot->SetPadding(FMargin(14,0));
			ValueSlot->SetVerticalAlignment(VAlign_Center);
			UButton* Button = WidgetTree->ConstructWidget<UButton>();
			Button->SetStyle(UI.Plus);
			Buttons.Add(Button);
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
			Label->SetFont(UI.TextFont(22));
			Label->SetText(FText::FromString(TEXT("  +  ")));
			Label->SetColorAndOpacity(FSlateColor(UI.Gold()));
			Button->SetContent(Label);
			Row->AddChildToHorizontalBox(Button);
		}
		Buttons[0]->OnClicked.AddDynamic(this, &URPGStatWidget::InvestHealth);
		Buttons[1]->OnClicked.AddDynamic(this, &URPGStatWidget::InvestMelee);
		Buttons[2]->OnClicked.AddDynamic(this, &URPGStatWidget::InvestRanged);
		Buttons[3]->OnClicked.AddDynamic(this, &URPGStatWidget::InvestStamina);
		UButton* CloseButton = WidgetTree->ConstructWidget<UButton>();
		UTextBlock* CloseText = WidgetTree->ConstructWidget<UTextBlock>();
		CloseButton->SetStyle(UI.Action);
		CloseText->SetFont(UI.TextFont(22));
		CloseText->SetText(FText::FromString(TEXT("닫기  [C / Esc]")));
		CloseButton->SetContent(CloseText);
		CloseButton->OnClicked.AddDynamic(this, &URPGStatWidget::Close);
		Rows->AddChildToVerticalBox(CloseButton)->SetPadding(FMargin(0, 12, 0, 0));
	}
	return Super::RebuildWidget();
}

void URPGStatWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (ARPGPlayerState* State = GetOwningPlayerState<ARPGPlayerState>()) Progression = State->Progression;
	if (Progression) Progression->OnProgressionChanged.AddUniqueDynamic(this, &URPGStatWidget::Refresh);
	Refresh();
}
void URPGStatWidget::NativeDestruct()
{
	if (Progression) Progression->OnProgressionChanged.RemoveDynamic(this, &URPGStatWidget::Refresh);
	Super::NativeDestruct();
}
void URPGStatWidget::Refresh()
{
	if (!Progression || !Summary) return;
	const FRPGProfile P = Progression->GetProfile();
	Summary->SetText(FText::FromString(FString::Printf(TEXT("%s   ·   Lv. %d\n스탯 포인트 %d     스킬 포인트 %d     골드 %lld\n방어력 %.0f     이동 속도 +%.1f%%"), P.bArcher ? TEXT("궁수") : TEXT("검사"), P.Level, P.StatPoints, P.SkillPoints, P.Gold, Progression->GetEquipmentBonus(ERPGEquipmentSlot::Armor), Progression->GetEquipmentBonus(ERPGEquipmentSlot::Boots)*100)));
	const TCHAR* Names[] = {TEXT("최대 체력"), TEXT("근접 공격력"), TEXT("원거리 공격력"), TEXT("최대 스태미나")};
	for (int32 I = 0; I < Values.Num(); ++I)
	{
		Values[I]->SetText(FText::FromString(FString::Printf(TEXT("%s   %.0f  (+%d)"), Names[I], Progression->GetStat(static_cast<ERPGStat>(I)), P.Investments[I])));
		Buttons[I]->SetIsEnabled(P.StatPoints > 0);
	}
}
void URPGStatWidget::InvestHealth() { if (Progression) Progression->InvestStat(ERPGStat::Health); }
void URPGStatWidget::InvestMelee() { if (Progression) Progression->InvestStat(ERPGStat::Melee); }
void URPGStatWidget::InvestRanged() { if (Progression) Progression->InvestStat(ERPGStat::Ranged); }
void URPGStatWidget::InvestStamina() { if (Progression) Progression->InvestStat(ERPGStat::Stamina); }
void URPGStatWidget::Close() { if (ARPGPlayerController* PC = Cast<ARPGPlayerController>(GetOwningPlayer())) PC->CloseStats(); }
FReply URPGStatWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::P || Event.GetKey() == EKeys::I)
 { if (auto* PC = Cast<ARPGPlayerController>(GetOwningPlayer())) PC->HandleEquipmentKey(Event.GetKey()); return FReply::Handled(); }
 if (Event.GetKey() == EKeys::K)
	{
		if (ARPGPlayerController* PC = Cast<ARPGPlayerController>(GetOwningPlayer())) PC->ToggleSkills();
		return FReply::Handled();
	}
	if (Event.GetKey() == EKeys::C || Event.GetKey() == EKeys::Escape) { Close(); return FReply::Handled(); }
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
