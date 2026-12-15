#include "RPGTownWidget.h"
#include "RPGUIStyle.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../World/RPGTownNPC.h"
#include "../Character/TPSCharacter.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "InputCoreTypes.h"

namespace TownUI
{
	TSharedRef<STextBlock> Label(const FString& Value,int32 Size=17,FLinearColor Color=FLinearColor::White)
	{
		return SNew(STextBlock).Text(FText::FromString(Value)).Font(URPGUIStyle::Get().TextFont(Size))
			.ColorAndOpacity(Color).AutoWrapText(true);
	}
}
TSharedRef<SWidget> URPGTownWidget::RebuildWidget()
{
	SetIsFocusable(true);
	auto* PC = Cast<ARPGPlayerController>(GetOwningPlayer());
	Vendor = PC ? PC->GetTownService() : nullptr;
	auto* Player = Cast<ATPSCharacter>(GetOwningPlayerPawn());
	Growth = Player ? Player->GetProgression() : nullptr;
	if (!Vendor.IsValid() || !Growth.IsValid()) return SNullWidget::NullWidget;
	const auto& UI = URPGUIStyle::Get();
	const auto Role = Vendor->Service;
	const auto* Icon = Role==ERPGTownRole::Merchant ? &UI.Coin : (Role==ERPGTownRole::Alchemist || Role==ERPGTownRole::Apothecary) ? &UI.Heart : &UI.Map;
	Balance = TownUI::Label(TEXT(""),16);
	Message = TownUI::Label(TEXT(""),16,UI.Gold());
	return SNew(SOverlay)
	+SOverlay::Slot().Padding(13)
	[SNew(SBorder).BorderImage(&UI.Stone).BorderBackgroundColor(FLinearColor(.49f,.56f,.65f)).Padding(28)
	 [SNew(SVerticalBox)
	  +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)
	  [SNew(SHorizontalBox)
	   +SHorizontalBox::Slot().AutoWidth().Padding(0,0,14,0)[SNew(SImage).Image(Icon)]
	   +SHorizontalBox::Slot().FillWidth(1)[TownUI::Label(Vendor->Title(),24,UI.Gold())]
	   +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(36).HeightOverride(36)[SNew(SButton).ButtonStyle(&UI.Dismiss).OnClicked_Lambda([this](){Close();return FReply::Handled();})]]]
	  +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,20)[Balance.ToSharedRef()]
	  +SVerticalBox::Slot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Choices,SVerticalBox)]]
	  +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,12)[Message.ToSharedRef()]
	  +SVerticalBox::Slot().AutoHeight()[SNew(SButton).ButtonStyle(&UI.Action).HAlign(HAlign_Center)
		.OnClicked_Lambda([this](){Close();return FReply::Handled();})[TownUI::Label(TEXT("대화 종료    [F / Esc]"))]]
	 ]]
	+SOverlay::Slot()
	[SNew(SScaleBox).Stretch(EStretch::UserSpecified).UserSpecifiedScale(UI.FrameScale)
	 .HAlign(HAlign_Fill).VAlign(VAlign_Fill).Visibility(EVisibility::HitTestInvisible)
	 [SNew(SImage).Image(&UI.WindowFrame)]];
}
void URPGTownWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (Vendor.IsValid() && Growth.IsValid()) Refresh();
}
void URPGTownWidget::Refresh()
{
	if (!Vendor.IsValid() || !Growth.IsValid() || !Choices) return;
	const auto& UI = URPGUIStyle::Get();
	const auto& P = Growth->GetProfileView();
	Balance->SetText(FText::FromString(FString::Printf(TEXT("골드 %lld      강화석 %d      약초 %d      회복 물약 %d / %d"),
		P.Gold,P.Materials[1],P.Herbs,P.Potions,URPGEquipmentData::PotionLimit)));
	Choices->ClearChildren();
	auto Line = [&](const FString& Text,FLinearColor Ink=FLinearColor(.79f,.87f,.95f))
	{
		Choices->AddSlot().AutoHeight().Padding(0,4,0,14)[TownUI::Label(Text,17,Ink)];
	};
	auto Action = [&](const FString& Text,TFunction<void()> Run,FLinearColor Ink=FLinearColor::White)
	{
		Choices->AddSlot().AutoHeight().Padding(0,4,0,9)
		[SNew(SButton).ButtonStyle(&UI.Action).HAlign(HAlign_Center).ContentPadding(FMargin(32,11))
		 .OnClicked_Lambda([this,Run]()
		 {
			if (!Growth.IsValid() || !Vendor.IsValid()) { Close(); return FReply::Handled(); }
			Run();
			Message->SetText(FText::FromString(Growth->GetEquipmentNotice()));
			Refresh();
			return FReply::Handled();
		 })[TownUI::Label(Text,17,Ink)]];
	};
	switch (Vendor->Service)
	{
	case ERPGTownRole::Merchant:
	{
		const auto* Selected = P.Equipment.FindByPredicate([this](const auto& I){return I.Id==Pending && !I.bEquipped;});
		if (Selected)
		{
			Line(TEXT("이 장비를 팔까요? 판매한 장비는 되살 수 없습니다."));
			Line(URPGEquipmentData::ItemName(*Selected),URPGEquipmentData::GradeColor(Selected->Grade));
			Line(Growth->GetEquipmentData()->ItemStats(*Selected));
			Action(TEXT("취소하고 목록으로 돌아가기"),[this](){Pending.Invalidate();});
			Action(FString::Printf(TEXT("%d 골드에 판매 확정"),URPGEquipmentData::SalePrice(*Selected)),
				[this](){ Growth->SellGear(Vendor.Get(),Pending); Pending.Invalidate(); },UI.Gold());
			break;
		}
		Line(TEXT("쓸 만한 장비가 남았나요? 착용하지 않은 물건만 사들입니다."));
		Action(FString::Printf(TEXT("강화석 1개 구매     ·     %d 골드"),URPGEquipmentData::StonePrice),[this](){Growth->BuyStone(Vendor.Get());},UI.Gold());
		int32 Count=0;
		for (const auto& Item:P.Equipment)
		{
			if (Item.bEquipped) continue;
			++Count;
			const auto Color = URPGEquipmentData::GradeColor(Item.Grade);
			Choices->AddSlot().AutoHeight().Padding(0,5)
			[SNew(SBorder).BorderImage(&UI.Slot).Padding(15)
			 [SNew(SHorizontalBox)
			  +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
			  [TownUI::Label(URPGEquipmentData::ItemName(Item)+TEXT("\n")+Growth->GetEquipmentData()->ItemStats(Item),15,Color)]
			  +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			  [SNew(SButton).ButtonStyle(&UI.Action).ContentPadding(FMargin(36,12))
				.OnClicked_Lambda([this,Id=Item.Id](){Pending=Id;Message->SetText(FText::GetEmpty());Refresh();return FReply::Handled();})
				[TownUI::Label(FString::Printf(TEXT("판매  %d G"),URPGEquipmentData::SalePrice(Item)),16,UI.Gold())]]]];
		}
		if (!Count) Line(TEXT("판매할 장비가 없습니다. 초원이나 폐허에서 사냥해 보세요."));
		break;
	}
	case ERPGTownRole::Alchemist:
		Line(TEXT("햇살 초원의 약초로 물약을 만들어요. 전투 중에도 Q를 누르면 바로 마실 수 있어요."));
		Line(TEXT("회복 물약     ·     최대 체력 35% 회복     ·     재사용 12초"),UI.Gold());
		if (P.HerbQuestState!=2) Line(TEXT("미라의 심부름에도 약초 3개가 필요해요. 의뢰에 쓸 약초를 남겨 두세요."));
		Action(FString::Printf(TEXT("물약 1개 조제     ·     약초 1개 + %d 골드"),URPGEquipmentData::BrewPrice),[this](){Growth->BrewPotion(Vendor.Get());});
		break;
	case ERPGTownRole::Apothecary:
		Line(TEXT("먼 길을 떠나기 전 물약을 챙기세요. 약초는 필요 없어요."));
		Line(TEXT("회복 물약  ·  최대 체력 35% 회복  ·  Q 사용  ·  재사용 12초"),UI.Gold());
		Action(FString::Printf(TEXT("물약 1개 구매    ·    %d 골드"),URPGProgressionComponent::OutpostPrice),
			[this](){Growth->BuyPotion(Vendor.Get());},UI.Gold());
		break;
	case ERPGTownRole::Ranger:
		Line(TEXT("메인 퀘스트   /   두 마을의 불빛"),UI.Gold());
		if (!P.bTrailAccepted)
		{
			Line(TEXT("협곡의 화로도 숲의 등불도 꺼져 가고 있어요. 두 마을로 가는 길을 열고 불씨와 별빛을 되찾아 주세요."));
			Line(TEXT("지역별 필드 적 3마리와 던전 2곳씩  ·  경험치 800 / 골드 500"));
			Action(TEXT("두 마을의 불빛 수락"),[this](){Growth->ManageTrail(Vendor.Get());},UI.Gold());
		}
		else if (P.bTrailRewarded) Line(TEXT("두 마을의 밤길이 다시 밝아졌어요. 고맙습니다.  ·  보상 수령 완료"));
		else if (P.TrailReady()) Action(TEXT("카일에게 보고   ·   경험치 800 / 골드 500"),[this](){Growth->ManageTrail(Vendor.Get());},UI.Gold());
		else Line(Growth->TrailObjective()+TEXT("    ·    전체 진행은 M에서 확인"));
		Line(TEXT("던전 토벌   /   반복 의뢰   ·   수락 후 마지막 적을 처치하고 돌아오세요."),UI.Gold());
		for (int32 I=0;I<4;++I)
		{
			const auto Trip=ERPGExpedition(I);
			const FString Name=Growth->TripName(Trip);
			const int32 Bit=1<<I;
			if ((P.Orders&Bit) && !(P.OrdersReady&Bit)) Line(Name+TEXT("    ·    토벌 진행 중"));
			else Action(FString::Printf(TEXT("%s    ·    %s    /    %d 골드"),*Name,
				P.OrdersReady&Bit ? TEXT("보상 받기") : TEXT("토벌 수락"),Growth->OrderGold(Trip)),
				[this,Trip](){Growth->ManageOrder(Vendor.Get(),Trip);},P.OrdersReady&Bit ? UI.Gold() : FLinearColor::White);
		}
		Line(TEXT("필드 사냥   /   희귀 장비 의뢰"),UI.Gold());
		if (P.HuntKills<0)
		{
			Line(FString::Printf(TEXT("반복 의뢰   ·   필드 적 %d마리   ·   받을 장비를 선택하세요"),URPGEquipmentData::ContractGoal),UI.Gold());
			for (auto Part : {ERPGEquipmentSlot::Weapon,ERPGEquipmentSlot::Armor,ERPGEquipmentSlot::Boots})
				Action(TEXT("희귀 ")+URPGEquipmentData::SlotName(Part)+TEXT("    ·    의뢰 수락"),
					[this,Part](){Growth->ManageHunt(Vendor.Get(),Part);},URPGEquipmentData::GradeColor(ERPGGrade::Rare));
		}
		else
		{
			Line(FString::Printf(TEXT("필드 적 처치   %d / %d       보상   희귀 %s"),P.HuntKills,URPGEquipmentData::ContractGoal,*URPGEquipmentData::SlotName(P.HuntSlot)),UI.Gold());
			if (P.HuntKills==URPGEquipmentData::ContractGoal)
				Action(TEXT("보상 받기"),[this,Part=P.HuntSlot](){Growth->ManageHunt(Vendor.Get(),Part);});
		}
		break;
	}
}
void URPGTownWidget::Close()
{
	if (auto* PC=Cast<ARPGPlayerController>(GetOwningPlayer())) PC->CloseMenus();
}
FReply URPGTownWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
	if (Event.GetKey()==EKeys::Escape || Event.GetKey()==EKeys::F)
	{
		if (!Event.IsRepeat()) Close();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry,Event);
}
void URPGTownWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Choices.Reset();
	Message.Reset();
	Balance.Reset();
}
