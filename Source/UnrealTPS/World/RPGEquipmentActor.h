#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../RPG/RPGInteractable.h"
#include "RPGEquipmentActor.generated.h"

UCLASS()
class UNREALTPS_API ARPGEquipmentActor : public AActor, public IRPGInteractable
{
 GENERATED_BODY()
public:
 ARPGEquipmentActor();
 virtual void BeginPlay() override;
 virtual void OnConstruction(const FTransform& Transform) override;
 virtual void Tick(float DeltaSeconds) override;
 virtual bool CanInteract_Implementation(APawn* Interactor) const override;
 virtual void Interact_Implementation(APawn* Interactor) override;
 virtual FString GetInteractionText_Implementation(APawn* Interactor) const override;
 void CancelMining(APawn* Player);
 bool IsAvailable() const { return bAvailable; }
 UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bBlacksmith = false;
 UPROPERTY(VisibleAnywhere) TObjectPtr<class USphereComponent> Bounds;
 UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> OreMesh;
 UPROPERTY(VisibleAnywhere) TObjectPtr<class USkeletalMeshComponent> NPCMesh;
 UPROPERTY(VisibleAnywhere) TObjectPtr<class UTextRenderComponent> Label;
private:
 UPROPERTY() TObjectPtr<class UAnimSequence> IdleAnimation;
 TWeakObjectPtr<class ATPSCharacter> Miner;
 FVector MiningOrigin;
 float Elapsed = 0;
 float RequiredSeconds = 3;
 double AvailableAt = 0;
 uint32 StartActionSerial = 0;
 bool bAvailable = true;
};
