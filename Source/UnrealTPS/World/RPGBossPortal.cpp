#include "RPGBossPortal.h"
#include "RPGBossGameMode.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "../Character/TPSCharacter.h"

ARPGBossPortal::ARPGBossPortal()
{
	InteractionSphere=CreateDefaultSubobject<USphereComponent>(TEXT("Interaction"));
	SetRootComponent(InteractionSphere);
	InteractionSphere->InitSphereRadius(90);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionSphere->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
	Crystal=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalCrystal"));
	Crystal->SetupAttachment(RootComponent);
	Crystal->SetRelativeLocation(FVector(0,0,90));
	Crystal->SetRelativeScale3D(FVector(1.2,1.2,2.8));
	Crystal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Shape(TEXT("/Engine/BasicShapes/Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Game/RPG/World/M_Rune"));
	Crystal->SetStaticMesh(Shape.Object); Crystal->SetMaterial(0,Mat.Object);
	Glow=CreateDefaultSubobject<UPointLightComponent>(TEXT("PortalGlow"));
	Glow->SetupAttachment(RootComponent); Glow->SetRelativeLocation(FVector(0,0,150));
	Glow->SetLightColor(FLinearColor(.1f,.8f,1)); Glow->SetIntensity(3000); Glow->SetAttenuationRadius(450);
}
bool ARPGBossPortal::CanInteract_Implementation(APawn* Player) const
{
	const ATPSCharacter* Character=Cast<ATPSCharacter>(Player);
	if (bTravelling || !Character || Character->IsDead() || FVector::DistSquared(Player->GetActorLocation(),GetActorLocation())>FMath::Square(250.f)) return false;
	const ARPGBossGameMode* Mode=GetWorld()->GetAuthGameMode<ARPGBossGameMode>();
	return !bReturnToTown || (Mode && Mode->CanReturn());
}
void ARPGBossPortal::Interact_Implementation(APawn* Player)
{
	if (!CanInteract_Implementation(Player)) return;
	bTravelling=true;
	UGameplayStatics::OpenLevel(this,bReturnToTown ? FName(TEXT("RPG_Adventure")) : FName(TEXT("RPG_BossRuins")));
}
FString ARPGBossPortal::GetInteractionText_Implementation(APawn*) const
{
	return bReturnToTown ? TEXT("[F] 바람숲 마을로 귀환") : TEXT("[F] 폐허의 수호자 · 권장 Lv.5–6 · 입장 제한 없음");
}
