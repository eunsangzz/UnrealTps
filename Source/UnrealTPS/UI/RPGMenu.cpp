#include "RPGMenu.h"
#include "RPGUIStyle.h"
#include "../Components/RPGSkillComponent.h"
#include "../RPG/RPGEquipmentData.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../Character/TPSCharacter.h"
#include "Widgets/Layout/SScrollBox.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../World/RPGWorldGameMode.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

ARPGMenuMode::ARPGMenuMode()
{
	PlayerControllerClass = ARPGMenuController::StaticClass();
	DefaultPawnClass = nullptr;
	SpectatorClass = nullptr;
}

bool ARPGMenuMode::StartsOnRoster() const
{
	return UGameplayStatics::HasOption(OptionsString, TEXT("Roster"));
}

void ARPGMenuController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController() || GetNetMode() != NM_Standalone) return;
	Menu = CreateWidget<URPGMenuWidget>(this);
	if (!Menu) return;
	Menu->AddToViewport(100);
	bShowMouseCursor = true;
	FlushPressedKeys();
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Menu->TakeWidget());
	SetInputMode(Mode);
}

void ARPGMenuController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Menu) Menu->RemoveFromParent();
	Menu = nullptr;
	Super::EndPlay(Reason);
}

namespace Windwood
{
	const FLinearColor Gold(1.f,.71f,.30f);
	const FLinearColor Pearl(.99f,.94f,.80f);
	const FLinearColor Ash(.68f,.73f,.76f);
	const FLinearColor Ink(.009f,.018f,.036f,.96f);

	TSharedRef<STextBlock> Text(const FString& Caption, int32 Size, FLinearColor Color, int32 Tracking=0)
	{
		auto Font = URPGUIStyle::Get().TextFont(Size);
		Font.LetterSpacing = Tracking;
		return SNew(STextBlock).Text(FText::FromString(Caption)).Font(Font).ColorAndOpacity(Color)
			.Justification(ETextJustify::Center).ShadowOffset(FVector2D(0,2)).ShadowColorAndOpacity(FLinearColor(0,0,0,.75f));
	}

	const FSlateBrush* White() { return FCoreStyle::Get().GetBrush("WhiteBrush"); }

	TSharedRef<SWidget> Rule(float Width)
	{
		auto Line = [Width]()
		{
			return SNew(SBox).WidthOverride(Width).HeightOverride(1)
				[SNew(SImage).Image(White()).ColorAndOpacity(FLinearColor(.84f,.55f,.21f,.78f))];
		};
		return SNew(SHorizontalBox)
			+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Line()]
			+SHorizontalBox::Slot().AutoWidth().Padding(12,0)
				[SNew(SBox).WidthOverride(26).HeightOverride(26)[SNew(SImage).Image(&URPGUIStyle::Get().Star)]]
			+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Line()];
	}

	void Photo(FSlateBrush& Brush, const TCHAR* Name)
	{
		const FString Path = FString(TEXT("/Game/RPG/UI/Menu/T_")) + Name;
		Brush.SetResourceObject(LoadObject<UTexture2D>(nullptr,*Path));
		Brush.SetImageSize(FVector2D(1920,1080));
		Brush.DrawAs = ESlateBrushDrawType::Image;
	}

	TSharedRef<SWidget> Fill(const FSlateBrush& Brush, FLinearColor Tint)
	{
		return SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)
			.Visibility(EVisibility::HitTestInvisible)
			[SNew(SImage).Image(&Brush).ColorAndOpacity(Tint)];
	}
}

