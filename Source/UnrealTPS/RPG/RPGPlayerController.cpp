#include "RPGPlayerController.h"
#include "RPGSaveSubsystem.h"
#include "../UI/RPGMenu.h"
#include "Engine/GameInstance.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "RPGInteractable.h"
#include "RPGProgressionComponent.h"
#include "../World/RPGTownNPC.h"
#include "../UI/RPGTownWidget.h"
#include "../UI/RPGAtlasWidget.h"
#include "../World/RPGWorldGameMode.h"
#include "../UI/RPGEquipmentWidget.h"
#include "../World/RPGEquipmentActor.h"
#include "EngineUtils.h"
#include "Engine/OverlapResult.h"
#include "../UI/RPGStatWidget.h"
#include "../UI/RPGSkillWidget.h"
#include "../Character/TPSCharacter.h"
#include "../Components/RPGSkillComponent.h"
#include "Kismet/GameplayStatics.h"
#include "InputCoreTypes.h"
#include "Blueprint/WidgetLayoutLibrary.h"

void ARPGPlayerController::SetupInputComponent()
{
 Super::SetupInputComponent();
 InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ARPGPlayerController::OpenPauseMenu);
 InputComponent->BindKey(EKeys::M, IE_Pressed, this, &ARPGPlayerController::ToggleAtlas);
 InputComponent->BindKey(EKeys::P, IE_Pressed, this, &ARPGPlayerController::ToggleEquipment);
 InputComponent->BindKey(EKeys::I, IE_Pressed, this, &ARPGPlayerController::ToggleInventory);
 InputComponent->BindKey(EKeys::C, IE_Pressed, this, &ARPGPlayerController::ToggleStats);
 InputComponent->BindKey(EKeys::K, IE_Pressed, this, &ARPGPlayerController::ToggleSkills);
 InputComponent->BindKey(EKeys::One, IE_Pressed, this, &ARPGPlayerController::ActivateSkill1);
 InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ARPGPlayerController::ActivateSkill2);
 InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ARPGPlayerController::ActivateSkill3);
 InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ARPGPlayerController::ActivateSkill4);
 InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &ARPGPlayerController::DrinkPotion);
 InputComponent->BindKey(EKeys::F, IE_Pressed, this, &ARPGPlayerController::Interact);
}
URPGMenuWidget* ARPGPlayerController::PauseMenu() const
{
	return Cast<URPGMenuWidget>(ActiveMenu);
}

void ARPGPlayerController::OpenPauseMenu()
{
	if (bTravelPending) return;
	if (HasAnyRPGMenu()) { CloseMenus(); return; }
	OpenMenu(URPGMenuWidget::StaticClass(), FVector2D::ZeroVector);
}

void ARPGPlayerController::OpenStorageFromInventory()
{
	if (!InventoryMenu || !CanUseTownMenu()) return;
	OpenMenu(URPGMenuWidget::StaticClass(), FVector2D::ZeroVector);
	if (auto* Menu = PauseMenu()) Menu->OpenStorage(true);
}

bool ARPGPlayerController::CanUseTownMenu() const
{
	const auto* Mode = GetWorld()->GetAuthGameMode<ARPGWorldGameMode>();
	const auto* Hero = Cast<ATPSCharacter>(GetPawn());
	return !bTravelPending && GetNetMode() == NM_Standalone && Mode && Mode->CurrentTown() != INDEX_NONE &&
		Hero && !Hero->IsDead() && Hero->IsInSafeArea() && !Hero->DuelLocked() &&
		Hero->GetCharacterMovement()->IsMovingOnGround() && Hero->GetProgression() && Hero->GetProgression()->CanChangeEquipment();
}

bool ARPGPlayerController::LeaveGame(bool bQuit)
{
	if (!PauseMenu() || bTravelPending || (!bQuit && !CanReturnToRoster())) return false;
	auto* Hero = Cast<ATPSCharacter>(GetPawn());
	auto* Store = GetGameInstance()->GetSubsystem<URPGSaveSubsystem>();
	auto* Growth = Hero ? Hero->GetProgression() : nullptr;
	if (!Store || !Growth) return false;
	if (const auto* Mode = GetWorld()->GetAuthGameMode<ARPGWorldGameMode>(); Mode && Hero->IsInSafeArea())
		Growth->DiscoverTown(Mode->CurrentTown());
	if (!Store->SaveProfile(Growth->GetProfileView())) return false;
	bTravelPending = true;
	CloseMenus();
	if (bQuit) UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	else UGameplayStatics::OpenLevel(this, ARPGMenuMode::MenuLevel(), true, TEXT("Roster=1"));
	return true;
}

