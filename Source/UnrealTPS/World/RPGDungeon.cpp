#include "RPGDungeon.h"
#include "RPGSecretPassage.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Components/RPGSkillComponent.h"
#include "../Enemy/DungeonSentinel.h"
#include "../Enemy/DungeonBoss.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

ADungeonPortal::ADungeonPortal()
{
	auto* Sphere=CreateDefaultSubobject<USphereComponent>(TEXT("Use"));
	SetRootComponent(Sphere);
	Sphere->InitSphereRadius(85);
	Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Sphere->SetCollisionObjectType(ECC_WorldDynamic);
	Sphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	Sphere->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
	Sphere->SetCanEverAffectNavigation(false);
	Beacon=CreateDefaultSubobject<UPointLightComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(Sphere);
	Beacon->SetCastShadows(false);
	Beacon->SetIntensity(5200);
	Beacon->SetAttenuationRadius(510);
}
void ADungeonPortal::BeginPlay()
{
	Super::BeginPlay();
	Beacon->SetLightColor(IsEmberRoute() ? FLinearColor(1,.25f,.045f) : FLinearColor(.2f,.58f,1));
}
bool ADungeonPortal::IsEmberRoute() const
{
	return Route==EDungeonRoute::Canyon || Route==EDungeonRoute::Mine || Route==EDungeonRoute::Pit;
}

FString ADungeonPortal::Label() const
{
	if (const auto* Cave=FSecretCave::Inside(GetWorld()))
		return Cave->Region==1 ? TEXT("불씨 협곡으로 나가기") : TEXT("별내림 숲으로 나가기");
	switch (Route)
	{
	case EDungeonRoute::Canyon: return TEXT("불씨 협곡  Lv.5~9");
	case EDungeonRoute::Grove: return TEXT("별내림 숲  Lv.8~12");
	case EDungeonRoute::Mine: return TEXT("잿불 광산  Lv.7~9");
	case EDungeonRoute::Sanctum: return TEXT("별빛 성소  Lv.10~12");
	case EDungeonRoute::Pit: return TEXT("숯불 갱도  Lv.6~7");
	case EDungeonRoute::Vault: return TEXT("달그늘 묘실  Lv.9~10");
	case EDungeonRoute::Home: return TEXT("바람숲 마을 귀환");
	default:
		const auto* Mode=GetWorld()->GetAuthGameMode<ARPGDungeonMode>();
		return Mode && Mode->IsSanctum() ? TEXT("달샘 마을 귀환") : TEXT("화롯골 귀환");
	}
}
bool ADungeonPortal::CanInteract_Implementation(APawn* Pawn) const
{
	auto* P=Cast<ATPSCharacter>(Pawn);
	if (!P || !HasAuthority() || bTravelling || P->IsDead() || P->GetSkills()->IsCasting() ||
		P->GetWorld()!=GetWorld() || FVector::DistSquared(GetActorLocation(),P->GetActorLocation())>FMath::Square(250.f)) return false;
	const auto* Mode=GetWorld()->GetAuthGameMode<ARPGDungeonMode>();
	if (Mode && (Mode->InCombat() || (Route==EDungeonRoute::Finish && !Mode->IsComplete()))) return false;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DungeonGate),false,P);
	return !GetWorld()->LineTraceSingleByChannel(Hit,P->GetActorLocation(),GetActorLocation(),ECC_Visibility,Query) || Hit.GetActor()==this;
}
FString ADungeonPortal::GetInteractionText_Implementation(APawn*) const
{
	return TEXT("[F] ")+Label();
}
void ADungeonPortal::Interact_Implementation(APawn* Pawn)
{
	if (!CanInteract_Implementation(Pawn)) return;
	if (const auto* Cave=FSecretCave::Inside(GetWorld()))
	{
		bTravelling=true;
		UGameplayStatics::OpenLevel(this,ARPGWorldGameMode::TownLevel(Cave->Region),true,TEXT("CaveExit=1"));
		return;
	}
	FName Map;
	switch (Route)
	{
	case EDungeonRoute::Canyon: Map=TEXT("RPG_EmberCanyon"); break;
	case EDungeonRoute::Grove: Map=TEXT("RPG_StarGrove"); break;
	case EDungeonRoute::Mine: Map=TEXT("RPG_EmberMine"); break;
	case EDungeonRoute::Sanctum: Map=TEXT("RPG_StarSanctum"); break;
	case EDungeonRoute::Pit: Map=TEXT("RPG_CinderPit"); break;
	case EDungeonRoute::Vault: Map=TEXT("RPG_MoonVault"); break;
	case EDungeonRoute::Home: Map=TEXT("RPG_Adventure"); break;
	default:
		const auto* Mode=GetWorld()->GetAuthGameMode<ARPGDungeonMode>();
		if (!Mode) return;
		Map=Mode->IsSanctum() ? TEXT("RPG_StarGrove") : TEXT("RPG_EmberCanyon");
	}
	bTravelling=true;
	UGameplayStatics::OpenLevel(this,Map);
}

