#include "RPGSkillWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "../RPG/RPGPlayerState.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../Components/RPGSkillComponent.h"
#include "../Character/TPSCharacter.h"
#include "InputCoreTypes.h"

namespace
{
UTextBlock* MakeSkillText(UWidgetTree* Tree, int32 Size)
{
	UTextBlock* Text = Tree->ConstructWidget<UTextBlock>();
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = Size;
	Text->SetFont(Font);
	Text->SetAutoWrapText(true);
	return Text;
}
}

TSharedRef<SWidget> URPGSkillWidget::RebuildWidget()
{
	SetIsFocusable(true);
	if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this);
	if (!WidgetTree->RootWidget)
	{
		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
		Panel->SetBrushColor(FLinearColor(0.015f, 0.04f, 0.075f, 0.98f));
		Panel->SetPadding(FMargin(24));
		WidgetTree->RootWidget = Panel;
		UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
		Panel->SetContent(Scroll);
		UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
		Scroll->AddChild(Rows);
		Header = MakeSkillText(WidgetTree, 24);
		Rows->AddChildToVerticalBox(Header)->SetPadding(FMargin(0, 0, 0, 16));
		for (int32 Index = 0; Index < 2; ++Index)
		{
			UBorder* Card = WidgetTree->ConstructWidget<UBorder>();
			Card->SetBrushColor(FLinearColor(0.06f, 0.12f, 0.19f));
			Card->SetPadding(FMargin(18));
			Rows->AddChildToVerticalBox(Card)->SetPadding(FMargin(0, 0, 0, 14));
			UVerticalBox* Contents = WidgetTree->ConstructWidget<UVerticalBox>();
			Card->SetContent(Contents);
			UTextBlock* Text = MakeSkillText(WidgetTree, 20);
			Details.Add(Text);
			Contents->AddChildToVerticalBox(Text)->SetPadding(FMargin(0, 0, 0, 12));
			UButton* Button = WidgetTree->ConstructWidget<UButton>();
			Button->SetBackgroundColor(FLinearColor(0.15f, 0.72f, 0.95f));
			Buttons.Add(Button);
			UTextBlock* Label = MakeSkillText(WidgetTree, 20);
			Label->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
			ButtonLabels.Add(Label);
			Button->SetContent(Label);
			Contents->AddChildToVerticalBox(Button);
		}
		Buttons[0]->OnClicked.AddDynamic(this, &URPGSkillWidget::UpgradeDash);
		Buttons[1]->OnClicked.AddDynamic(this, &URPGSkillWidget::UpgradeNova);
		UTextBlock* Hint = MakeSkillText(WidgetTree, 18);
		Hint->SetText(FText::FromString(TEXT("3 · 4 : 빈 슬롯    F : 상호작용\n스킬은 스태미나를 소모하지 않습니다. 습득·강화는 즉시 저장됩니다.")));
		Rows->AddChildToVerticalBox(Hint)->SetPadding(FMargin(0, 0, 0, 12));
		UButton* CloseButton = WidgetTree->ConstructWidget<UButton>();
		UTextBlock* Label = MakeSkillText(WidgetTree, 20);
		Label->SetText(FText::FromString(TEXT("닫기  [K / Esc]     스탯창  [C]")));
		CloseButton->SetContent(Label);
		CloseButton->OnClicked.AddDynamic(this, &URPGSkillWidget::Close);
		Rows->AddChildToVerticalBox(CloseButton);
	}
	return Super::RebuildWidget();
}
void URPGSkillWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (ARPGPlayerState* State = GetOwningPlayerState<ARPGPlayerState>()) Progression = State->Progression;
	if (Progression) Progression->OnProgressionChanged.AddUniqueDynamic(this, &URPGSkillWidget::Refresh);
	Refresh();
}
void URPGSkillWidget::NativeDestruct()
{
	if (Progression) Progression->OnProgressionChanged.RemoveDynamic(this, &URPGSkillWidget::Refresh);
	Super::NativeDestruct();
}
void URPGSkillWidget::Refresh()
{
	if (!Progression || !Header) return;
	ATPSCharacter* Player = Cast<ATPSCharacter>(GetOwningPlayerPawn());
	const URPGSkillData* Data = Player ? Player->GetSkills()->GetSkillData() : GetDefault<URPGSkillData>();
	const int32 Points = Progression->GetProfile().SkillPoints;
	Header->SetText(FText::FromString(FString::Printf(TEXT("얼음 스킬  |  보유 스킬포인트 %d\n각 스킬 최대 3단계 · 습득 / 강화 비용 1포인트"), Points)));
	for (int32 I = 0; I < Details.Num(); ++I)
	{
		const ERPGSkill Skill = static_cast<ERPGSkill>(I);
		const FRPGSkillDefinition& Def = *Data->Find(Skill);
		const int32 Rank = Progression->GetSkillRank(Skill);
		const int32 PreviewRank = FMath::Max(1, Rank);
		FString Text = FString::Printf(TEXT("[%d] %s   %d / 3\n%s\n피해: 근접공격력 × %.1f   재사용: %.1f초"), I + 1, *Def.Name.ToString(), Rank,
			*Def.Description.ToString(), Def.GetDamageMultiplier(PreviewRank), Def.GetCooldown(PreviewRank));
		if (Rank > 0 && Rank < 3) Text += FString::Printf(TEXT("\n다음 단계: 피해 × %.1f / 재사용 %.1f초"), Def.GetDamageMultiplier(Rank + 1), Def.GetCooldown(Rank + 1));
		Details[I]->SetText(FText::FromString(Text));
		Buttons[I]->SetIsEnabled(Points > 0 && Rank < 3);
		ButtonLabels[I]->SetText(FText::FromString(Rank == 3 ? TEXT("최대 강화 완료") : Points == 0 ? TEXT("스킬포인트 부족 · 레벨업으로 획득") : Rank == 0 ? TEXT("습득  ·  1포인트") : TEXT("강화  ·  1포인트")));
	}
}
void URPGSkillWidget::UpgradeDash() { if (Progression) Progression->LearnOrUpgradeSkill(ERPGSkill::IceDash); }
void URPGSkillWidget::UpgradeNova() { if (Progression) Progression->LearnOrUpgradeSkill(ERPGSkill::FrostNova); }
void URPGSkillWidget::Close() { if (ARPGPlayerController* PC = Cast<ARPGPlayerController>(GetOwningPlayer())) PC->CloseMenus(); }
FReply URPGSkillWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::P || Event.GetKey() == EKeys::I)
 { if (auto* PC = Cast<ARPGPlayerController>(GetOwningPlayer())) PC->HandleEquipmentKey(Event.GetKey()); return FReply::Handled(); }
 if (Event.GetKey() == EKeys::K || Event.GetKey() == EKeys::Escape) { Close(); return FReply::Handled(); }
	if (Event.GetKey() == EKeys::C)
	{
		if (ARPGPlayerController* PC = Cast<ARPGPlayerController>(GetOwningPlayer())) PC->ToggleStats();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
