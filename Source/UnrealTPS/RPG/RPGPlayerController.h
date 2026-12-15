#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "RPGPlayerController.generated.h"

UCLASS()
class UNREALTPS_API ARPGPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	void ToggleAtlas();
	void OpenPauseMenu();
	bool CanUseTownMenu() const;
	bool CanReturnToRoster() const { return CanUseTownMenu(); }
	void OpenStorageFromInventory();
	bool LeaveGame(bool bQuit);
	class URPGMenuWidget* PauseMenu() const;
	bool IsAtlasOpen() const;
	bool CanTravelTo(int32 Town) const;
	bool TravelTo(int32 Town);
	void ToggleStats();
	void OpenTownService(class ARPGTownNPC* NPC);
	ARPGTownNPC* GetTownService() const;
	void DrinkPotion();
 void ToggleEquipment();
 void ToggleInventory();
 void OpenBlacksmith(class ARPGEquipmentActor* NPC);
 void CloseTopEquipmentMenu();
 void CancelMining();
 bool HasEquipmentMenu() const;
 bool HasAnyRPGMenu() const;
 bool HandleEquipmentKey(FKey Key);
	void CloseStats();
	void ToggleSkills();
	void CloseMenus();
	bool IsStatsOpen() const;
	bool IsSkillsOpen() const;
	void ActivateSkill1();
	void ActivateSkill2();
	void ActivateSkill3();
	void ActivateSkill4();
	void Interact();
	AActor* GetInteractionTarget() const;
protected:
	virtual void SetupInputComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UPROPERTY() TObjectPtr<class UUserWidget> ActiveMenu;
	TWeakObjectPtr<ARPGTownNPC> TownService;
	void OpenMenu(TSubclassOf<class UUserWidget> MenuClass, FVector2D Size);
	void ActivateSlot(int32 Slot);
 void ToggleLiveMenu(int32 Kind);
 void RefreshLiveFocus();
 UPROPERTY() TObjectPtr<class URPGEquipmentWidget> EquipmentMenu;
 UPROPERTY() TObjectPtr<class URPGEquipmentWidget> InventoryMenu;
 UPROPERTY() TObjectPtr<class URPGEquipmentWidget> BlacksmithMenu;
 UPROPERTY() TArray<TObjectPtr<class URPGEquipmentWidget>> LiveMenus;
	bool bPreviousCursor = false;
	bool bTravelPending = false;
};
