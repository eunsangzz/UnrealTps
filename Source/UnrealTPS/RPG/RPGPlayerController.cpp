#include "RPGPlayerController.h"
#include "../UI/RPGStatWidget.h"
#include "../Character/TPSCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "InputCoreTypes.h"

void ARPGPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::C, IE_Pressed, this, &ARPGPlayerController::ToggleStats);
}
void ARPGPlayerController::ToggleStats()
{
	if (StatWidget) { CloseStats(); return; }
	if (!IsLocalController() || UGameplayStatics::IsGamePaused(this) || GetNetMode() != NM_Standalone) return;
	ATPSCharacter* TPSCharacter = Cast<ATPSCharacter>(GetPawn());
	if (!TPSCharacter || TPSCharacter->IsDead()) return;
	StatWidget = CreateWidget<URPGStatWidget>(this, URPGStatWidget::StaticClass());
	if (!StatWidget) return;
	TPSCharacter->PrepareForStatsMenu();
	FlushPressedKeys();
	bPreviousCursor = bShowMouseCursor;
	StatWidget->AddToViewport(100);
	StatWidget->SetDesiredSizeInViewport(FVector2D(680, 480));
	StatWidget->SetAnchorsInViewport(FAnchors(0.5f, 0.5f));
	StatWidget->SetAlignmentInViewport(FVector2D(0.5f, 0.5f));
	bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(StatWidget->TakeWidget());
	SetInputMode(Mode);
	SetPause(true);
}
void ARPGPlayerController::CloseStats()
{
	if (!StatWidget) return;
	StatWidget->RemoveFromParent();
	StatWidget = nullptr;
	FlushPressedKeys();
	bShowMouseCursor = bPreviousCursor;
	SetInputMode(FInputModeGameOnly());
	SetPause(false);
}
void ARPGPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	CloseStats();
	Super::EndPlay(Reason);
}