TSharedRef<SWidget> URPGMenuWidget::RebuildWidget()
{
	SetIsFocusable(true);
	SetVisibility(ESlateVisibility::Visible);
	auto* PC = Cast<ARPGPlayerController>(GetOwningPlayer());
	bPausedGame = PC != nullptr;
	bStorage = false;
	bLivePreview = URPGMenuPreferences::ReadPreview();
	bSettings = false;
	auto Root = SNew(SOverlay);
	if (!bPausedGame)
	{
		Windwood::Photo(Landscape, TEXT("Windwood"));
		Windwood::Photo(Aurora, TEXT("Aurora"));
		Windwood::Photo(Sparrow, TEXT("Sparrow"));
		Root->AddSlot()[Windwood::Fill(Landscape,FLinearColor(.36f,.40f,.50f))];
	}
	Root->AddSlot()[SNew(SImage).Image(Windwood::White()).ColorAndOpacity_Lambda([this]()
	{
		return FSlateColor(FLinearColor(.003f,.008f,.022f,bPausedGame ? .66f : bRoster ? .80f : .56f));
	})];
	Root->AddSlot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
		[SNew(SBox).WidthOverride(1280).HeightOverride(720)
			[SNew(SOverlay)
			+SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SAssignNew(Page,SBox)]
			+SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,0,0,13)
				[SAssignNew(Message,STextBlock).Font(URPGUIStyle::Get().TextFont(16))
				.ColorAndOpacity(FLinearColor(1,.53f,.32f)).ShadowOffset(FVector2D(1,1))]]]];
	if (PC) Page->SetContent(PausePage());
	else
	{
		const auto* Mode = GetWorld()->GetAuthGameMode<ARPGMenuMode>();
		ShowRoster(Mode && Mode->StartsOnRoster());
	}
	return Root;
}

void URPGMenuWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	RemovePreview();
	BagList.Reset(); StorageList.Reset(); BagCaption.Reset(); StorageCaption.Reset(); StorageStatus.Reset();
	Page.Reset();
	Message.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

TSharedRef<SWidget> URPGMenuWidget::Action(const TCHAR* Label, FSimpleDelegate Callback, bool Primary, bool Enabled)
{
	using namespace Windwood;
	return SNew(SBox).WidthOverride(278).HeightOverride(60)
		[SNew(SBorder).BorderImage(White()).Padding(Primary ? 2.f : 1.f)
		.BorderBackgroundColor(Primary ? Gold : FLinearColor(.36f,.31f,.22f))
		[SNew(SButton).ButtonStyle(&URPGUIStyle::Get().Action).IsFocusable(false).IsEnabled(Enabled)
			.HAlign(HAlign_Center).VAlign(VAlign_Center)
			.OnClicked_Lambda([Callback](){ Callback.ExecuteIfBound(); return FReply::Handled(); })
			[Text(Label,19,Primary ? Gold : Pearl,80)]]];
}

namespace Windwood
{
	const TCHAR* Town(uint8 Index)
	{
		switch (Index)
		{
		case 1: return TEXT("화롯골");
		case 2: return TEXT("달샘 마을");
		default: return TEXT("바람숲 마을");
		}
	}

	TSharedRef<SWidget> Line()
	{
		return SNew(SBox).HeightOverride(1)
			[SNew(SImage).Image(White()).ColorAndOpacity(FLinearColor(.57f,.39f,.18f,.55f))];
	}

	TSharedRef<SWidget> Panel(TSharedRef<SWidget> Body)
	{
		return SNew(SBorder).BorderImage(White()).Padding(1).BorderBackgroundColor(FLinearColor(.43f,.31f,.16f,.76f))
			[SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Ink).Padding(FMargin(21,18))[Body]];
	}
}

TSharedRef<SWidget> URPGMenuWidget::CharacterCard(const FRPGCharacterSlot& Build)
{
	using namespace Windwood;
	const FGuid Id = Build.CharacterId;
	const auto Role = FString::Printf(TEXT("%s   ·   Lv. %d"),Build.bArcher ? TEXT("궁수") : TEXT("검사"),Build.Level);
	return SNew(SBox).HeightOverride(115)
	[SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").IsFocusable(false).ContentPadding(0)
		.OnClicked_Lambda([this,Id](){ SelectCard(Id); return FReply::Handled(); })
		[SNew(SBorder).BorderImage(White()).Padding(2).BorderBackgroundColor(PreviewId==Id ? Gold : FLinearColor(.14f,.16f,.2f))
			[SNew(SBorder).BorderImage(White()).Padding(5).BorderBackgroundColor(PreviewId==Id ? FLinearColor(.059f,.063f,.08f) : Ink)
				[SNew(SHorizontalBox)
					+SHorizontalBox::Slot().AutoWidth()
						[SNew(SBox).WidthOverride(85)[Fill(Build.bArcher ? Sparrow : Aurora,PreviewId==Id ? FLinearColor::White : FLinearColor(.62f,.62f,.62f))]]
					+SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(13,0,0,0)
						[SNew(SVerticalBox)
							+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[Text(Build.bArcher ? TEXT("스패로우") : TEXT("오로라"),19,Pearl)]
							+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,5)[Text(Role,14,Gold)]
							+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[Text(Town(Build.LastTown),13,Ash)]]
					+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0,6,5,0)
						[SNew(SBox).WidthOverride(24).HeightOverride(24)
						[SNew(SImage).Image(&URPGUIStyle::Get().Star).Visibility(PreviewId==Id ? EVisibility::Visible : EVisibility::Hidden)]]]]]];
}

