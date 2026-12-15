#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SaveGame.h"
#include "RPGMenu.generated.h"

// A local preference belongs to the player, not to either character slot.
UCLASS()
class URPGMenuPreferences : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY(SaveGame) bool bLivePreview = true;
	static FString LocalSlot();
	static bool ReadPreview();
	static bool WritePreview(bool Enabled);
};

UCLASS()
class ARPGMenuMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ARPGMenuMode();
	static FName MenuLevel() { return TEXT("/Game/Maps/RPG_MainMenu"); }
	bool StartsOnRoster() const;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override {}
};

UCLASS()
class ARPGMenuController : public APlayerController
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(Transient) TObjectPtr<class URPGMenuWidget> Menu;
};

UCLASS()
class URPGMenuWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override;
	bool OnRoster() const { return bRoster; }
	FGuid SelectedId() const { return PreviewId; }
	void ShowRoster(bool Show);
	void SelectCard(FGuid Id);
	void Confirm();
	void OpenSettings();
	void OpenStorage(bool FromInventory = false);
	bool InStorage() const { return bStorage; }
	bool MoveItem(FGuid Id, bool Deposit);
	void TogglePreview();
	bool LivePreviewEnabled() const { return bLivePreview; }
	bool InSettings() const { return bSettings; }
private:
	TSharedPtr<class SBox> Page;
	TSharedPtr<class STextBlock> Message;
	UPROPERTY(Transient) FSlateBrush Landscape;
	UPROPERTY(Transient) FSlateBrush Aurora;
	UPROPERTY(Transient) FSlateBrush Sparrow;
	friend class FPreviewStep;
	UPROPERTY(Transient) FSlateBrush LivePortrait;
	UPROPERTY(Transient) TObjectPtr<AActor> Stage;
	UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> Capture;
	UPROPERTY(Transient) TObjectPtr<class USkeletalMeshComponent> Model;
	bool bLivePreview = true;
	bool bSettings = false;
	float ModelYaw = 0.f;
	void UpdatePreview(const struct FRPGCharacterSlot& Build);
	void RemovePreview();
	void Turn(float Degrees);
	void RefreshPage();
	TSharedRef<SWidget> SettingsPage();
	TSharedRef<SWidget> RosterPage();
	TSharedRef<SWidget> CharacterDetails(const FRPGCharacterSlot& Build);
	TSharedRef<SWidget> CharacterView(const FRPGCharacterSlot& Build);
	bool bStorage = false;
	bool bFromInventory = false;
	TSharedRef<SWidget> StoragePage();
	TSharedPtr<class SScrollBox> BagList;
	TSharedPtr<class SScrollBox> StorageList;
	TSharedPtr<class STextBlock> BagCaption;
	TSharedPtr<class STextBlock> StorageCaption;
	TSharedPtr<class STextBlock> StorageStatus;
	void RefreshStorage();
	bool bPausedGame = false;
	bool bRoster = false;
	FGuid PreviewId;
	bool bLeaving = false;
	TSharedRef<SWidget> CharacterCard(const FRPGCharacterSlot& Build);
	TSharedRef<SWidget> FrontPage();
	TSharedRef<SWidget> PausePage();
	TSharedRef<SWidget> Action(const TCHAR* Text, FSimpleDelegate Callback, bool Primary, bool Enabled=true);
	void QuitOrReturn(bool Quit);
	void Back();
};