FString ARPGDungeonMode::DungeonName() const
{
	return URPGProgressionComponent::TripName(bSmall ?
		(bStars ? ERPGExpedition::MoonVault : ERPGExpedition::CinderPit) :
		(bStars ? ERPGExpedition::StarSanctum : ERPGExpedition::EmberMine));
}

ARPGDungeonMode::ARPGDungeonMode()
{
	PrimaryActorTick.TickInterval=.04f;
}
void ARPGDungeonMode::StartPlay()
{
	const FString Map=GetWorld()->GetMapName();
	bStars=Map.EndsWith(TEXT("RPG_StarSanctum")) || Map.EndsWith(TEXT("RPG_MoonVault"));
	bSmall=Map.EndsWith(TEXT("RPG_CinderPit")) || Map.EndsWith(TEXT("RPG_MoonVault"));
	Super::StartPlay();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		if (It->ActorHasTag(TEXT("DungeonDoor"))) Doors.Add(*It);
	PrepareRoom();
}
FVector ARPGDungeonMode::RoomCenter() const
{
	return FVector(1600+3200*Room,Room==1 ? (bStars ? 600 : -600) : 0,0);
}
void ARPGDungeonMode::SetDoors()
{
	for (AActor* Door : Doors)
	{
		const int32 Index=FMath::RoundToInt(Door->GetActorLocation().X/3200.);
		const bool Closed=Index>Room || (bFighting && Index==Room);
		Door->SetActorHiddenInGame(!Closed);
		Door->SetActorEnableCollision(Closed);
	}
}
ADuelBoss* ARPGDungeonMode::GetDuelBoss() const { return Boss.Get(); }

void ARPGDungeonMode::PrepareRoom()
{
	bFighting=false;
	Group.Reset();
	Boss=nullptr;
	SetDoors();
	if (IsComplete()) return;
	if (Room==2)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Boss=GetWorld()->SpawnActor<ADungeonBoss>(bStars ? AStarJudge::StaticClass() : AEmberLord::StaticClass(),
			RoomCenter()+FVector(300,0,173),FRotator(0,180,0),Spawn);
		return;
	}
	const bool Elite=bSmall && Room==1;
	const int32 Count=(bSmall ? Room==0 : Room==1) ? 2 : 1;
	for (int32 I=0; I<Count; ++I)
	{
		const FVector Spot=RoomCenter()+FVector(300+(I*230),Count==2 ? (I ? 455 : -455) : 0,148);
		const FTransform Pose(FRotator(0,180,0),Spot);
		auto* Mob=GetWorld()->SpawnActorDeferred<ADungeonSentinel>(
			bStars ? AStarOracle::StaticClass() : ADungeonSentinel::StaticClass(),Pose,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Mob)
		{
			Mob->Setup(Level(),I,Elite);
			Group.Add(Mob);
			Mob->FinishSpawning(Pose);
		}
	}
}
int32 ARPGDungeonMode::Remaining() const
{
	int32 Count=IsValid(Boss) && !Boss->HealthComponent->IsDead() ? 1 : 0;
	for (ADungeonSentinel* Mob : Group) if (IsValid(Mob) && !Mob->HealthComponent->IsDead()) ++Count;
	return Count;
}
void ARPGDungeonMode::CheckClear()
{
	if (!bFighting || Remaining()>0) return;
	++Room;
	PrepareRoom();
}
void ARPGDungeonMode::Tick(float Dt)
{
	// Use the same checkpoint on a fall so the party cannot respawn behind a locked door.
	if (auto* Controller=GetWorld()->GetFirstPlayerController())
		if (auto* Pawn=Cast<ATPSCharacter>(Controller->GetPawn()); Pawn && Pawn->GetActorLocation().Z < -1500.f)
		{
			Pawn->GetHealthComponent()->Die();
			RespawnInTown(Controller);
		}
	Super::Tick(Dt);
	if (IsComplete() || bFighting) return;
	auto* PC=GetWorld()->GetFirstPlayerController();
	auto* Player=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (Player && !Player->IsDead() && Player->GetActorLocation().X>RoomCenter().X-950)
	{
		bFighting=true;
		SetDoors();
		if (IsValid(Boss)) Boss->Engage(Player);
		for (ADungeonSentinel* Mob : Group) if (IsValid(Mob) && !Mob->HealthComponent->IsDead()) Mob->Engage();
	}
}
void ARPGDungeonMode::RespawnInTown(AController* PC)
{
	if (!PC || !PC->GetPawn()) return;
	auto* Player=Cast<ATPSCharacter>(PC->GetPawn());
	if (!Player || !Player->IsDead()) return;
	bFighting=false;
	if (IsValid(Boss)) Boss->ResetFight();
	for (ADungeonSentinel* Mob : Group) if (IsValid(Mob) && !Mob->HealthComponent->IsDead()) Mob->ResetFight();
	SetDoors();
	Super::RespawnInTown(PC);
	if (Room>0 && !IsComplete() && PC->GetPawn())
		PC->GetPawn()->SetActorLocation(FVector(3200*Room-170,bStars ? 300 : -300,110),false,nullptr,ETeleportType::TeleportPhysics);
}