TSharedRef<SWidget> URPGMenuWidget::CharacterDetails(const FRPGCharacterSlot& Build)
{
	using namespace Windwood;
	auto Body = SNew(SVerticalBox);
	auto Add = [&](TSharedRef<SWidget> Row, float Gap)
	{
		Body->AddSlot().AutoHeight().Padding(0,Gap,0,0)[Row];
	};
	Add(SNew(SHorizontalBox)
		+SHorizontalBox::Slot().VAlign(VAlign_Center)[Text(Build.bArcher ? TEXT("스패로우") : TEXT("오로라"),23,Pearl,45)]
		+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[Text(FString::Printf(TEXT("%s   Lv. %d"),Build.bArcher ? TEXT("궁수") : TEXT("검사"),Build.Level),16,Gold)],0);
	Add(Line(),13);
	Add(Text(TEXT("착용 장비"),16,Gold,60),12);
	for (auto Part : {ERPGEquipmentSlot::Weapon, ERPGEquipmentSlot::Armor, ERPGEquipmentSlot::Boots})
	{
		const auto* Item = Build.Equipment.FindByPredicate([Part](const auto& Entry){ return Entry.Slot==Part && Entry.bEquipped; });
		const auto Title = Item ? URPGEquipmentData::ItemName(*Item) : FString(TEXT("미착용"));
		Add(SNew(SHorizontalBox)
			+SHorizontalBox::Slot().AutoWidth()[Text(URPGEquipmentData::SlotName(Part),14,Ash)]
			+SHorizontalBox::Slot().HAlign(HAlign_Right)[Text(Title,14,Item ? URPGEquipmentData::GradeColor(Item->Grade) : Ash)],8);
	}
	Add(Line(),14);
	Add(Text(TEXT("전용 스킬"),16,Gold,60),12);
	const auto* Skills = GetDefault<URPGSkillComponent>()->GetSkillData();
	for (int32 I=0; I<RPGSkills::SlotCount; ++I)
	{
		const auto* Def = Skills->Find(RPGSkills::ForSlot(Build.bArcher,I));
		const int32 Rank = Build.SkillRanks.IsValidIndex(I) ? Build.SkillRanks[I] : 0;
		Add(SNew(SHorizontalBox)
			+SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(34).HeightOverride(34)
				[SNew(SImage).Image(&URPGUIStyle::Get().SkillIcon(I,Build.bArcher))]]
			+SHorizontalBox::Slot().VAlign(VAlign_Center).HAlign(HAlign_Left).Padding(11,0)
				[Text(Def ? Def->Name.ToString() : TEXT("빈 슬롯"),15,Pearl)]
			+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[Text(Rank ? FString::Printf(TEXT("%d단계"),Rank) : TEXT("미습득"),14,Rank ? Gold : Ash)],9);
	}
	return Panel(Body);
}

TSharedRef<SWidget> URPGMenuWidget::CharacterView(const FRPGCharacterSlot& Build)
{
	using namespace Windwood;
	UpdatePreview(Build);
	if (!Stage)
	{
		return SNew(SBox).WidthOverride(345).HeightOverride(420)
			[SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Gold).Padding(1)
				[Fill(Build.bArcher ? Sparrow : Aurora,FLinearColor::White)]];
	}
	auto Rotate = [&](float Angle, const TCHAR* Label)
	{
		return SNew(SBox).WidthOverride(50).HeightOverride(40)
			[SNew(SButton).ButtonStyle(&URPGUIStyle::Get().Plus).IsFocusable(false).ContentPadding(0)
				.HAlign(HAlign_Center).VAlign(VAlign_Center)
				.OnClicked_Lambda([this,Angle](){ Turn(Angle); return FReply::Handled(); })
				[Text(Label,16,Gold)]];
	};
	return SNew(SBox).WidthOverride(475).HeightOverride(475)
		[SNew(SOverlay)
			+SOverlay::Slot()[SNew(SImage).Image(&LivePortrait)]
			+SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(0,0,0,14)[Rotate(-30,TEXT("Q"))]
			+SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0,0,0,14)[Rotate(30,TEXT("E"))]];
}

