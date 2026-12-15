#include "RPGSkillWidget.h"
#include "RPGUIStyle.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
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
	Text->SetFont(URPGUIStyle::Get().TextFont(Size));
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
		const URPGUIStyle& UI = URPGUIStyle::Get();
		UBorder* Panel = UI.MakeWindow(WidgetTree);
		UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
		Panel->SetContent(Scroll);
		UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
		Scroll->AddChild(Rows);
		Header = MakeSkillText(WidgetTree, 22);
		Header->SetColorAndOpacity(FSlateColor(UI.Gold()));
		Rows->AddChildToVerticalBox(Header)->SetPadding(FMargin(0, 0, 0, 16));
		UHorizontalBox* Pair = nullptr;
		for (int32 Index = 0; Index < RPGSkills::SlotCount; ++Index)
		{
			if (Index % 2 == 0)
			{
				Pair = WidgetTree->ConstructWidget<UHorizontalBox>();
				Rows->AddChildToVerticalBox(Pair)->SetPadding(FMargin(0,0,0,14));
			}
			UBorder* Card = WidgetTree->ConstructWidget<UBorder>();
			Card->SetBrush(UI.Slot);
			Card->SetBrushColor(FLinearColor(.72f,.84f,1.f));
			Card->SetPadding(FMargin(18));
			UHorizontalBoxSlot* Cell = Pair->AddChildToHorizontalBox(Card);
			Cell->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			Cell->SetPadding(Index % 2 ? FMargin(7,0,0,0) : FMargin(0,0,7,0));
			UVerticalBox* Contents = WidgetTree->ConstructWidget<UVerticalBox>();
			Card->SetContent(Contents);
			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
			UVerticalBoxSlot* Body = Contents->AddChildToVerticalBox(Row);
			Body->SetPadding(FMargin(0,0,0,12));
			Body->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UImage* Icon = WidgetTree->ConstructWidget<UImage>();
			Icons.Add(Icon);
			Row->AddChildToHorizontalBox(Icon)->SetVerticalAlignment(VAlign_Top);
			UTextBlock* Text = MakeSkillText(WidgetTree, 16);
			Details.Add(Text);
			UHorizontalBoxSlot* Info = Row->AddChildToHorizontalBox(Text);
			Info->SetPadding(FMargin(16,0,0,0));
			Info->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UButton* Button = WidgetTree->ConstructWidget<UButton>();
			Button->SetStyle(UI.Action);
			Buttons.Add(Button);
			UTextBlock* Label = MakeSkillText(WidgetTree, 18);
			Label->SetAutoWrapText(false);
			Label->SetColorAndOpacity(FSlateColor(UI.Gold()));
			ButtonLabels.Add(Label);
			Button->SetContent(Label);
			Contents->AddChildToVerticalBox(Button);
		}
		Buttons[0]->OnClicked.AddDynamic(this, &URPGSkillWidget::UpgradeSlot1);
		Buttons[1]->OnClicked.AddDynamic(this, &URPGSkillWidget::UpgradeSlot2);
		Buttons[2]->OnClicked.AddDynamic(this, &URPGSkillWidget::UpgradeSlot3);
		Buttons[3]->OnClicked.AddDynamic(this, &URPGSkillWidget::UpgradeSlot4);
		UTextBlock* Hint = MakeSkillText(WidgetTree, 18);
		Hint->SetText(FText::FromString(TEXT("1~4  스킬 사용     ·     스킬은 스태미나를 소모하지 않습니다. 습득·강화는 즉시 저장됩니다.")));
		Rows->AddChildToVerticalBox(Hint)->SetPadding(FMargin(0, 0, 0, 12));
		UButton* CloseButton = WidgetTree->ConstructWidget<UButton>();
		CloseButton->SetStyle(UI.Action);
		UTextBlock* Label = MakeSkillText(WidgetTree, 18);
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
	const auto& Profile = Progression->GetProfileView();
	const int32 Points = Profile.SkillPoints;
	Header->SetText(FText::FromString(FString::Printf(TEXT("%s    |    보유 포인트 %d      ·      최대 3단계    /    습득·강화 1포인트"), Profile.bArcher ? TEXT("궁수 전용 스킬") : TEXT("검사 빙결 스킬"), Points)));
	for (int32 I = 0; I < Details.Num(); ++I)
	{
		Icons[I]->SetBrush(URPGUIStyle::Get().SkillIcon(I, Profile.bArcher));
		const ERPGSkill Skill = RPGSkills::ForSlot(Profile.bArcher, I);
		const FRPGSkillDefinition& Def = *Data->Find(Skill);
		const int32 Rank = Progression->GetSkillRank(Skill);
		const int32 PreviewRank = FMath::Max(1, Rank);
		auto Stats = [&](int32 Level)
		{
			FString Power = Skill == ERPGSkill::IceBarrier
				? FString::Printf(TEXT("최대 체력 %.0f%% 흡수"), Data->ShieldFraction(Level)*100.f)
				: FString::Printf(TEXT("%s × %.2f"), Skill == ERPGSkill::MultiShot ? TEXT("발당 공격력") :
					(Skill == ERPGSkill::EternalWinter || Skill == ERPGSkill::ArrowRain) ? TEXT("회당 공격력") : TEXT("직업 공격력"), Def.GetDamageMultiplier(Level));
			return Power + FString::Printf(TEXT("    /    재사용 %.1f초"), Def.GetCooldown(Level));
		};
		FString Text = FString::Printf(TEXT("[%d] %s   %d / 3\n%s\n%s"), I+1, *Def.Name.ToString(), Rank, *Def.Description.ToString(), *Stats(PreviewRank));
		if (Rank > 0 && Rank < 3) Text += TEXT("\n다음 단계   ") + Stats(Rank+1);
		Details[I]->SetText(FText::FromString(Text));
		Buttons[I]->SetIsEnabled(Points > 0 && Rank < 3);
		ButtonLabels[I]->SetText(FText::FromString(Rank == 3 ? TEXT("최대 강화 완료") : Points == 0 ? TEXT("레벨업으로 포인트 획득") : Rank == 0 ? TEXT("습득  ·  1포인트") : TEXT("강화  ·  1포인트")));
	}
}
void URPGSkillWidget::UpgradeSlot1() { if (Progression) Progression->LearnOrUpgradeSkill(RPGSkills::ForSlot(Progression->GetProfileView().bArcher, 0)); }
void URPGSkillWidget::UpgradeSlot2() { if (Progression) Progression->LearnOrUpgradeSkill(RPGSkills::ForSlot(Progression->GetProfileView().bArcher, 1)); }
void URPGSkillWidget::UpgradeSlot3() { if (Progression) Progression->LearnOrUpgradeSkill(RPGSkills::ForSlot(Progression->GetProfileView().bArcher, 2)); }
void URPGSkillWidget::UpgradeSlot4() { if (Progression) Progression->LearnOrUpgradeSkill(RPGSkills::ForSlot(Progression->GetProfileView().bArcher, 3)); }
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
