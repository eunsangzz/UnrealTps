#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../RPG/RPGInteractable.h"
#include "RPGTownNPC.generated.h"

UENUM(BlueprintType)
enum class ERPGTownRole : uint8 { Merchant, Alchemist, Ranger, Apothecary };

UCLASS()
class UNREALTPS_API ARPGTownNPC : public AActor, public IRPGInteractable
{
	GENERATED_BODY()
public:
	ARPGTownNPC();
	UPROPERTY(EditAnywhere, BlueprintReadOnly) ERPGTownRole Service = ERPGTownRole::Merchant;
	UPROPERTY(EditAnywhere) TObjectPtr<class UAnimSequence> IdleClip;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class USkeletalMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class USphereComponent> Bounds;
	virtual void BeginPlay() override;
	FString Title() const;
	virtual bool CanInteract_Implementation(APawn* Interactor) const override;
	virtual FString GetInteractionText_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;
};
