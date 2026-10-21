#include "RPGEquipmentActor.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "../Character/TPSCharacter.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGPlayerController.h"
#include "../Components/RPGSkillComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

ARPGEquipmentActor::ARPGEquipmentActor()
{
 PrimaryActorTick.bCanEverTick = true;
 Bounds = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionBounds"));
 SetRootComponent(Bounds);
 Bounds->InitSphereRadius(65);
 Bounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
 Bounds->SetCollisionObjectType(ECC_WorldDynamic);
 Bounds->SetCollisionResponseToAllChannels(ECR_Ignore);
 Bounds->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
 Bounds->SetCanEverAffectNavigation(false);
 OreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ore"));
 OreMesh->SetupAttachment(RootComponent);
 OreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 OreMesh->SetCanEverAffectNavigation(false);
 static ConstructorHelpers::FObjectFinder<UStaticMesh> Rock(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
 OreMesh->SetStaticMesh(Rock.Object);
 static ConstructorHelpers::FObjectFinder<UMaterialInterface> OreMaterial(TEXT("/Game/RPG/World/M_Stone.M_Stone"));
 OreMesh->SetMaterial(0,OreMaterial.Object);
 OreMesh->SetRelativeLocation(FVector(0,0,35));
 OreMesh->SetRelativeScale3D(FVector(1.2f,.9f,.8f));
 NPCMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Blacksmith"));
 NPCMesh->SetupAttachment(RootComponent);
 NPCMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 NPCMesh->SetCanEverAffectNavigation(false);
 static ConstructorHelpers::FObjectFinder<USkeletalMesh> NPC(TEXT("/Game/ParagonLtBelica/Characters/Heroes/Belica/Meshes/Belica.Belica"));
 NPCMesh->SetSkeletalMeshAsset(NPC.Object);
 static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/ParagonLtBelica/Characters/Heroes/Belica/Animations/Idle_Relaxed.Idle_Relaxed"));
 IdleAnimation=Idle.Object;
 NPCMesh->SetRelativeRotation(FRotator(0,90,0));
 Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
 Label->SetupAttachment(RootComponent);
 Label->SetHorizontalAlignment(EHTA_Center);
 Label->SetWorldSize(22);
 Label->SetTextRenderColor(FColor(220,190,110));
 Label->SetRelativeRotation(FRotator(0,180,0));
}
void ARPGEquipmentActor::BeginPlay()
{
 Super::BeginPlay();
 OnConstruction(GetActorTransform());
 if(bBlacksmith && IdleAnimation && !IdleAnimation->IsValidAdditive()) NPCMesh->PlayAnimation(IdleAnimation,true);
}
void ARPGEquipmentActor::OnConstruction(const FTransform& Transform)
{
 Super::OnConstruction(Transform);
 NPCMesh->SetVisibility(bBlacksmith);
 OreMesh->SetVisibility(!bBlacksmith);
 Label->SetRelativeLocation(FVector(0,0,bBlacksmith ? 205 : 110));
 Label->SetText(FText::FromString(bBlacksmith ? TEXT("BLACKSMITH [F]") : TEXT("ORE [F]")));
}
bool ARPGEquipmentActor::CanInteract_Implementation(APawn* Interactor) const
{
 const auto* P = Cast<ATPSCharacter>(Interactor);
 return HasAuthority() && bAvailable && P && !P->IsDead() && P->GetProgression() && !P->GetSkills()->IsCasting()
  && (bBlacksmith || !Miner.IsValid()) && FVector::DistSquared(P->GetActorLocation(),GetActorLocation()) <= FMath::Square(250.f);
}
FString ARPGEquipmentActor::GetInteractionText_Implementation(APawn* Interactor) const
{
 return bBlacksmith ? TEXT("[F] 대장장이 · 장비 제작 / 강화") : TEXT("[F] 광석 채광 · 3초 · 이동/피격 시 취소");
}
void ARPGEquipmentActor::Interact_Implementation(APawn* Interactor)
{
 if (!CanInteract_Implementation(Interactor)) return;
 auto* Player = CastChecked<ATPSCharacter>(Interactor);
 auto* PC = Cast<ARPGPlayerController>(Player->GetController());
 if (!PC || PC->HasEquipmentMenu()) return;
 if (bBlacksmith) { PC->OpenBlacksmith(this); return; }
 if (!Player->GetProgression()->CanChangeEquipment()) { Player->GetProgression()->Notify(TEXT("전투 중에는 채광할 수 없습니다.")); return; }
 PC->CancelMining();
 Miner = Player;
 MiningOrigin = Player->GetActorLocation();
 Elapsed = 0;
 RequiredSeconds = FMath::Max(.1f, Player->GetProgression()->GetEquipmentData()->MiningSeconds);
 StartActionSerial = Player->GetProgression()->GetActionSerial();
}
void ARPGEquipmentActor::CancelMining(APawn* Player)
{
 if (Miner.IsValid() && Miner.Get() == Player)
 {
  if (Miner->GetProgression()) Miner->GetProgression()->Notify(TEXT("채광이 취소되었습니다."));
  Miner.Reset(); Elapsed = 0;
 }
}
void ARPGEquipmentActor::Tick(float DeltaSeconds)
{
 Super::Tick(DeltaSeconds);
 if (!HasAuthority() || bBlacksmith) return;
 if (!bAvailable && GetWorld()->GetTimeSeconds() >= AvailableAt)
 {
  bAvailable = true; SetActorHiddenInGame(false); SetActorEnableCollision(true);
 }
 auto* P = Miner.Get();
 if (!P) return;
 auto* PC = Cast<ARPGPlayerController>(P->GetController());
 auto* Growth = P->GetProgression();
 if (!Growth || P->IsDead() || !PC || PC->HasAnyRPGMenu() || P->GetSkills()->IsCasting()
  || !P->GetCharacterMovement()->IsMovingOnGround() || P->GetVelocity().SizeSquared2D() > 1.f
  || FVector::DistSquared(P->GetActorLocation(),MiningOrigin) > 1.f || Growth->GetActionSerial() != StartActionSerial)
 { CancelMining(P); if (Growth) Growth->Notify(TEXT("채광이 취소되었습니다.")); return; }
 Elapsed += DeltaSeconds;
 Growth->Notify(FString::Printf(TEXT("채광 중  %.1f / %.1f초"), FMath::Min(Elapsed,RequiredSeconds), RequiredSeconds));
 if (Elapsed < RequiredSeconds) return;
 Miner.Reset();
 if (Growth->GrantMaterial(ERPGMaterial::Ore, FMath::Max(1,Growth->GetEquipmentData()->OreYield)))
 {
  bAvailable = false;
  AvailableAt = GetWorld()->GetTimeSeconds() + FMath::Max(1.f,Growth->GetEquipmentData()->RespawnSeconds);
  SetActorHiddenInGame(true); SetActorEnableCollision(false);
 }
}
