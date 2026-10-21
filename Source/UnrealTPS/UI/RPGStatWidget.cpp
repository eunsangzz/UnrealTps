#include "RPGStatWidget.h"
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
		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
		Panel->SetBrushColor(FLinearColor(0.025f, 0.035f, 0.055f, 0.98f));
		Panel->SetPadding(FMargin(28));
		WidgetTree->RootWidget = Panel;
		UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
		Panel->SetContent(Rows);
		Summary = WidgetTree->ConstructWidget<UTextBlock>();
		FSlateFontInfo SummaryFont = Summary->GetFont();
		SummaryFont.Size = 22;
		Summary->SetFont(SummaryFont);
		Rows->AddChildToVerticalBox(Summary)->SetPadding(FMargin(0, 0, 0, 24));
		for (int32 Index = 0; Index < 4; ++Index)
		{
			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
			Rows->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 8));
			UTextBlock* Value = WidgetTree->ConstructWidget<UTextBlock>();
			FSlateFontInfo ValueFont = Value->GetFont();
			ValueFont.Size = 22;
			Value->SetFont(ValueFont);
			Values.Add(Value);
			Row->AddChildToHorizontalBox(Value)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UButton* Button = WidgetTree->ConstructWidget<UButton>();
			Button->SetBackgroundColor(FLinearColor(0.95f, 0.72f, 0.12f));
			Buttons.Add(Button);
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
			Label->SetText(FText::FromString(TEXT("  +  ")));
			Label->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
			Button->SetContent(Label);
			Row->AddChildToHorizontalBox(Button);
		}
		Buttons[0]->OnClicked.AddDynamic(this, &URPGStatWidget::InvestHealth);
		Buttons[1]->OnClicked.AddDynamic(this, &URPGStatWidget::InvestMelee);
		Buttons[2]->OnClicked.AddDynamic(this, &URPGStatWidget::InvestRanged);
		Buttons[3]->OnClicked.AddDynamic(this, &URPGStatWidget::InvestStamina);
		UButton* CloseButton = WidgetTree->ConstructWidget<UButton>();
		UTextBlock* CloseText = WidgetTree->ConstructWidget<UTextBlock>();
		CloseText->SetText(FText::FromString(TEXT("Close  [C / Esc]")));
		CloseButton->SetContent(CloseText);
		CloseButton->OnClicked.AddDynamic(this, &URPGStatWidget::Close);
		Rows->AddChildToVerticalBox(CloseButton)->SetPadding(FMargin(0, 24, 0, 0));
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
	Summary->SetText(FText::FromString(FString::Printf(TEXT("CHARACTER  /  LEVEL %d\nStat points: %d   Skill points: %d\nGold: %lld\nDefense: %.0f   Move speed: +%.1f%%"), P.Level, P.StatPoints, P.SkillPoints, P.Gold, Progression->GetEquipmentBonus(ERPGEquipmentSlot::Armor), Progression->GetEquipmentBonus(ERPGEquipmentSlot::Boots)*100)));
	const TCHAR* Names[] = {TEXT("Max Health"), TEXT("Melee Attack"), TEXT("Ranged Attack"), TEXT("Max Stamina")};
	for (int32 I = 0; I < Values.Num(); ++I)
	{
		Values[I]->SetText(FText::FromString(FString::Printf(TEXT("%s   %.0f  (+%d)"), Names[I], Progression->GetStat(static_cast<ERPGStat>(I)), P.Investments[I])));
		Values[I]->SetToolTipText(FText::FromString(TEXT("Parentheses show the number of stat points invested.")));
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
