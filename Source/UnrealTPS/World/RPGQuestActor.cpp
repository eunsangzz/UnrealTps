#include "RPGQuestActor.h"
#include "Components/SphereComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"
#include "../Character/TPSCharacter.h"
#include "../RPG/RPGProgressionComponent.h"

ARPGQuestActor::ARPGQuestActor()
{
	InteractionBounds = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionBounds"));
	SetRootComponent(InteractionBounds);
	InteractionBounds->InitSphereRadius(60.f);
	InteractionBounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBounds->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBounds->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBounds->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
	InteractionBounds->SetCanEverAffectNavigation(false);
	NPCMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("NPCMesh"));
	NPCMesh->SetupAttachment(RootComponent);
	NPCMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NPCMesh->SetCanEverAffectNavigation(false);
	NPCMesh->SetRelativeRotation(FRotator(0,-90,0));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> NPC(TEXT("/Game/ParagonLtBelica/Characters/Heroes/Belica/Meshes/Belica.Belica"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/ParagonLtBelica/Characters/Heroes/Belica/Animations/Idle.Idle"));
	NPCMesh->SetSkeletalMeshAsset(NPC.Object);
	IdleAnimation = Idle.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Leaf(TEXT("/Game/RPG/World/M_Leaf.M_Leaf"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Flower(TEXT("/Game/RPG/World/M_Flower.M_Flower"));
	for (int32 Index=0;Index<5;++Index)
	{
		auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("HerbPart%d"),Index));
		Part->SetupAttachment(RootComponent);
		Part->SetStaticMesh(Sphere.Object);
		Part->SetMaterial(0,Index == 4 ? Flower.Object : Leaf.Object);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		const float Angle = Index * UE_PI * 0.5f;
		Part->SetRelativeLocation(Index == 4 ? FVector(0,0,38) : FVector(FMath::Cos(Angle)*14,FMath::Sin(Angle)*14,15));
		Part->SetRelativeRotation(FRotator(25,Index*90.f,0));
		Part->SetRelativeScale3D(Index == 4 ? FVector(.16f) : FVector(.5f,.18f,.08f));
		PlantParts.Add(Part);
	}
	NameLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("NameLabel"));
	NameLabel->SetupAttachment(RootComponent);
	NameLabel->SetHorizontalAlignment(EHTA_Center);
	NameLabel->SetWorldSize(22.f);
	NameLabel->SetTextRenderColor(FColor(240,220,100));
}

void ARPGQuestActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	NPCMesh->SetVisibility(bQuestGiver);
	NPCMesh->SetRelativeRotation(FRotator(0,90,0));
	for (UStaticMeshComponent* Part : PlantParts) Part->SetVisibility(!bQuestGiver);
	NameLabel->SetRelativeLocation(FVector(0,0,bQuestGiver ? 205.f : 70.f));
	NameLabel->SetRelativeRotation(FRotator(0,180,0));
	NameLabel->SetText(FText::FromString(bQuestGiver ? TEXT("MIRA  [F]") : TEXT("HERB  [F]")));
}

void ARPGQuestActor::BeginPlay()
{
	Super::BeginPlay();
	OnConstruction(GetActorTransform());
	if (bQuestGiver && IdleAnimation) NPCMesh->PlayAnimation(IdleAnimation,true);
}

bool ARPGQuestActor::CanInteract_Implementation(APawn* Interactor) const
{
	const auto* Player = Cast<ATPSCharacter>(Interactor);
	return HasAuthority() && bAvailable && Player && !Player->IsDead() && Player->GetProgression()
		&& FVector::DistSquared(Player->GetActorLocation(),GetActorLocation()) <= FMath::Square(250.f);
}

FString ARPGQuestActor::GetInteractionText_Implementation(APawn* Interactor) const
{
	const auto* Player = Cast<ATPSCharacter>(Interactor);
	if (!Player || !Player->GetProgression()) return FString();
	const FRPGProfile Profile = Player->GetProgression()->GetProfile();
	if (!bQuestGiver) return TEXT("[F] 약초 채집");
	if (Profile.HerbQuestState == 0) return TEXT("[F] 미라: 약초 3개를 구해 주세요 (퀘스트 수락)");
	if (Profile.HerbQuestState == 2) return TEXT("미라: 고마워요! 덕분에 약을 만들 수 있겠어요.");
	return Profile.Herbs >= 3 ? TEXT("[F] 약초 전달 — 경험치 150 / 골드 50")
		: FString::Printf(TEXT("미라: 햇살 초원에서 약초를 모아 주세요 (%d/3)"),Profile.Herbs);
}

void ARPGQuestActor::Interact_Implementation(APawn* Interactor)
{
	if (!CanInteract_Implementation(Interactor)) return;
	auto* Progression = CastChecked<ATPSCharacter>(Interactor)->GetProgression();
	if (bQuestGiver)
	{
		if (Progression->GetProfile().HerbQuestState == 0) Progression->AcceptHerbQuest();
		else Progression->CompleteHerbQuest();
	}
	else if (Progression->GatherHerb())
	{
		bAvailable = false;
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		GetWorldTimerManager().SetTimer(RegrowTimer,this,&ARPGQuestActor::Regrow,FMath::Max(1.f,RegrowSeconds),false);
	}
}

void ARPGQuestActor::Regrow()
{
	bAvailable = true;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
}