TSharedRef<SWidget> URPGMenuWidget::RosterPage()
{
	using namespace Windwood;
	auto* Store = GetGameInstance()->GetSubsystem<URPGSaveSubsystem>();
	const auto& Profile = Store->MenuProfile();
	if (Store->IsWriteBlocked())
		Message->SetText(FText::FromString(TEXT("저장 파일을 불러올 수 없습니다. 원본을 보호하기 위해 입장이 중단되었습니다.")));
	const auto* Build = Profile.FindCharacter(PreviewId);
	if (!Build) return Text(TEXT("캐릭터 정보를 불러오지 못했습니다."),18,Gold);
	auto List = SNew(SVerticalBox);
	List->AddSlot().AutoHeight().HAlign(HAlign_Left)[Text(TEXT("보유 캐릭터"),18,Gold,70)];
	for (const auto* Entry : Profile.Roster())
		List->AddSlot().AutoHeight().Padding(0,14,0,0)[CharacterCard(*Entry)];
	const auto View = CharacterView(*Build);
	auto Main = SNew(SVerticalBox);
	Main->AddSlot().AutoHeight().HAlign(HAlign_Center)[Text(TEXT("캐릭터 선택"),29,Pearl,100)];
	Main->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,5)[Rule(123)];
	Main->AddSlot().AutoHeight()
		[SNew(SBox).WidthOverride(1184).HeightOverride(475)
			[SNew(SHorizontalBox)
				+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(336)[List]]
				+SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[View]
				+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(336)[CharacterDetails(*Build)]]]];
	Main->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,13,0,0)
		[SNew(SHorizontalBox)
			+SHorizontalBox::Slot().AutoWidth().Padding(9,0)[Action(TEXT("뒤로"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::Back),false)]
			+SHorizontalBox::Slot().AutoWidth().Padding(9,0)[Action(TEXT("설정"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::OpenSettings),false)]
			+SHorizontalBox::Slot().AutoWidth().Padding(9,0)[Action(TEXT("게임 입장"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::Confirm),true,!Store->IsWriteBlocked())]];
	Main->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,11,0,0)
		[Text(Stage ? TEXT("방향키  선택     ·     Q / E  회전     ·     Enter  입장     ·     Esc  뒤로") :
			TEXT("방향키  선택     ·     Enter  입장     ·     Esc  뒤로"),14,Ash)];
	return Main;
}

TSharedRef<SWidget> URPGMenuWidget::FrontPage()
{
	using namespace Windwood;
	if (bRoster) return RosterPage();
	auto Main = SNew(SVerticalBox);
	auto Center = [&](TSharedRef<SWidget> Widget, float Gap)
	{
		Main->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,Gap,0,0)[Widget];
	};
	Center(Text(TEXT("WINDWOOD"),18,Gold,520),0);
	Center(Text(TEXT("바람숲의 서약"),62,Pearl,105),8);
	Center(Rule(183),14);
	Center(Action(TEXT("게임 시작"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::Confirm),true),48);
	Center(Action(TEXT("설정"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::OpenSettings),false),12);
	Center(Action(TEXT("게임 종료"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::QuitOrReturn,true),false),12);
	return Main;
}

