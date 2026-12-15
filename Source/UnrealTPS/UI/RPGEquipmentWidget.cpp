#include "RPGEquipmentWidget.h"
#include "RPGUIStyle.h"
#include "Widgets/SOverlay.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGPlayerState.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../Character/TPSCharacter.h"
#include "Animation/AnimSequenceBase.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SToolTip.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PointLightComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Animation/AnimSequence.h"
#include "InputCoreTypes.h"

namespace EquipmentUI
{
 const FLinearColor Gold(.77f,.60f,.31f);
 TSharedRef<STextBlock> Text(const FString& Value,int32 Size=14,FLinearColor Color=FLinearColor(.83f,.86f,.9f))
 {
  return SNew(STextBlock).Text(FText::FromString(Value)).Font(URPGUIStyle::Get().TextFont(Size)).ColorAndOpacity(Color).AutoWrapText(true);
 }
 FString StatName(ERPGEquipmentSlot Slot)
 {
  return Slot == ERPGEquipmentSlot::Weapon ? TEXT("무기 공격력") : Slot == ERPGEquipmentSlot::Armor ? TEXT("방어력") : TEXT("이동속도 (%)");
 }
}
TSharedRef<SWidget> URPGEquipmentWidget::RebuildWidget()
{
 SetIsFocusable(true);
 TSharedPtr<SVerticalBox> Body;
 const FString Title = Kind == 0 ? TEXT("장비  /  EQUIPMENT") : Kind == 1 ? TEXT("가방  /  INVENTORY") : TEXT("대장장이  /  BLACKSMITH");
 const URPGUIStyle& UI = URPGUIStyle::Get();
 auto Root = SNew(SOverlay)
 +SOverlay::Slot().Padding(13)
 [SNew(SBorder).BorderImage(&UI.Stone).BorderBackgroundColor(FLinearColor(.53f,.59f,.68f,.99f)).Padding(20)
  [SAssignNew(Body,SVerticalBox)]]
 +SOverlay::Slot()
 [SNew(SScaleBox).Stretch(EStretch::UserSpecified).UserSpecifiedScale(UI.FrameScale)
  .HAlign(HAlign_Fill).VAlign(VAlign_Fill).Visibility(EVisibility::HitTestInvisible)
  [SNew(SImage).Image(&UI.WindowFrame)]];
 TSharedRef<SWidget> StorageButton = SNullWidget::NullWidget;
 if (Kind==1)
 {
  StorageButton = SNew(SButton).ButtonStyle(&UI.Action).IsFocusable(false).ContentPadding(FMargin(16,5))
   .IsEnabled_Lambda([this](){ const auto* PC=Cast<ARPGPlayerController>(GetOwningPlayer()); return PC && PC->CanUseTownMenu(); })
   .ToolTip(SNew(SToolTip).Font(UI.TextFont(14)).Text(FText::FromString(TEXT("마을 안전 구역에서 전투 종료 5초 후 이용 가능"))))
   .OnClicked_Lambda([this](){ if (auto* PC=Cast<ARPGPlayerController>(GetOwningPlayer())) PC->OpenStorageFromInventory(); return FReply::Handled(); })
   [EquipmentUI::Text(TEXT("공용 창고"),15,UI.Gold())];
 }
 Body->AddSlot().AutoHeight().Padding(0,0,0,14)
 [SNew(SHorizontalBox)
  +SHorizontalBox::Slot().AutoWidth().Padding(0,0,10,0)[SNew(SImage).Image(Kind==0 ? &UI.Armor : Kind==1 ? &UI.Bag : &UI.Blade)]
  +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[EquipmentUI::Text(Title,19,UI.Gold())]
  +SHorizontalBox::Slot().AutoWidth().Padding(0,0,10,0)[StorageButton]
  +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(34).HeightOverride(34)[SNew(SButton).ButtonStyle(&UI.Dismiss).ToolTip(SNew(SToolTip).Font(UI.TextFont(14)).Text(FText::FromString(TEXT("닫기")))).OnClicked_Lambda([this](){ if(auto* PC=Cast<ARPGPlayerController>(GetOwningPlayer())) { if(Kind==0) PC->ToggleEquipment(); else if(Kind==1) PC->ToggleInventory(); else PC->CloseTopEquipmentMenu(); } return FReply::Handled(); })]]];
 Body->AddSlot().AutoHeight().Padding(0,0,0,12)[SAssignNew(Totals,STextBlock).Font(URPGUIStyle::Get().TextFont(14)).ColorAndOpacity(FLinearColor(.78f,.83f,.91f)).AutoWrapText(true)];
 if(Kind==2)
 {
  Body->AddSlot().AutoHeight().Padding(0,0,0,12)[SNew(SHorizontalBox)
   +SHorizontalBox::Slot().FillWidth(1)[SNew(SButton).ButtonStyle(&UI.Action).HAlign(HAlign_Center).OnClicked_Lambda([this](){ SetEnhancementTab(false); return FReply::Handled(); })[EquipmentUI::Text(TEXT("제작"),18)]]
   +SHorizontalBox::Slot().FillWidth(1).Padding(8,0)[SNew(SButton).ButtonStyle(&UI.Action).HAlign(HAlign_Center).OnClicked_Lambda([this](){ SetEnhancementTab(true); return FReply::Handled(); })[EquipmentUI::Text(TEXT("강화"),18)]]];
 }
 TSharedRef<SHorizontalBox> Main = SNew(SHorizontalBox);
 if(Kind==0)
 {
  Items=SNew(SVerticalBox);
  Main->AddSlot().FillWidth(.28f)
  [SNew(SVerticalBox)
   +SVerticalBox::Slot().AutoHeight().Padding(0,20,0,0)[SAssignNew(EquipmentSlots[0],SVerticalBox)]
   +SVerticalBox::Slot().FillHeight(1)[SNew(SSpacer)]
   +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,20)[SAssignNew(EquipmentSlots[1],SVerticalBox)]];
  Main->AddSlot().FillWidth(.44f).Padding(8,0)
  [SNew(SBorder).BorderImage(&UI.Slot).BorderBackgroundColor(FLinearColor(.55f,.60f,.7f)).Padding(7)
   [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SAssignNew(PreviewImage,SImage).Image(&PreviewBrush)]]];
  Main->AddSlot().FillWidth(.28f)
  [SNew(SVerticalBox)
   +SVerticalBox::Slot().FillHeight(1)[SNew(SSpacer)]
   +SVerticalBox::Slot().AutoHeight()[SAssignNew(EquipmentSlots[2],SVerticalBox)]
   +SVerticalBox::Slot().FillHeight(1)[SNew(SSpacer)]];
 }
 else Main->AddSlot().FillWidth(1)
 [SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Items,SVerticalBox)]];
 Body->AddSlot().FillHeight(1)[Main];
 Body->AddSlot().AutoHeight().Padding(0,12,0,0)[SAssignNew(Notice,STextBlock).AutoWrapText(true).Font(URPGUIStyle::Get().TextFont(13)).ColorAndOpacity(EquipmentUI::Gold)];
 Body->AddSlot().AutoHeight().Padding(0,8,0,0)[EquipmentUI::Text(Kind==2 ? TEXT("채광 → 제작  ·  사냥 → 강화  ·  Esc 닫기") : TEXT("우클릭 착용/해제  ·  P 장비  I 가방  ·  Esc 닫기"),11,FLinearColor(.48f,.55f,.65f))];
 return Root;
}
void URPGEquipmentWidget::NativeConstruct()
{
 Super::NativeConstruct();
 if(auto* State=GetOwningPlayerState<ARPGPlayerState>()) Progression=State->Progression;
 if(Progression) Progression->OnProgressionChanged.AddUniqueDynamic(this,&URPGEquipmentWidget::Refresh);
 if(Kind==0) CreatePreview();
 bRefreshPending=true;
}
void URPGEquipmentWidget::Refresh() { bRefreshPending=true; }
void URPGEquipmentWidget::NativeTick(const FGeometry& Geometry,float DeltaSeconds)
{
 Super::NativeTick(Geometry,DeltaSeconds);
 if(!Progression || !Items) return;
 Notice->SetText(FText::FromString(Progression->GetEquipmentNotice().IsEmpty() ? (Progression->CanChangeEquipment() ? TEXT("장비 교체 가능") : TEXT("전투 중 · 장비 교체 제한")) : Progression->GetEquipmentNotice()));
 if(Kind==2 && !Progression->CanUseBlacksmith()) { if(auto* PC=Cast<ARPGPlayerController>(GetOwningPlayer())) PC->CloseMenus(); return; }
 if(!bRefreshPending) return;
 bRefreshPending=false;
 const URPGUIStyle& UI = URPGUIStyle::Get();
 Items->ClearChildren();
 for(auto& SlotBox:EquipmentSlots) if(SlotBox) SlotBox->ClearChildren();
 const auto& P=Progression->GetProfileView();
 const auto* Data=Progression->GetEquipmentData();
 Totals->SetText(FText::FromString(Kind==0 ? FString::Printf(TEXT("%s 공격력 %.0f   방어력 %.0f\n이동속도 +%.1f%%   ·   LEVEL %d"),P.bArcher ? TEXT("원거리") : TEXT("근접"),Progression->AttackPower(),Progression->GetEquipmentBonus(ERPGEquipmentSlot::Armor),Progression->GetEquipmentBonus(ERPGEquipmentSlot::Boots)*100,P.Level)
  : FString::Printf(TEXT("광석 %d   강화석 %d   보스 핵 %d\n잿불 결정 %d   ·   별빛 결정 %d\n약초 %d   ·   물약 %d   ·   골드 %lld"),P.Materials[0],P.Materials[1],P.Materials[2],P.Embers,P.StarCrystals,P.Herbs,P.Potions,P.Gold)));
 if(Kind==2 && !bEnhanceTab)
 {
  Items->AddSlot().AutoHeight().Padding(0,0,0,16)[EquipmentUI::Text(TEXT("제작용 광석: 햇살 초원 / 고대 숲 폐허에서 채광\n제작한 장비는 가방에 보관됩니다."))];
  for(int32 I=0;I<3;++I)
  {
   const auto Part=ERPGEquipmentSlot(I);
   Items->AddSlot().AutoHeight().Padding(0,5)[SNew(SButton).ButtonStyle(&UI.Action).HAlign(HAlign_Center).IsEnabled(P.Materials[0]>=Data->OreCost).OnClicked_Lambda([this,Part](){ Progression->CraftEquipment(Part); return FReply::Handled(); })
    [EquipmentUI::Text(FString::Printf(TEXT("[%s] 제작     ·     광석 %d / %d"),*URPGEquipmentData::SlotName(Part),P.Materials[0],Data->OreCost),17)]];
  }
  return;
 }
 if(Kind==1 || Kind==2)
  Items->AddSlot().AutoHeight().Padding(0,0,0,12)[EquipmentUI::Text(Kind==1 ? FString::Printf(TEXT("다음 장비까지 최대 %d마리   ·   미착용 장비는 로안에게 판매\n필드 적은 장비와 강화석, 수호자는 희귀 이상 장비를 줍니다."),URPGEquipmentData::GuaranteedKill-P.KillsWithoutGear) : TEXT("일반 강화는 실패해도 단계를 유지합니다.\n+4부터 기본 재료에 던전 결정을 더해 확정 강화할 수 있습니다."),12)];
 int32 Added=0;
 for(const auto& Item:P.Equipment)
 {
  if(Kind==0 && !Item.bEquipped) continue;
  ++Added;
  const float Factor=Item.Slot==ERPGEquipmentSlot::Boots ? 100.f : 1.f;
  const float Total=Data->ItemBonus(Item,Item.Slot)*Factor;
  const auto Ink=Data->GradeColor(Item.Grade);
  const FString Name=Data->ItemName(Item)+(Kind!=0 && Item.bEquipped ? TEXT("   ·   착용") : TEXT(""));
  FString Tooltip=Item.bEquipped ? TEXT("현재 착용 중") : TEXT("교체 시 능력치 변화");
  if (!Item.bEquipped)
   for (auto Stat : {ERPGEquipmentSlot::Weapon,ERPGEquipmentSlot::Armor,ERPGEquipmentSlot::Boots})
   {
    const float Diff=Progression->GetEquipmentBonus(Stat,&Item)-Progression->GetEquipmentBonus(Stat);
    Tooltip += FString::Printf(TEXT("\n%s  %+.1f"),*EquipmentUI::StatName(Stat),Diff*(Stat==ERPGEquipmentSlot::Boots ? 100.f : 1.f));
   }
  const float Base=Data->Bonus(Item.Slot,0)*Factor;
  const float Upgrade=Data->Bonus(Item.Slot,Item.Enhancement)*Factor-Base;
  Tooltip+=FString::Printf(TEXT("\n기본 %.1f  ·  등급 +%.1f  ·  강화 +%.1f\n판매가 %d 골드"),Base,FMath::Max(0.f,Total-Base-Upgrade),Upgrade,Data->SalePrice(Item));
  if (Item.Enhancement<10) Tooltip += FString::Printf(TEXT("\n실패 보정 %d회 · 현재 성공 확률 %d%%"),Item.Failures,Data->Chance(Item));
  TSharedRef<SVerticalBox> Row=SNew(SVerticalBox);
  Row->AddSlot().AutoHeight().Padding(0,0,0,5)[EquipmentUI::Text(Name,15,Ink)];
  Row->AddSlot().AutoHeight()[EquipmentUI::Text(Data->ItemStats(Item).Replace(TEXT("  ·  "),Kind==0 ? TEXT("\n") : TEXT("  ·  ")),14)];
  if (Item.Special != ERPGSpecialOption::None)
  {
   const bool Fire = Item.Special == ERPGSpecialOption::EmberBurst;
   const FString Effect = Fire ? TEXT("화염 폭발") : TEXT("별빛 환류");
   Row->AddSlot().AutoHeight().Padding(0,3,0,0)[EquipmentUI::Text(Effect,14,Fire ? FLinearColor(1,.48f,.13f) : FLinearColor(.36f,.86f,1))];
   Tooltip += TEXT("\n\n") + Effect;
   Tooltip += Fire ? TEXT("  ·  잿불 광산\n강공격 첫 적중 시 반경 3m에 직업 공격력의 100% 추가 피해\n재사용 5초")
                   : TEXT("  ·  별빛 성소\n완벽 회피 시 1~4번 스킬의 남은 재사용 시간 1.5초 감소\n재사용 4초");
   Tooltip += TEXT("  ·  같은 효과는 중첩되지 않습니다.");
  }
  if(Kind==2)
  {
   const int32 Chance=URPGEquipmentData::Chance(Item);
   FRPGEquipmentInstance Failed=Item; ++Failed.Failures;
   const int32 Target=Item.Enhancement+1;
   const int64 Cost=int64(Target)*FMath::Max(1,Data->StonesPerTargetLevel);
   const int32 CoreCost=Target==10 ? FMath::Max(1,Data->FinalCoreCost) : 0;
   if(Target<=10)
   {
    Row->AddSlot().AutoHeight().Padding(0,8)[EquipmentUI::Text(FString::Printf(TEXT("+%d: %.1f → %.1f\n성공 %d%% · 실패 후 %d%%\n강화석 %d / %lld   보스 핵 %d / %d"),Target,Total,Data->ItemBonus(Item,Item.Slot,1)*Factor,Chance,URPGEquipmentData::Chance(Failed),P.Materials[1],Cost,P.Materials[2],CoreCost),13,EquipmentUI::Gold)];
    TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox);
    Row->AddSlot().AutoHeight()[Actions];
    Actions->AddSlot().FillWidth(1)[SNew(SButton).ButtonStyle(&UI.Action).HAlign(HAlign_Center).IsEnabled(P.Materials[1]>=Cost && P.Materials[2]>=CoreCost).OnClicked_Lambda([this,Id=Item.Id](){ Progression->EnhanceEquipment(Id); return FReply::Handled(); })[EquipmentUI::Text(TEXT("일반 강화 시도"),15)]];
    if (Target>=4)
    {
     const int32 Embers=Data->EmberCost(Target), Stars=Data->StarCost(Target);
     FString Caption=TEXT("확정 강화");
     if (Embers) Caption+=FString::Printf(TEXT(" + 잿불 결정 %d"),Embers);
     if (Stars) Caption+=FString::Printf(TEXT(" + 별빛 결정 %d"),Stars);
     Actions->AddSlot().FillWidth(2.2f).Padding(6,0,0,0)[SNew(SButton).ButtonStyle(&UI.Action).HAlign(HAlign_Center)
      .IsEnabled(P.Materials[1]>=Cost && P.Materials[2]>=CoreCost && P.Embers>=Embers && P.StarCrystals>=Stars)
      .OnClicked_Lambda([this,Id=Item.Id](){Progression->TemperEquipment(Id);return FReply::Handled();})
      [EquipmentUI::Text(Caption,14,UI.Gold())]];
    }
   }
   else Row->AddSlot().AutoHeight()[EquipmentUI::Text(TEXT("최대 강화 달성"),15,EquipmentUI::Gold)];
  }
  auto Container=Kind==0 ? EquipmentSlots[int32(Item.Slot)] : Items;
  Container->AddSlot().AutoHeight().Padding(0,0,0,12)
  [SNew(SBorder).BorderImage(&UI.Slot).BorderBackgroundColor(Item.Grade==ERPGGrade::Common ? FLinearColor::White : Ink*1.45f + FLinearColor(.36f,.36f,.36f,0.f)).Padding(12).ToolTip(SNew(SToolTip).Font(UI.TextFont(14)).Text(FText::FromString(Tooltip)))
   .OnMouseButtonDown_Lambda([this,Id=Item.Id](const FGeometry&,const FPointerEvent& Event){ return Event.GetEffectingButton()==EKeys::RightMouseButton && Kind!=2 ? SelectItem(Id) : FReply::Unhandled(); })[Row]];
 }
 if(Kind==0)
  for(int32 I=0;I<3;++I)
  {
   bool Found=false; for(const auto& Item:P.Equipment) if(Item.bEquipped && int32(Item.Slot)==I) Found=true;
   if(!Found) EquipmentSlots[I]->AddSlot().AutoHeight().Padding(0,0,0,12)[SNew(SBorder).BorderImage(&UI.Slot).Padding(12)[EquipmentUI::Text(TEXT("[")+URPGEquipmentData::SlotName(ERPGEquipmentSlot(I))+TEXT("]\n미착용"),15)]];
  }
 else if(Added==0) Items->AddSlot().AutoHeight()[EquipmentUI::Text(TEXT("보유 장비가 없습니다.\n필드에서 사냥하거나 광석을 모아 제작하세요."),15)];
}
FReply URPGEquipmentWidget::SelectItem(FGuid Id)
{
 if(Progression) { const auto P=Progression->GetProfile(); for(const auto& Item:P.Equipment) if(Item.Id==Id) { Progression->SetEquipment(Id,!Item.bEquipped); break; } }
 return FReply::Handled();
}
FReply URPGEquipmentWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
 if(auto* PC=Cast<ARPGPlayerController>(GetOwningPlayer())) if(PC->HandleEquipmentKey(Event.GetKey())) return FReply::Handled();
 return Super::NativeOnPreviewKeyDown(Geometry,Event);
}
void URPGEquipmentWidget::CreatePreview()
{
 auto* Player=Cast<ATPSCharacter>(GetOwningPlayerPawn());
 if(!Player || !Player->GetMesh() || PreviewActor) return;
 PreviewActor=GetWorld()->SpawnActor<AActor>();
 auto* Mesh=NewObject<USkeletalMeshComponent>(PreviewActor);
 PreviewActor->SetRootComponent(Mesh);
 Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Mesh->SetCanEverAffectNavigation(false);
 Mesh->SetSkeletalMeshAsset(Player->GetMesh()->GetSkeletalMeshAsset());
 for(int32 I=0;I<Player->GetMesh()->GetNumMaterials();++I) Mesh->SetMaterial(I,Player->GetMesh()->GetMaterial(I));
 Mesh->RegisterComponent();
 PreviewActor->SetActorLocation(FVector(0,0,-100000));
 Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
 Mesh->PlayAnimation(Player->GetIdleClip(),true);
 PreviewTarget=NewObject<UTextureRenderTarget2D>(this);
 PreviewTarget->ClearColor=FLinearColor(.035f,.046f,.065f,1);
 PreviewTarget->InitAutoFormat(384,640);
 auto* Light=NewObject<UPointLightComponent>(PreviewActor);
 Light->SetupAttachment(Mesh); Light->SetRelativeLocation(FVector(150,240,230)); Light->SetIntensity(35000); Light->SetAttenuationRadius(1000); Light->RegisterComponent();
 auto* Capture=NewObject<USceneCaptureComponent2D>(PreviewActor);
 Capture->SetupAttachment(Mesh);
 Capture->SetRelativeLocation(FVector(0,330,100));
 Capture->SetRelativeRotation(FRotator(0,-90,0));
 Capture->FOVAngle=Player->IsArcher() ? 29.f : 26.f;
 Capture->CaptureSource=SCS_FinalColorLDR;
 TArray<FEngineShowFlagsSetting> Flags;
 for(const TCHAR* Name:{TEXT("Atmosphere"),TEXT("Fog"),TEXT("VolumetricFog"),TEXT("MotionBlur")})
 { FEngineShowFlagsSetting Flag; Flag.ShowFlagName=Name; Flag.Enabled=false; Flags.Add(Flag); }
 Capture->SetShowFlagSettings(Flags);
 Capture->PostProcessSettings.bOverride_AutoExposureMinBrightness=true;
 Capture->PostProcessSettings.bOverride_AutoExposureMaxBrightness=true;
 Capture->PostProcessSettings.AutoExposureMinBrightness=1;
 Capture->PostProcessSettings.AutoExposureMaxBrightness=1;
 Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
 Capture->ShowOnlyComponent(Mesh);
 Capture->TextureTarget=PreviewTarget;
 Capture->RegisterComponent();
 PreviewBrush.SetResourceObject(PreviewTarget);
 PreviewBrush.ImageSize=FVector2D(384,640);
 PreviewBrush.DrawAs=ESlateBrushDrawType::Image;
}
void URPGEquipmentWidget::NativeDestruct()
{
 if(Progression) Progression->OnProgressionChanged.RemoveDynamic(this,&URPGEquipmentWidget::Refresh);
 if(PreviewActor) PreviewActor->Destroy();
 PreviewActor=nullptr; PreviewTarget=nullptr; PreviewBrush.SetResourceObject(nullptr);
 Super::NativeDestruct();
}
void URPGEquipmentWidget::ReleaseSlateResources(bool Children)
{
 Super::ReleaseSlateResources(Children);
 Items.Reset(); Totals.Reset(); Notice.Reset(); PreviewImage.Reset();
 for(auto& SlotBox:EquipmentSlots) SlotBox.Reset();
}
