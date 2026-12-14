#include "DungeonSentinel.h"
#include "../World/RPGDungeon.h"
#include "../Components/HealthComponent.h"
#include "../Components/EnemyPerceptionComponent.h"
#include "../Character/TPSCharacter.h"
#include "../Character/TPSLayeredAnimInstance.h"
#include "../RPG/RPGPlayerState.h"
#include "../RPG/RPGProgressionComponent.h"
#include "AIController.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace DungeonShapes
{
	struct FShape { float Reach, HalfWidth; int32 Count; };
	FShape Get(EDungeonCast Type,bool Elite)
	{
		switch (Type)
		{
		case EDungeonCast::Fault: return {1050.f, Elite ? 174.f : 132.f,1};
		case EDungeonCast::Fan: return {1750.f, Elite ? 115.f : 88.f,3};
		case EDungeonCast::Starfall: return {Elite ? 265.f : 195.f,0.f,1};
		default: return {Elite ? 505.f : 385.f,0.f,1};
		}
	}
	FVector Axis(FVector Facing,int32 Index)
	{
		return Facing.RotateAngleAxis(Index==0 ? 0.f : Index==1 ? 31.f : -31.f,FVector::UpVector);
	}
}

ADungeonSentinel::ADungeonSentinel()
{
	// Plain controller supplies walking physics. This pawn owns attack timing, not the field behavior tree.
	AIControllerClass=AAIController::StaticClass();
	PerceptionComponent->bDrawDetectionRange=false;
	GetCharacterMovement()->bOrientRotationToMovement=false;
	GetCapsuleComponent()->InitCapsuleSize(62,105);
	GetMesh()->SetRelativeLocation(FVector(0,0,-105));
	GetMesh()->SetRelativeRotation(FRotator(0,-90,0));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_Red/Meshes/Buff_Red"));
	GetMesh()->SetSkeletalMeshAsset(Body.Object);
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Idle(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_Red/Animations/Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Run(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_Red/Animations/Run_Fwd"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Hit(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_Red/Animations/Attack_Punch_01"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Slam(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_Red/Animations/Attack_BigSmash"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Death(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_Red/Animations/Death_Fwd"));
	LocomotionAnimation=Idle.Object; MoveAnimation=Run.Object; AttackAnimation=Hit.Object; Alternate=Slam.Object; Fallen=Death.Object;
	static ConstructorHelpers::FObjectFinder<UParticleSystem> FX(TEXT("/Game/ParagonMinions/FX/Particles/Minions/Shared/P_Minion_Melee_Impact"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Sound(TEXT("/Game/RPG/Boss/S_GuardianImpact"));
	Spark=FX.Object;
	Impact=Sound.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WarningMat(TEXT("/Game/RPG/Boss/M_GuardianWarning"));
	for (int32 I=0;I<3;++I)
	{
		auto* Mark=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Cast%d"),I));
		Mark->SetupAttachment(RootComponent);
		Mark->SetAbsolute(true,true,true);
		Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mark->SetCanEverAffectNavigation(false);
		Mark->SetCastShadow(false);
		Mark->SetStaticMesh(Plane.Object);
		Mark->SetMaterial(0,WarningMat.Object);
		Mark->SetVisibility(false);
		Marks.Add(Mark);
	}
}
AStarOracle::AStarOracle()
{
	bCaster=true;
	// The animated body is above the mesh pivot. Cull against the capsule around the wings.
	GetMesh()->bUseAttachParentBound=true;
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_Blue/Meshes/Buff_Blue"));
	GetMesh()->SetSkeletalMeshAsset(Body.Object);
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Idle(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_Blue/Animations/Idle_A"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Run(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_Blue/Animations/Fly_Fwd_FullSpeed"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Death(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_Blue/Animations/Death_Fwd"));
	LocomotionAnimation=Idle.Object; MoveAnimation=Run.Object; Fallen=Death.Object;
	AttackAnimation=nullptr; Alternate=nullptr;
}
void ADungeonSentinel::Setup(int32 Level,int32 Index,bool bFinal)
{
	EnemyLevel=Level; Order=Index; bElite=bFinal;
	const float Size=bElite ? 1.26f : 1.f;
	GetMesh()->SetRelativeScale3D(FVector(Size*(bCaster ? 2.28f : .9f)));
	const float H=105.f*Size;
	GetCapsuleComponent()->SetCapsuleSize(62*Size,H);
	// The flying clip already lifts the body ~156 cm above the imported origin.
	HoverBase=bCaster ? -335.f*Size : -H;
	GetMesh()->SetRelativeLocation(FVector(0,0,HoverBase));
	ChaseSpeed=PatrolSpeed=bCaster ? 245.f : 320.f;
	HealthComponent->MaxHealth=(165.f+(Level-7)*36.f)*(bElite ? 2.6f : 1.f);
}
void ADungeonSentinel::BeginPlay()
{
	Super::BeginPlay();
	Home=GetActorLocation();
	for (UStaticMeshComponent* Mark:Marks) Inks.Add(Mark->CreateDynamicMaterialInstance(0));
	GetMesh()->SetAnimInstanceClass(UTPSLayeredAnimInstance::StaticClass());
	Motion=CastChecked<UTPSLayeredAnimInstance>(GetMesh()->GetAnimInstance());
	Motion->PlaySequence(LocomotionAnimation,true);
	HealthComponent->SetInvulnerable(true);
}
void ADungeonSentinel::Engage()
{
	bActive=true;
	HealthComponent->SetInvulnerable(false);
	Rest=.45f+Order*.8f;
	Sequence=Order;
}
void ADungeonSentinel::ResetFight()
{
	bActive=false;
	Windup=Recovery=0;
	HideWarning();
	HealthComponent->SetInvulnerable(true);
	HealthComponent->Heal(HealthComponent->GetMaxHealth());
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocationAndRotation(Home,FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
	if (bCaster)
	{
		GetMesh()->SetRelativeLocation(FVector(0,0,HoverBase));
		GetMesh()->SetRelativeRotation(FRotator(0,-90,0));
	}
	Motion->PlaySequence(LocomotionAnimation,true);
}
FString ADungeonSentinel::Title() const
{
	if (bCaster) return bElite ? TEXT("별의 심판관") : TEXT("성소의 예언자");
	return bElite ? TEXT("용광로 파수꾼") : TEXT("잿불 파쇄자");
}
FString ADungeonSentinel::Warning() const
{
	switch (CastType)
	{
	case EDungeonCast::Fault: return TEXT("지면 균열  ·  옆으로");
	case EDungeonCast::Quake: return TEXT("분쇄  ·  거리 벌리기");
	case EDungeonCast::Starfall: return TEXT("별똥별  ·  원 밖으로");
	default: return TEXT("삼중 광선  ·  틈으로");
	}
}
bool ADungeonSentinel::InPattern(EDungeonCast Pattern,FVector Delta,FVector Facing,bool Elite)
{
	const auto Shape=DungeonShapes::Get(Pattern,Elite);
	if (!Shape.HalfWidth) return Delta.SizeSquared2D()<=FMath::Square(Shape.Reach);
	for (int32 I=0; I<Shape.Count; ++I)
	{
		const FVector D=DungeonShapes::Axis(Facing,I);
		const double Along=FVector::DotProduct(Delta,D);
		if (Along>=0 && Along<=Shape.Reach && FMath::Abs(D.X*Delta.Y-D.Y*Delta.X)<=Shape.HalfWidth) return true;
	}
	return false;
}
void ADungeonSentinel::ShowWarning(float Progress)
{
	const auto Shape=DungeonShapes::Get(CastType,bElite);
	const bool Line=Shape.HalfWidth>0;
	for (int32 I=0;I<Shape.Count;++I)
	{
		const FVector D=DungeonShapes::Axis(Aim,I);
		const float Width=Line ? Shape.HalfWidth : Shape.Reach;
		const FVector Pivot=Line ? Origin+D*(Shape.Reach*.5f) : Origin;
		auto* Mat=Inks[I].Get();
		Marks[I]->SetWorldTransform(FTransform(D.Rotation(),Pivot,FVector(Shape.Reach/(Line ? 100.f : 50.f),Width/50.f,1.f)));
		Mat->SetVectorParameterValue(TEXT("Origin"),FLinearColor(Origin.X,Origin.Y,Origin.Z));
		Mat->SetVectorParameterValue(TEXT("Facing"),FLinearColor(D.X,D.Y,0));
		Mat->SetVectorParameterValue(TEXT("Dimensions"),FLinearColor(Shape.Reach,Width,Line ? 2 : 0));
		Mat->SetVectorParameterValue(TEXT("Timing"),FLinearColor(Progress,Progress>.65f ? 1.f : 0.f,0.f));
		Marks[I]->SetVisibility(true);
	}
}
void ADungeonSentinel::HideWarning()
{
	for (UStaticMeshComponent* Mark:Marks) Mark->SetVisibility(false);
}
void ADungeonSentinel::StartCast(ATPSCharacter* Player)
{
	const bool Odd=(Sequence++%2)!=0;
	CastType=bCaster ? (Odd ? EDungeonCast::Fan : EDungeonCast::Starfall) : (Odd ? EDungeonCast::Quake : EDungeonCast::Fault);
	GetCharacterMovement()->StopMovementImmediately();
	ConsumeMovementInputVector();
	Aim=(Player->GetActorLocation()-GetActorLocation()).GetSafeNormal2D();
	if (Aim.IsNearlyZero()) Aim=GetActorForwardVector();
	SetActorRotation(Aim.Rotation());
	Origin=CastType==EDungeonCast::Starfall ? Player->GetActorLocation() : GetActorLocation();
	Origin.Z=8;
	CastLength=Windup=(Odd ? 1.22f : 1.02f)*(bElite ? .87f : 1.f);
	ShowWarning(0);
}
void ADungeonSentinel::Strike(ATPSCharacter* Player)
{
	HideWarning();
	const auto Shape=DungeonShapes::Get(CastType,bElite);
	for (int32 I=0;I<Shape.Count;++I)
	{
		const auto Direction=DungeonShapes::Axis(Aim,I);
		const int32 Count=Shape.HalfWidth ? 6 : 10;
		for (int32 J=0;J<Count;++J)
		{
			const FVector Point=Shape.HalfWidth ? Origin+Direction*((J+.5f)*Shape.Reach/Count)
				: Origin+Direction.RotateAngleAxis(360.f*J/Count,FVector::UpVector)*Shape.Reach*.88f;
			if (Spark) UGameplayStatics::SpawnEmitterAtLocation(GetWorld(),Spark,Point,FRotator::ZeroRotator,FVector(.85f));
		}
	}
	if (Impact) UGameplayStatics::PlaySoundAtLocation(this,Impact,Origin,.48f,bCaster ? 1.8f : .95f);
	const FVector P=Player->GetActorLocation();
	if (!InPattern(CastType,P-Origin,Aim,bElite) || Player->IsInSafeArea() || FMath::Abs(P.Z-Origin.Z)>260.f) return;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DungeonSight),false,this);
	Query.AddIgnoredActor(Player);
	if (GetWorld()->LineTraceTestByChannel(GetActorLocation(),P,ECC_Visibility,Query)) return;
	// One damage event even if all three rays cross the same player.
	Player->GetHealthComponent()->TakeDamage(18.f+2*(EnemyLevel-7)+(bElite ? 10.f : 0.f),GetController(),this);
}
void ADungeonSentinel::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!HasAuthority() || !bActive || IsFrozen() || HealthComponent->IsDead()) return;
	auto* P=Cast<ATPSCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
	if (!P || P->IsDead()) { ResetFight(); return; }
	if (Windup>0)
	{
		Windup=FMath::Max(0.f,Windup-Dt);
		const float T=1.f-Windup/CastLength;
		if (bCaster)
		{
			GetMesh()->SetRelativeLocation(FVector(0,0,HoverBase+30*FMath::Sin(PI*T)));
			GetMesh()->SetRelativeRotation(FRotator(-10*FMath::Sin(PI*T),-90,0));
		}
		else Motion->SampleSequence(CastType==EDungeonCast::Fault ? AttackAnimation.Get() : Alternate.Get(),T*.63f);
		if (Windup>0) ShowWarning(T);
		else
		{
			Rest=bElite ? .95f : 1.42f;
			Recovery=bCaster ? 0.f : .32f;
			Strike(P);
		}
		return;
	}
	Rest-=Dt;
	if (Recovery>0)
	{
		Recovery=FMath::Max(0.f,Recovery-Dt);
		Motion->SampleSequence(CastType==EDungeonCast::Fault ? AttackAnimation.Get() : Alternate.Get(),1.f-.37f*Recovery/.32f);
		return;
	}
	const bool CloseStrike=!bCaster && (Sequence%2)==1;
	const float Desired=bCaster ? 1150 : CloseStrike ? 260 : 740;
	const FVector To=P->GetActorLocation()-GetActorLocation();
	const bool Approach=To.Size2D()>Desired;
	const float Yaw=FMath::FixedTurn(GetActorRotation().Yaw,To.Rotation().Yaw,350*Dt);
	SetActorRotation(FRotator(0,Yaw,0));
	if (Approach)
	{
		SetAIState(EEnemyState::Chase);
		MoveDirectlyTo(P->GetActorLocation());
	}
	else
	{
		GetCharacterMovement()->StopMovementImmediately();
		if (Rest<=0) { StartCast(P); return; }
	}
	Motion->PlaySequence(Approach ? MoveAnimation.Get() : LocomotionAnimation.Get(),true,Approach ? GetSlowMultiplier() : 1.f,false,.14f);
}
void ADungeonSentinel::GrantDeathRewards(AController* Credit)
{
	if (bPaid || !HasAuthority() || !HealthComponent->IsDead()) return;
	bPaid=true; bActive=false; Windup=0;
	HideWarning();
	if (bCaster)
	{
		GetMesh()->SetRelativeLocation(FVector(0,0,HoverBase));
		GetMesh()->SetRelativeRotation(FRotator(0,-90,0));
	}
	if (Motion) Motion->PlaySequence(Fallen,false,1.f,true,.06f);
	if (auto* PS=Credit ? Credit->GetPlayerState<ARPGPlayerState>() : nullptr)
		PS->Progression->GrantDungeonLoot(bCaster,EnemyLevel,bElite);
	if (auto* Mode=GetWorld()->GetAuthGameMode<ARPGDungeonMode>()) Mode->CheckClear();
}
