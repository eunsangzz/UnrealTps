#include "RPGTreasure.h"
#include "RPGSecretPassage.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGPlayerController.h"
#include "../Character/TPSCharacter.h"
#include "../Components/RPGSkillComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	struct FCacheSite
	{
		const TCHAR* Map;
		const TCHAR* Key;
		double X, Y, Yaw;
	};
	// Local +X points out of the lock. Never reuse a key when moving a site.
	const FCacheSite Sites[] = {
		{TEXT("RPG_Adventure"),TEXT("Meadow.Banks"),6650,3070,-90},
		{TEXT("RPG_Adventure"),TEXT("Ruins.Orchard"),11810,-2710,90},
		{TEXT("RPG_EmberCanyon"),TEXT("Canyon.Cairn"),2760,-2280,0},
		{TEXT("RPG_EmberCanyon"),TEXT("Canyon.Spur"),8150,2370,-90},
		{TEXT("RPG_StarGrove"),TEXT("Grove.Alcove"),3830,2280,-90},
		{TEXT("RPG_StarGrove"),TEXT("Grove.Ridge"),6880,-2440,90},
		{TEXT("RPG_BossRuins"),TEXT("Guardian.Niche"),1690,445,180},
		{TEXT("RPG_CinderPit"),TEXT("Pit.Stockpile"),5440,-1330,180},
		{TEXT("RPG_MoonVault"),TEXT("Vault.Tomb"),3990,1740,-90},
		{TEXT("RPG_EmberMine"),TEXT("Mine.Shoring"),2350,632,180},
		{TEXT("RPG_EmberMine"),TEXT("Mine.Forge"),8650,-938,90},
		{TEXT("RPG_StarSanctum"),TEXT("Sanctum.Compass"),900,-795,0},
		{TEXT("RPG_StarSanctum"),TEXT("Sanctum.Altar"),8730,946,180}
	};
}

void ARPGTreasure::Populate(UWorld* World, const FRPGProfile& Profile)
{
	auto Place=[&](FName Id,FVector Center,double Yaw)
	{
		auto* Chest=World->SpawnActor<ARPGTreasure>(Center,FRotator(0,Yaw,0));
		if (!ensure(Chest)) return;
		Chest->Key=Id;
		if (Profile.OpenedTreasures.Contains(Id)) Chest->ShowOpened();
	};
	if (const auto* Cave=FSecretCave::Inside(World))
	{
		Place(Cave->Chest,Cave->Cache,Cave->Region==1 ? 90 : -90);
		return;
	}
	const FString Map=UGameplayStatics::GetCurrentLevelName(World,true);
	for (const auto& Site : Sites)
		if (Map==Site.Map) Place(FName(Site.Key),{Site.X,Site.Y,43},Site.Yaw);
}

FIntPoint ARPGTreasure::Progress(UWorld* World, const FRPGProfile& Profile)
{
	const FString Map=UGameplayStatics::GetCurrentLevelName(World,true);
	if (const auto* Cave=FSecretCave::Inside(World))
		return FIntPoint(Profile.OpenedTreasures.Contains(Cave->Chest) ? 1 : 0,1);
	FIntPoint Result(0,0);
	for (const auto& Site : Sites)
		if (Map==Site.Map)
		{
			++Result.Y;
			if (Profile.OpenedTreasures.Contains(FName(Site.Key))) ++Result.X;
		}
	return Result;
}