bool ARPGPlayerController::IsStatsOpen() const { return ActiveMenu && ActiveMenu->IsA<URPGStatWidget>(); }
bool ARPGPlayerController::IsSkillsOpen() const { return ActiveMenu && ActiveMenu->IsA<URPGSkillWidget>(); }
void ARPGPlayerController::DrinkPotion()
{
 if (auto* Hero=Cast<ATPSCharacter>(GetPawn()))
  if (!Hero->DuelLocked()) if (auto* Growth=Hero->GetProgression()) Growth->UsePotion();
}

ARPGTownNPC* ARPGPlayerController::GetTownService() const
{
 return ActiveMenu && ActiveMenu->IsA<URPGTownWidget>() ? TownService.Get() : nullptr;
}

void ARPGPlayerController::OpenTownService(ARPGTownNPC* NPC)
{
 if (HasAnyRPGMenu() || !IsValid(NPC) || !NPC->CanInteract_Implementation(GetPawn())) return;
 auto* Growth = CastChecked<ATPSCharacter>(GetPawn())->GetProgression();
 if (!Growth->CanChangeEquipment()) { Growth->Notify(TEXT("전투 종료 후 5초가 지나면 거래할 수 있습니다.")); return; }
 TownService = NPC;
 OpenMenu(URPGTownWidget::StaticClass(),FVector2D(920,NPC->Service==ERPGTownRole::Merchant ? 884 : 710));
 if (!ActiveMenu) TownService.Reset();
}
bool ARPGPlayerController::IsAtlasOpen() const { return ActiveMenu && ActiveMenu->IsA<URPGAtlasWidget>(); }
bool ARPGPlayerController::CanTravelTo(int32 Town) const
{
	if (!HasAuthority() || GetNetMode()!=NM_Standalone || bTravelPending || !IsAtlasOpen()
		|| ARPGWorldGameMode::TownLevel(Town).IsNone()) return false;
	auto* Mode=GetWorld()->GetAuthGameMode<ARPGWorldGameMode>();
	auto* Hero=Cast<ATPSCharacter>(GetPawn());
	if (!Mode || Mode->CurrentTown()==INDEX_NONE || Mode->CurrentTown()==Town || !Hero ||
		Hero->IsDead() || Hero->DuelLocked() || !Hero->IsInSafeArea()) return false;
	auto* Growth=Hero->GetProgression();
	return Growth && (Growth->GetProfileView().TownsVisited & (1<<Town)) && Growth->CanChangeEquipment();
}

bool ARPGPlayerController::TravelTo(int32 Town)
{
	if (!CanTravelTo(Town)) return false;
	bTravelPending=true;
	CloseMenus();
	UGameplayStatics::OpenLevel(this,ARPGWorldGameMode::TownLevel(Town));
	return true;
}

