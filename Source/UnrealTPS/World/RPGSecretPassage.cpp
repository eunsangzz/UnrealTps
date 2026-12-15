#include "RPGSecretPassage.h"
#include "RPGWorldGameMode.h"
#include "../Character/TPSCharacter.h"
#include "../RPG/RPGProgressionComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

TConstArrayView<FSecretCave> FSecretCave::All()
{
	static const FSecretCave Caves[]={
		{1,TEXT("RPG_AshCave"),TEXT("Secret.Ash"),TEXT("잿빛 심굴"),TEXT("불씨를 깨운 자"),
			{4700,2850,0},90,{3860,-990,43}},
		{2,TEXT("RPG_MirrorCave"),TEXT("Secret.Mirror"),TEXT("거울별 동굴"),TEXT("거울 너머의 발자국"),
			{4700,-2850,0},-90,{3860,990,43}}
	};
	return MakeArrayView(Caves);
}

const FSecretCave* FSecretCave::Inside(const UWorld* World)
{
	if (!World) return nullptr;
	const FName Map(*UGameplayStatics::GetCurrentLevelName(World,true));
	for (const auto& C : All()) if (C.Level==Map) return &C;
	return nullptr;
}

const FSecretCave* FSecretCave::ByChest(FName Key)
{
	for (const auto& C : All()) if (C.Chest==Key) return &C;
	return nullptr;
}

const FSecretCave* FSecretCave::InRegion(int32 Index)
{
	for (const auto& C : All()) if (C.Region==Index) return &C;
	return nullptr;
}