ARPGTreasure::ARPGTreasure()
{
	auto* Use=CreateDefaultSubobject<USphereComponent>(TEXT("Use"));
	SetRootComponent(Use);
	Use->InitSphereRadius(54);
	Use->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Use->SetCollisionObjectType(ECC_WorldDynamic);
	Use->SetCollisionResponseToAllChannels(ECR_Ignore);
	Use->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Wood(TEXT("/Game/RPG/World/Nature/M_OakCrossing"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Iron(TEXT("/Game/RPG/World/M_DarkStone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Brass(TEXT("/Game/RPG/World/M_Gold"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ember(TEXT("/Game/RPG/Dungeons/M_EmberVein"));
	auto Part=[&](FName Name,USceneComponent* Parent,FVector P,FVector Size,UMaterialInterface* Material)
	{
		auto* C=CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		C->SetRelativeLocation(P);
		C->SetRelativeScale3D(Size/100.);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(Cube.Object);
		C->SetMaterial(0,Material);
		return C;
	};
	Part(TEXT("Oak"),Use,{0,0,-18},{66,102,48},Wood.Object);
	Part(TEXT("Foot"),Use,{0,0,-39},{71,107,8},Iron.Object);
	Part(TEXT("Rim"),Use,{0,0,4},{70,106,6},Brass.Object);
	Part(TEXT("Lining"),Use,{0,0,8},{60,97,3},Iron.Object);
	Hinge=CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Use);
	Hinge->SetRelativeLocation({-33,0,10});
	Part(TEXT("Lid"),Hinge,{33,0,8},{68,105,16},Wood.Object);
	Part(TEXT("Crown"),Hinge,{33,0,19},{52,104,9},Wood.Object);
	for (int32 Side : {-1,1})
	{
		Part(Side<0 ? TEXT("BandL") : TEXT("BandR"),Use,{0,Side*38.,-16},{71,9,46},Iron.Object);
		Part(Side<0 ? TEXT("CapL") : TEXT("CapR"),Hinge,{33,Side*38.,9},{71,9,19},Brass.Object);
		Part(Side<0 ? TEXT("TopL") : TEXT("TopR"),Hinge,{33,Side*38.,20},{54,9,10},Brass.Object);
	}
	Part(TEXT("Lock"),Hinge,{70,0,-4},{7,19,25},Brass.Object);
	Clasp=Part(TEXT("Gem"),Hinge,{75,0,-4},{4,9,9},Ember.Object);
	Clasp->SetRelativeRotation(FRotator(0,0,45));
	Glow=CreateDefaultSubobject<UPointLightComponent>(TEXT("Glint"));
	Glow->SetupAttachment(Use);
	Glow->SetRelativeLocation(FVector(52,0,38));
	Glow->SetLightColor(FLinearColor(1,.48f,.12f));
	Glow->SetIntensity(250);
	Glow->SetAttenuationRadius(180);
	Glow->SetCastShadows(false);
}

void ARPGTreasure::ShowOpened()
{
	Hinge->SetRelativeRotation(FRotator(105,0,0));
	Clasp->SetVisibility(false);
	Glow->SetVisibility(false);
	SetActorEnableCollision(false);
}

bool ARPGTreasure::CanInteract_Implementation(APawn* Pawn) const
{
	auto* P=Cast<ATPSCharacter>(Pawn);
	if (!HasAuthority() || !P || P->GetWorld()!=GetWorld() || P->IsDead() || P->DuelLocked() ||
		P->GetSkills()->IsCasting() || !GetActorEnableCollision() || Key.IsNone() ||
		FVector::DistSquared(P->GetActorLocation(),GetActorLocation())>FMath::Square(210.)) return false;
	auto* PC=Cast<ARPGPlayerController>(P->GetController());
	const auto* Growth=P->GetProgression();
	if (!PC || PC->HasAnyRPGMenu() || !Growth || Growth->GetProfileView().OpenedTreasures.Contains(Key)) return false;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(TreasureSight),false,P);
	Query.AddIgnoredActor(this);
	return !GetWorld()->LineTraceTestByChannel(P->GetActorLocation(),GetActorLocation(),ECC_Visibility,Query);
}

FString ARPGTreasure::GetInteractionText_Implementation(APawn*) const
{
	return FSecretCave::ByChest(Key) ? TEXT("[F] 비밀동굴 업적 상자 열기") : TEXT("[F] 숨겨진 보물상자 열기");
}

void ARPGTreasure::Interact_Implementation(APawn* Pawn)
{
	if (!CanInteract_Implementation(Pawn)) return;
	if (CastChecked<ATPSCharacter>(Pawn)->GetProgression()->ClaimTreasure(Key)) ShowOpened();
}
