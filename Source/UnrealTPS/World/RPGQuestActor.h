#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../RPG/RPGInteractable.h"
#include "RPGQuestActor.generated.h"

UCLASS()
class UNREALTPS_API ARPGQuestActor : public AActor, public IRPGInteractable
{
	GENERATED_BODY()
public:
	ARPGQuestActor();
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quest") bool bQuestGiver = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quest", meta=(ClampMin="1")) float RegrowSeconds = 60.f;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual bool CanInteract_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;
	virtual FString GetInteractionText_Implementation(APawn* Interactor) const override;
	bool IsAvailable() const { return bAvailable; }
private:
	UPROPERTY() TObjectPtr<class USphereComponent> InteractionBounds;
	UPROPERTY() TObjectPtr<class USkeletalMeshComponent> NPCMesh;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> PlantParts;
	UPROPERTY() TObjectPtr<class UTextRenderComponent> NameLabel;
	UPROPERTY() TObjectPtr<class UAnimSequence> IdleAnimation;
	bool bAvailable = true;
	FTimerHandle RegrowTimer;
	void Regrow();
};