TSharedRef<SWidget> URPGMenuWidget::SettingsPage()
{
	using namespace Windwood;
	return Panel(SNew(SVerticalBox)
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Text(TEXT("설정"),26,Pearl,100)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,10,0,20)[Rule(180)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Text(TEXT("캐릭터 선택창  ·  실시간 3D 미리보기"),19,Gold)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,14,0,6)
			[Text(bLivePreview ? TEXT("현재 켜짐") : TEXT("현재 꺼짐"),17,bLivePreview ? FLinearColor(.43f,1.f,.73f) : Pearl)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(10,0,10,20)
			[Text(bLivePreview ? TEXT("캐릭터의 대기 동작을 보고 모델을 회전할 수 있습니다.") :
				TEXT("초상화만 표시하며 미리보기용 3D 렌더링을 중지합니다."),14,Ash)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[Action(bLivePreview ? TEXT("미리보기 끄기") : TEXT("미리보기 켜기"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::TogglePreview),true)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,12)
			[Action(TEXT("뒤로"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::Back),false)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[Text(TEXT("Enter  변경 및 저장     ·     Esc  뒤로"),14,Ash)]);
}

void URPGMenuWidget::RefreshPage()
{
	if (!Page) return;
	if (bSettings || !bRoster) RemovePreview();
	Page->SetContent(bStorage ? StoragePage() : bSettings ? SettingsPage() : bPausedGame ? PausePage() : FrontPage());
}

void URPGMenuWidget::OpenSettings()
{
	if (bLeaving || bSettings || bStorage) return;
	bSettings = true;
	Message->SetText(FText::GetEmpty());
	RefreshPage();
}

void URPGMenuWidget::TogglePreview()
{
	if (!bSettings || bLeaving) return;
	if (!URPGMenuPreferences::WritePreview(!bLivePreview))
	{
		Message->SetText(FText::FromString(TEXT("설정을 저장하지 못했습니다. 다시 시도하세요.")));
		return;
	}
	bLivePreview = !bLivePreview;
	Message->SetText(FText::GetEmpty());
	RefreshPage();
}

void URPGMenuWidget::OpenStorage(bool FromInventory)
{
	auto* PC = Cast<ARPGPlayerController>(GetOwningPlayer());
	if (!PC || !bPausedGame || bSettings || bLeaving || bStorage || !PC->CanUseTownMenu()) return;
	bFromInventory = FromInventory;
	bStorage = true;
	Message->SetText(FText::GetEmpty());
	RefreshPage();
}

TSharedRef<SWidget> URPGMenuWidget::StoragePage()
{
	using namespace Windwood;
	auto Column = [](TSharedPtr<STextBlock>& Heading, TSharedPtr<SScrollBox>& List)
	{
		return Panel(SNew(SVerticalBox)
			+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[SAssignNew(Heading,STextBlock)
				.Font(URPGUIStyle::Get().TextFont(19)).ColorAndOpacity(Gold)]
			+SVerticalBox::Slot().AutoHeight().Padding(0,12)[Line()]
			+SVerticalBox::Slot().FillHeight(1)[SAssignNew(List,SScrollBox)]);
	};
	auto Main = SNew(SVerticalBox);
	Main->AddSlot().AutoHeight().HAlign(HAlign_Center)[Text(TEXT("계정 공용 창고"),28,Pearl,100)];
	Main->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,5)[Rule(143)];
	Main->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,16)
		[Text(TEXT("미착용 장비만 맡길 수 있습니다. 골드와 재료, 물약은 이미 공유됩니다."),15,Ash)];
	Main->AddSlot().AutoHeight()[SNew(SBox).WidthOverride(1120).HeightOverride(415)
		[SNew(SHorizontalBox)
			+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,10,0)[Column(BagCaption,BagList)]
			+SHorizontalBox::Slot().FillWidth(1).Padding(10,0,0,0)[Column(StorageCaption,StorageList)]]];
	Main->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,14)
		[SAssignNew(StorageStatus,STextBlock).Font(URPGUIStyle::Get().TextFont(15)).ColorAndOpacity(Gold)
			.Text(FText::FromString(TEXT("맡기거나 찾으면 바로 저장됩니다.")))];
	Main->AddSlot().AutoHeight().HAlign(HAlign_Center)
		[Action(bFromInventory ? TEXT("가방으로 돌아가기") : TEXT("뒤로"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::Back),false)];
	RefreshStorage();
	return Main;
}