void ARPGPlayerController::ToggleAtlas()
{
 if (IsAtlasOpen()) { CloseMenus(); return; }
 OpenMenu(URPGAtlasWidget::StaticClass(),FVector2D(1280,720));
}
void ARPGPlayerController::ToggleStats()
{
 if (IsStatsOpen()) { CloseMenus(); return; }
 OpenMenu(URPGStatWidget::StaticClass(), FVector2D(680, 580));
}
void ARPGPlayerController::ToggleSkills()
{
 if (IsSkillsOpen()) { CloseMenus(); return; }
 OpenMenu(URPGSkillWidget::StaticClass(), FVector2D(1340, 746));
}
void ARPGPlayerController::OpenMenu(TSubclassOf<UUserWidget> MenuClass, FVector2D Size)
{
 if (HasAnyRPGMenu()) CloseMenus();
 CancelMining();
 if (!IsLocalController() || UGameplayStatics::IsGamePaused(this) || GetNetMode() != NM_Standalone) return;
 ATPSCharacter* TPSCharacter = Cast<ATPSCharacter>(GetPawn());
 if (!TPSCharacter || TPSCharacter->IsDead() || TPSCharacter->DuelLocked()) return;
 ActiveMenu = CreateWidget<UUserWidget>(this, MenuClass);
 if (!ActiveMenu) return;
 TPSCharacter->PrepareForStatsMenu();
 FlushPressedKeys();
 bPreviousCursor = bShowMouseCursor;
 ActiveMenu->AddToViewport(100);
 // Limit the window to the viewport's logical size, including low-resolution PIE.
 int32 Width = 0, Height = 0;
 GetViewportSize(Width, Height);
 const float Scale = UWidgetLayoutLibrary::GetViewportScale(this);
 Size.X = FMath::Min(Size.X, FMath::Max(300.f, Width / FMath::Max(Scale, 0.1f) - 40.f));
 Size.Y = FMath::Min(Size.Y, FMath::Max(300.f, Height / FMath::Max(Scale, 0.1f) - 40.f));
 // The atlas receives mouse coordinates in the full viewport, matching the HUD chart.
 if (!IsAtlasOpen() && !PauseMenu())
 {
  ActiveMenu->SetDesiredSizeInViewport(Size);
  ActiveMenu->SetAnchorsInViewport(FAnchors(0.5f, 0.5f));
  ActiveMenu->SetAlignmentInViewport(FVector2D(0.5f, 0.5f));
 }
 bShowMouseCursor = true;
 FInputModeUIOnly Mode;
 Mode.SetWidgetToFocus(ActiveMenu->TakeWidget());
 SetInputMode(Mode);
 SetPause(true);
}
void ARPGPlayerController::CloseStats() { CloseMenus(); }
void ARPGPlayerController::CloseMenus()
{
 if (!HasAnyRPGMenu()) return;
 for (URPGEquipmentWidget* Menu : LiveMenus) if (Menu) Menu->RemoveFromParent();
 LiveMenus.Empty(); EquipmentMenu = nullptr; InventoryMenu = nullptr; BlacksmithMenu = nullptr;
 if (ActiveMenu) ActiveMenu->RemoveFromParent();
 ActiveMenu = nullptr;
 TownService.Reset();
 FlushPressedKeys();
 bShowMouseCursor = bPreviousCursor;
 SetInputMode(FInputModeGameOnly());
 SetPause(false);
}
void ARPGPlayerController::ActivateSlot(int32 Slot)
{
 if (HasAnyRPGMenu() || UGameplayStatics::IsGamePaused(this)) return;
 if (ATPSCharacter* TPSCharacter = Cast<ATPSCharacter>(GetPawn())) TPSCharacter->GetSkills()->TryActivateSlot(Slot);
}
void ARPGPlayerController::ActivateSkill1() { ActivateSlot(0); }
void ARPGPlayerController::ActivateSkill2() { ActivateSlot(1); }
void ARPGPlayerController::ActivateSkill3() { ActivateSlot(2); }
void ARPGPlayerController::ActivateSkill4() { ActivateSlot(3); }
void ARPGPlayerController::Interact()
{
 if (AActor* Target = GetInteractionTarget()) IRPGInteractable::Execute_Interact(Target,GetPawn());
}
AActor* ARPGPlayerController::GetInteractionTarget() const
{
 ATPSCharacter* TPSCharacter = Cast<ATPSCharacter>(GetPawn());
 if (HasAnyRPGMenu() || UGameplayStatics::IsGamePaused(this) || !TPSCharacter || TPSCharacter->IsDead() || TPSCharacter->DuelLocked() || TPSCharacter->GetSkills()->IsCasting()) return nullptr;
 FVector Start;
 FRotator View;
 GetPlayerViewPoint(Start, View);
 FHitResult Hit;
 FCollisionQueryParams Query(SCENE_QUERY_STAT(RPGInteraction), false, TPSCharacter);
 if (GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + View.Vector() * 1000.f, ECC_Visibility, Query))
 {
  AActor* Target = Hit.GetActor();
  if (Target && FVector::DistSquared(TPSCharacter->GetActorLocation(), Hit.ImpactPoint) <= FMath::Square(250.f)
   && Target->Implements<URPGInteractable>() && IRPGInteractable::Execute_CanInteract(Target, TPSCharacter))
   return Target;
 }
 // Small plants should be usable without aiming at their exact collision pixel.
 TArray<FOverlapResult> Nearby;
 GetWorld()->OverlapMultiByObjectType(Nearby,TPSCharacter->GetActorLocation(),FQuat::Identity,
  FCollisionObjectQueryParams::AllDynamicObjects,FCollisionShape::MakeSphere(250.f),Query);
 AActor* Best = nullptr;
 float BestDistance = FLT_MAX;
 for (const FOverlapResult& Overlap : Nearby)
 {
  AActor* Target = Overlap.GetActor();
  if (!Target || !Target->Implements<URPGInteractable>() || !IRPGInteractable::Execute_CanInteract(Target,TPSCharacter)) continue;
  const FVector ToTarget = Target->GetActorLocation()-TPSCharacter->GetActorLocation();
  if (FVector::DotProduct(View.Vector().GetSafeNormal2D(),ToTarget.GetSafeNormal2D()) < 0.1f) continue;
  FHitResult Obstacle;
  const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Obstacle,TPSCharacter->GetActorLocation()+FVector(0,0,40),Target->GetActorLocation()+FVector(0,0,30),ECC_Visibility,Query);
  if (bBlocked && Obstacle.GetActor() != Target) continue;
  if (ToTarget.SizeSquared() < BestDistance) { Best = Target; BestDistance = ToTarget.SizeSquared(); }
 }
 return Best;
}
void ARPGPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
 CloseMenus();
 Super::EndPlay(Reason);
}


