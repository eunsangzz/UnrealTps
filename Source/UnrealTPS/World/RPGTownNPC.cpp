#include "RPGTownNPC.h"
#include "Components/SphereComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "../Character/TPSCharacter.h"
#include "../Components/RPGSkillComponent.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGPlayerController.h"

ARPGTownNPC::ARPGTownNPC()
{
	Bounds = CreateDefaultSubobject<USphereComponent>(TEXT("Interaction"));
	SetRootComponent(Bounds);
	Bounds->InitSphereRadius(65.f);
	Bounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Bounds->SetCollisionObjectType(ECC_WorldDynamic);
	Bounds->SetCollisionResponseToAllChannels(ECR_Ignore);
	Bounds->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
	Bounds->SetCanEverAffectNavigation(false);
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Villager"));
	Body->SetupAttachment(Bounds);
	Body->SetRelativeLocation(FVector(0,0,-85));
	Body->SetRelativeRotation(FRotator(0,-90,0));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
}
void ARPGTownNPC::BeginPlay()
{
	Super::BeginPlay();
	if (IdleClip && !IdleClip->IsValidAdditive()) Body->PlayAnimation(IdleClip,true);
}
FString ARPGTownNPC::Title() const
{
	switch (Service)
	{
	case ERPGTownRole::Merchant: return TEXT("상인 로안");
	case ERPGTownRole::Alchemist: return TEXT("연금술사 세라");
	case ERPGTownRole::Apothecary: return GetWorld()->GetMapName().EndsWith(TEXT("RPG_StarGrove")) ? TEXT("약사 루나") : TEXT("약사 이든");
	case ERPGTownRole::Ranger: return TEXT("정찰대장 카일");
	default: return FString();
	}
}
bool ARPGTownNPC::CanInteract_Implementation(APawn* Interactor) const
{
	const auto* Player = Cast<ATPSCharacter>(Interactor);
	if (!HasAuthority() || !Player || Player->GetWorld()!=GetWorld() || Player->IsDead() || !Player->IsInSafeArea()
		|| !Player->GetProgression() || Player->GetSkills()->IsCasting()
		|| FVector::DistSquared(GetActorLocation(),Player->GetActorLocation())>FMath::Square(250.f)) return false;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(TownService),false,Player);
	return !GetWorld()->LineTraceSingleByChannel(Hit,Player->GetActorLocation(),GetActorLocation(),ECC_Visibility,Query) || Hit.GetActor()==this;
}
FString ARPGTownNPC::GetInteractionText_Implementation(APawn*) const
{
	const TCHAR* Action = Service==ERPGTownRole::Merchant ? TEXT("장비 판매 / 강화석 구매")
		: Service==ERPGTownRole::Alchemist ? TEXT("회복 물약 조제") : Service==ERPGTownRole::Apothecary ? TEXT("회복 물약 구매") : TEXT("메인 퀘스트 / 토벌 의뢰");
	return FString::Printf(TEXT("[F] %s   ·   %s"), *Title(), Action);
}
void ARPGTownNPC::Interact_Implementation(APawn* Interactor)
{
	if (!CanInteract_Implementation(Interactor)) return;
	if (auto* PC = Cast<ARPGPlayerController>(Interactor->GetController())) PC->OpenTownService(this);
}