ARPGSecretPassage::ARPGSecretPassage()
{
	PrimaryActorTick.bCanEverTick=true;
	PrimaryActorTick.TickGroup=TG_PostPhysics;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Threshold")));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Rock(TEXT("/Game/ModularSciFiStation/Environment/Rocks/SM_rock_03"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Block(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone(TEXT("/Game/RPG/World/Nature/M_LichenBoulder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Amber(TEXT("/Game/RPG/Dungeons/M_EmberVein"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ice(TEXT("/Game/RPG/Dungeons/M_AstralVein"));
	Flame=Amber.Object;
	Moon=Ice.Object;

	auto Part=[&](FName Name,UStaticMesh* Model,FVector Center,FVector Size,FRotator Rotation)
	{
		auto* C=CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(Model);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		const FBox Bounds=Model->GetBoundingBox();
		const FVector Scale=Size/Bounds.GetSize();
		C->SetRelativeScale3D(Scale);
		C->SetRelativeLocationAndRotation(Center-Rotation.RotateVector(Bounds.GetCenter()*Scale),Rotation);
		for (int32 I=0;I<C->GetNumMaterials();++I) C->SetMaterial(I,Stone.Object);
		return C;
	};
	auto Barrier=[&](FName Name,FVector Center,FVector Extent)
	{
		auto* C=CreateDefaultSubobject<UBoxComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->InitBoxExtent(Extent);
		C->SetRelativeLocation(Center);
		C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		C->SetGenerateOverlapEvents(false);
		return C;
	};
	for (int32 S : {-1,1})
	{
		Part(S<0 ? TEXT("West") : TEXT("East"),Rock.Object,{95,334.*S,206},{616,438,810},{0,9.*S,11.*S});
		Barrier(S<0 ? TEXT("Left") : TEXT("Right"),{110,305.*S,245},{184,169,270});
	}
	Part(TEXT("Arch"),Rock.Object,{125,0,530},{610,990,453},{0,0,7});
	Barrier(TEXT("Lintel"),{82,0,508},{165,210,201});
	Barrier(TEXT("Backstop"),{320,0,240},{37,250,260});
	Gate=Barrier(TEXT("Seal"),{30,0,142},{34,140,163});
	Veil=Part(TEXT("Veil"),Rock.Object,{72,0,144},{195,448,482},{0,0,0});
	for (int32 I=0;I<5;++I)
	{
		auto* Mark=Part(*FString::Printf(TEXT("Rune%d"),I),Block.Object,{-27,0,120},{4,4,32},FRotator::ZeroRotator);
		Sigils.Add(Mark);
	}
	Light=CreateDefaultSubobject<UPointLightComponent>(TEXT("Glimmer"));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation({-62,0,115});
	Light->SetAttenuationRadius(230);
	Light->SetCastShadows(false);
	Light->SetIntensity(90);
}

void ARPGSecretPassage::BeginPlay()
{
	Super::BeginPlay();
	const auto* Mode=GetWorld()->GetAuthGameMode<ARPGWorldGameMode>();
	Cave=Mode ? FSecretCave::InRegion(Mode->CurrentTown()) : nullptr;
	if (!Cave) { Destroy(); return; }
	const bool Blue=Cave->Region==2;
	Light->SetLightColor(Blue ? FLinearColor(.17f,.6f,1) : FLinearColor(1,.22f,.04f));
	for (int32 I=0;I<Sigils.Num();++I)
	{
		auto* Mark=Sigils[I].Get();
		Mark->SetMaterial(0,Blue ? Moon.Get() : Flame.Get());
		if (Blue)
		{
			const double Angle=(I-2)*37.;
			const double Theta=FMath::DegreesToRadians(Angle);
			Mark->SetRelativeLocationAndRotation({-29,36*FMath::Cos(Theta),127+36*FMath::Sin(Theta)},FRotator(0,0,-Angle));
			Mark->SetRelativeScale3D({.04,I==2 ? .07 : .045,.243});
		}
		else
		{
			const double Angle=I%2 ? 36. : -36.;
			Mark->SetRelativeLocationAndRotation({-29,0,74.+I*25.},FRotator(0,0,Angle));
		}
	}
}

bool ARPGSecretPassage::CanReach(ATPSCharacter* Hero) const
{
	if (!Cave || !HasAuthority() || IsOpen() || bTravelling || !IsValid(Hero) || Hero->IsDead() ||
		Hero->GetWorld()!=GetWorld() || Hero->DuelLocked() || !Hero->GetProgression()) return false;
	const FVector Local=GetActorTransform().InverseTransformPosition(Hero->GetActorLocation());
	if (Local.X>0 || Local.X< -450 || FMath::Abs(Local.Y)>96 || Local.Z<45 || Local.Z>160) return false;
	FCollisionQueryParams Sight(SCENE_QUERY_STAT(SecretSeal),false,Hero);
	Sight.AddIgnoredActor(this);
	return !GetWorld()->LineTraceTestByChannel(Hero->GetActorLocation(),GetActorLocation()+FVector(0,0,116),ECC_Visibility,Sight);
}

void ARPGSecretPassage::OnHeavyContact(ATPSCharacter* Hero,FVector End,float Radius)
{
	if (!Cave || Cave->Region!=1 || !CanReach(Hero) || !Hero->IsHeavyAttacking()) return;
	const FVector Mark=GetActorTransform().TransformPosition({-28,0,115});
	if (FVector::DotProduct(Hero->GetActorForwardVector(),GetActorForwardVector())<.77 ||
		FMath::PointDistToSegment(Mark,Hero->GetActorLocation(),End)>Radius) return;
	Open(Hero);
}

void ARPGSecretPassage::OnRoll(ATPSCharacter* Hero,FVector Direction)
{
	if (!Cave || Cave->Region!=2 || !CanReach(Hero) || !Hero->IsRolling()) return;
	const auto Local=GetActorQuat().UnrotateVector(Direction);
	if (Local.X<.9) return;
	const FVector Start=GetActorTransform().InverseTransformPosition(Hero->GetActorLocation());
	if (FMath::Abs(Start.Y-Start.X*Local.Y/Local.X)>86) return;
	Open(Hero);
}

void ARPGSecretPassage::Open(ATPSCharacter* Hero)
{
	Traveller=Hero;
	Previous=GetActorTransform().InverseTransformPosition(Hero->GetActorLocation());
	OpenUntil=GetWorld()->GetTimeSeconds()+(Cave->Region==1 ? 8. : .6);
	Gate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Light->SetIntensity(1600);
	if (Cave->Region==1)
	{
		Veil->SetVisibility(false);
		for (UStaticMeshComponent* Mark : Sigils) Mark->SetVisibility(false);
		Hero->GetProgression()->Notify(TEXT("봉인이 깨졌다  ·  틈이 닫히기 전에 통과하세요"),ERPGGrade::Epic);
	}
}

void ARPGSecretPassage::Close()
{
	Traveller.Reset();
	OpenUntil=0;
	Gate->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Veil->SetVisibility(true);
	for (UStaticMeshComponent* Mark : Sigils) Mark->SetVisibility(true);
	Light->SetIntensity(90);
}

void ARPGSecretPassage::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Cave || bTravelling) return;
	auto* Hero=Cast<ATPSCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
	if (!Hero || Hero->IsDead())
	{
		if (IsOpen()) Close();
		return;
	}
	const FVector Here=GetActorTransform().InverseTransformPosition(Hero->GetActorLocation());
	if (!IsOpen())
	{
		if (Here.SizeSquared2D()>FMath::Square(780.)) bHintShown=false;
		if (!bHintShown && Here.X<0 && Here.X> -385 && FMath::Abs(Here.Y)<155 && Hero->GetProgression())
		{
			bHintShown=true;
			Hero->GetProgression()->Notify(Cave->Region==1 ? TEXT("갈라진 돌이 묵직한 울림에 떨린다") :
				TEXT("달무늬에 비친 그림자가 먼저 몸을 굴린다"),ERPGGrade::Rare);
		}
		return;
	}
	const bool Timely=GetWorld()->GetTimeSeconds()<=OpenUntil && Traveller.Get()==Hero &&
		(Cave->Region==1 || Hero->IsRolling());
	if (Timely && Previous.X<16 && Here.X>=16 && Here.Z<200 && Here.Z>30)
	{
		const double T=(16-Previous.X)/(Here.X-Previous.X);
		if (FMath::Abs(FMath::Lerp(Previous.Y,Here.Y,T))<106)
		{
			bTravelling=true;
			UGameplayStatics::OpenLevel(this,Cave->Level);
			return;
		}
	}
	Previous=Here;
	if (Timely) return;
	// Restore a clear approach if the seal expires around the player's capsule.
	if (Here.X>= -50 && Here.X<300 && FMath::Abs(Here.Y)<185 && Here.Z<385)
	{
		const FVector Retreat=GetActorTransform().TransformPosition({-117,FMath::Clamp(Here.Y,-75.,75.),Here.Z});
		if (!Hero->TeleportTo(Retreat,Hero->GetActorRotation())) return;
	}
	Close();
}