void URPGMenuWidget::RefreshStorage()
{
	using namespace Windwood;
	const auto* Growth = CastChecked<ATPSCharacter>(GetOwningPlayerPawn())->GetProgression();
	const auto& P = Growth->GetProfileView();
	const auto& UI = URPGUIStyle::Get();
	BagCaption->SetText(FText::FromString(FString::Printf(TEXT("%s의 가방    ·    %d개"),P.bArcher ? TEXT("스패로우") : TEXT("오로라"),P.Equipment.Num())));
	StorageCaption->SetText(FText::FromString(FString::Printf(TEXT("공용 창고    ·    %d개"),P.SharedStorage.Num())));
	auto Populate = [&](SScrollBox& List, const TArray<FRPGEquipmentInstance>& Items, bool Deposit)
	{
		List.ClearChildren();
		if (Items.IsEmpty())
		{
			List.AddSlot().HAlign(HAlign_Center).Padding(0,115)
				[Text(Deposit ? TEXT("가방에 장비가 없습니다.") : TEXT("창고가 비어 있습니다.\n가방에서 장비를 맡겨 보세요."),16,Ash)];
		}
		for (const auto& Item : Items)
		{
			auto Info = SNew(SVerticalBox);
			Info->AddSlot().AutoHeight().HAlign(HAlign_Left)[Text(URPGEquipmentData::ItemName(Item),16,URPGEquipmentData::GradeColor(Item.Grade))];
			Info->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0,4,0,0)[Text(Growth->GetEquipmentData()->ItemStats(Item),13,Ash)];
			FString Extra;
			if (Item.Special == ERPGSpecialOption::EmberBurst) Extra = TEXT("화염 폭발");
			if (Item.Special == ERPGSpecialOption::StarReflux) Extra = TEXT("별빛 환류");
			if (Item.Failures)
			{
				if (!Extra.IsEmpty()) Extra += TEXT("    ·    ");
				Extra += FString::Printf(TEXT("강화 실패 보정 %d회"),Item.Failures);
			}
			if (!Extra.IsEmpty()) Info->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0,4,0,0)[Text(Extra,13,Gold)];
			const auto* Icon = Item.Slot==ERPGEquipmentSlot::Weapon ? &UI.Blade : Item.Slot==ERPGEquipmentSlot::Armor ? &UI.Armor : &UI.Bag;
			List.AddSlot().Padding(0,0,6,9)
				[SNew(SBorder).BorderImage(White()).BorderBackgroundColor(FLinearColor(.032f,.047f,.073f)).Padding(12)
					[SNew(SHorizontalBox)
						+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[SNew(SBox).WidthOverride(36).HeightOverride(36)[SNew(SImage).Image(Icon)]]
						+SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Info]
						+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[SNew(SBox).WidthOverride(104).HeightOverride(44)
								[SNew(SButton).ButtonStyle(&UI.Action).IsFocusable(false).IsEnabled(!Item.bEquipped)
									.HAlign(HAlign_Center).VAlign(VAlign_Center)
									.OnClicked_Lambda([this,Id=Item.Id,Deposit](){ MoveItem(Id,Deposit); return FReply::Handled(); })
									[Text(Item.bEquipped ? TEXT("착용 중") : Deposit ? TEXT("맡기기") : TEXT("찾기"),15,Item.bEquipped ? Ash : Gold)]]]]];
		}
	};
	Populate(*BagList,P.Equipment,true);
	Populate(*StorageList,P.SharedStorage,false);
}

bool URPGMenuWidget::MoveItem(FGuid Id, bool Deposit)
{
	if (!bStorage || !StorageStatus) return false;
	auto* Hero = Cast<ATPSCharacter>(GetOwningPlayerPawn());
	auto* Growth = Hero ? Hero->GetProgression() : nullptr;
	if (!Growth || !Growth->TransferGear(Id,Deposit))
	{
		StorageStatus->SetText(FText::FromString(TEXT("장비를 옮기지 못했습니다. 장비 상태와 저장 가능 여부를 확인하세요.")));
		return false;
	}
	RefreshStorage();
	const auto& P = Growth->GetProfileView();
	const auto& Moved = Deposit ? P.SharedStorage.Last() : P.Equipment.Last();
	StorageStatus->SetText(FText::FromString(URPGEquipmentData::ItemName(Moved) +
		(Deposit ? TEXT("    ·    창고에 맡겼습니다.") : TEXT("    ·    가방으로 찾았습니다."))));
	return true;
}

TSharedRef<SWidget> URPGMenuWidget::PausePage()
{
	using namespace Windwood;
	const bool CanLeave = CastChecked<ARPGPlayerController>(GetOwningPlayer())->CanReturnToRoster();
	return SNew(SBorder).BorderImage(White()).BorderBackgroundColor(FLinearColor(.44f,.32f,.16f)).Padding(1)
		[SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Ink).Padding(FMargin(44,34))
		[SNew(SVerticalBox)
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Text(TEXT("일시 정지"),27,Pearl,120)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,10,0,20)[Rule(103)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Action(TEXT("계속하기"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::Back),true)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,12)
			[Action(TEXT("공용 창고"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::OpenStorage,false),false,CanLeave)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,12)
			[Action(TEXT("캐릭터 선택"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::QuitOrReturn,false),false,CanLeave)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,12)
			[Action(TEXT("설정"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::OpenSettings),false)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[Action(TEXT("게임 종료"),FSimpleDelegate::CreateUObject(this,&URPGMenuWidget::QuitOrReturn,true),false)]
		+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,19,0,0)
			[Text(CanLeave ? TEXT("캐릭터 선택 또는 종료 시 자동 저장") : TEXT("창고와 캐릭터 변경은 마을에서 전투 종료 5초 후 가능"),13,Ash)]]];
}