bool ARPGPlayerController::HasEquipmentMenu() const { return !LiveMenus.IsEmpty(); }
bool ARPGPlayerController::HasAnyRPGMenu() const { return ActiveMenu || HasEquipmentMenu(); }
void ARPGPlayerController::CancelMining()
{
 for(TActorIterator<ARPGEquipmentActor> It(GetWorld());It;++It) It->CancelMining(GetPawn());
}
void ARPGPlayerController::ToggleEquipment() { ToggleLiveMenu(0); }
void ARPGPlayerController::ToggleInventory() { ToggleLiveMenu(1); }
void ARPGPlayerController::OpenBlacksmith(ARPGEquipmentActor* NPC)
{
 if(!NPC || !NPC->bBlacksmith || !NPC->CanInteract_Implementation(GetPawn())) return;
 CloseMenus(); ToggleLiveMenu(2);
}
void ARPGPlayerController::ToggleLiveMenu(int32 Kind)
{
 if(!IsLocalController() || GetNetMode()!=NM_Standalone) return;
 auto* EquipmentPawn=Cast<ATPSCharacter>(GetPawn());
 if(!EquipmentPawn || EquipmentPawn->IsDead() || EquipmentPawn->DuelLocked()) return;
 if(ActiveMenu || (BlacksmithMenu && Kind!=2)) CloseMenus();
 auto& Target=Kind==0 ? EquipmentMenu : Kind==1 ? InventoryMenu : BlacksmithMenu;
 if(Target)
 {
  LiveMenus.Remove(Target); Target->RemoveFromParent(); Target=nullptr;
  RefreshLiveFocus(); return;
 }
 if(UGameplayStatics::IsGamePaused(this)) return;
 CancelMining();
 if(LiveMenus.IsEmpty())
 {
  bPreviousCursor=bShowMouseCursor;
  EquipmentPawn->PrepareForStatsMenu();
  FlushPressedKeys();
 }
 Target=CreateWidget<URPGEquipmentWidget>(this);
 if(!Target) return;
 Target->Kind=Kind;
 Target->AddToViewport(110+LiveMenus.Num());
 LiveMenus.Add(Target);
 RefreshLiveFocus();
}
void ARPGPlayerController::RefreshLiveFocus()
{
 if(LiveMenus.IsEmpty())
 {
  FlushPressedKeys(); bShowMouseCursor=bPreviousCursor; SetInputMode(FInputModeGameOnly()); return;
 }
 int32 Width=0,Height=0; GetViewportSize(Width,Height);
 const float Scale=FMath::Max(.1f,UWidgetLayoutLibrary::GetViewportScale(this));
 const float W=Width/Scale,H=Height/Scale;
 const bool Pair=EquipmentMenu && InventoryMenu;
 const float Total=FMath::Min(Pair ? 1400.f : BlacksmithMenu ? 850.f : 780.f,FMath::Max(320.f,W-24));
 for(URPGEquipmentWidget* Menu:LiveMenus)
 {
  const float Fraction=Pair ? (Menu==EquipmentMenu ? .56f : .44f) : 1.f;
  Menu->SetDesiredSizeInViewport(FVector2D(Total*Fraction-(Pair ? 5 : 0),FMath::Min(650.f,FMath::Max(300.f,H-40))));
  Menu->SetAnchorsInViewport(FAnchors(0,0)); Menu->SetAlignmentInViewport(FVector2D(0,0));
  Menu->SetPositionInViewport(FVector2D((W-Total)*.5f+(Pair && Menu==InventoryMenu ? Total*.56f+5 : 0),FMath::Max(12.f,(H-650)*.5f)),false);
 }
 bShowMouseCursor=true;
 FInputModeUIOnly Mode; Mode.SetWidgetToFocus(LiveMenus.Last()->TakeWidget()); SetInputMode(Mode);
}
void ARPGPlayerController::CloseTopEquipmentMenu()
{
 if(LiveMenus.IsEmpty()) return;
 URPGEquipmentWidget* Top=LiveMenus.Last();
 if(Top==EquipmentMenu) ToggleEquipment();
 else if(Top==InventoryMenu) ToggleInventory();
 else { LiveMenus.Remove(Top); Top->RemoveFromParent(); BlacksmithMenu=nullptr; RefreshLiveFocus(); }
}
bool ARPGPlayerController::HandleEquipmentKey(FKey Key)
{
 if(Key==EKeys::P) ToggleEquipment();
 else if(Key==EKeys::I) ToggleInventory();
 else if(Key==EKeys::C) ToggleStats();
 else if(Key==EKeys::K) ToggleSkills();
 else if(Key==EKeys::Escape) CloseTopEquipmentMenu();
 else return false;
 return true;
}