void URPGMenuWidget::ShowRoster(bool Show)
{
	if (bPausedGame || bLeaving || bSettings || !Page) return;
	bRoster = Show;
	Message->SetText(FText::GetEmpty());
	if (Show) PreviewId = GetGameInstance()->GetSubsystem<URPGSaveSubsystem>()->MenuProfile().CharacterId;
	RefreshPage();
}

void URPGMenuWidget::SelectCard(FGuid Id)
{
	if (!bRoster || bLeaving || bSettings || Id==PreviewId) return;
	const auto& Profile = GetGameInstance()->GetSubsystem<URPGSaveSubsystem>()->MenuProfile();
	if (!Profile.FindCharacter(Id)) return;
	PreviewId = Id;
	RefreshPage();
}

void URPGMenuWidget::Confirm()
{
	if (bLeaving) return;
	if (bStorage) return;
	if (bSettings) { TogglePreview(); return; }
	if (bPausedGame) { Back(); return; }
	if (!bRoster) { ShowRoster(true); return; }
	auto* Store = GetGameInstance()->GetSubsystem<URPGSaveSubsystem>();
	if (Store->IsWriteBlocked()) return;
	if (!Store->ConfirmCharacter(PreviewId))
	{
		Message->SetText(FText::FromString(TEXT("캐릭터 선택을 저장하지 못했습니다. 다시 시도하세요.")));
		return;
	}
	bLeaving = true;
	RemovePreview();
	// The viewport survives OpenLevel, including the UI-only input filter.
	auto* PC = GetOwningPlayer();
	PC->FlushPressedKeys();
	PC->bShowMouseCursor = false;
	PC->SetInputMode(FInputModeGameOnly());
	UGameplayStatics::OpenLevel(this,ARPGWorldGameMode::TownLevel(Store->MenuProfile().LastTown));
}

void URPGMenuWidget::Back()
{
	if (bLeaving) return;
	if (bStorage)
	{
		bStorage = false;
		if (bFromInventory) CastChecked<ARPGPlayerController>(GetOwningPlayer())->ToggleInventory();
		else RefreshPage();
		return;
	}
	if (bSettings)
	{
		bSettings = false;
		Message->SetText(FText::GetEmpty());
		RefreshPage();
		return;
	}
	if (auto* PC = Cast<ARPGPlayerController>(GetOwningPlayer())) PC->CloseMenus();
	else if (bRoster) ShowRoster(false);
}

void URPGMenuWidget::QuitOrReturn(bool Quit)
{
	if (bLeaving) return;
	if (auto* PC = Cast<ARPGPlayerController>(GetOwningPlayer()))
	{
		if (!PC->LeaveGame(Quit))
			Message->SetText(FText::FromString(TEXT("진행 상황을 저장하지 못했습니다. 다시 시도하세요.")));
	}
	else if (Quit) UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

FReply URPGMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const auto Key = Event.GetKey();
	if (!Event.IsRepeat())
	{
		if (Key == EKeys::Escape || (bStorage && bFromInventory && Key == EKeys::I)) Back();
		else if (Key == EKeys::Enter) Confirm();
		else if (Key == EKeys::Tab && !bSettings) OpenSettings();
		else if (bRoster && !bSettings && (Key == EKeys::Q || Key == EKeys::E)) Turn(Key == EKeys::Q ? -30.f : 30.f);
		else if (bRoster && !bSettings && (Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::Up || Key == EKeys::Down))
		{
			const auto Cards = GetGameInstance()->GetSubsystem<URPGSaveSubsystem>()->MenuProfile().Roster();
			const int32 Current = Cards.IndexOfByPredicate([this](const auto* Entry){ return Entry->CharacterId == PreviewId; });
			const int32 Next = Current + ((Key == EKeys::Right || Key == EKeys::Down) ? 1 : -1);
			if (Cards.IsValidIndex(Next)) SelectCard(Cards[Next]->CharacterId);
		}
	}
	return FReply::Handled();
}
