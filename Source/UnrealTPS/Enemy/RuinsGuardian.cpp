#include "RuinsGuardian.h"
#include "../Components/DuelComponents.h"
#include "AIController.h"
#include "Animation/AnimSequenceBase.h"
#include "../Character/TPSLayeredAnimInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/CapsuleComponent.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGPlayerState.h"

ARuinsGuardian::ARuinsGuardian()
{
	auto Clip=[](const TCHAR* Name)
	{
		const FString Path=FString(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/"))+Name;
		return ConstructorHelpers::FObjectFinder<UAnimSequenceBase>(*Path).Object;
	};
	Recoil=Clip(TEXT("Melee_Hit_Front_05_A"));
	BraceHit=Clip(TEXT("Melee_Knock_Bwd_01_A"));
	Collapse=Clip(TEXT("Melee_Stun_01_B"));
	Kneel=Clip(TEXT("Melee_Stun_02_B"));
	Rise=Clip(TEXT("Melee_Stun_03_B"));
	AIControllerClass = AAIController::StaticClass();
	PatrolSpeed = ChaseSpeed = 360.f;
	CorpseLifetime = 0;
	HealthComponent->MaxHealth = 2500.f;
	ExperienceReward = GoldReward = 0;
	GetCapsuleComponent()->InitCapsuleSize(95.f, 155.f);
	GetMesh()->SetRelativeLocation(FVector(0,0,-155));
	GetMesh()->SetRelativeRotation(FRotator(0,-90,0));
	GetMesh()->SetRelativeScale3D(FVector(2.3f));
	GetCharacterMovement()->bOrientRotationToMovement = false;
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Model(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Meshes/Buff_White"));
	GetMesh()->SetSkeletalMesh(Model.Object);
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Idle(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Idle_A"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Run(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Run_Forward"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Slam(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Attack_01_A"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Shock(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Attack_02_A"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Sweep(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Attack_04_A"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Brace(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Attack_05_A"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Sprint(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Sprint_Forward"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Left(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Jog_Left_A"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Right(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Jog_Right_A"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Back(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Jog_Bwd_A"));
	StepLeft = Left.Object; StepRight = Right.Object; StepBack = Back.Object;
	SweepAnimation = Sweep.Object; BraceAnimation = Brace.Object; SprintAnimation = Sprint.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Death(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Death_Fwd_01_A"));
	LocomotionAnimation = Idle.Object; MoveAnimation = Run.Object;
	AttackAnimation = Slam.Object; ShockAnimation = Shock.Object; DeathAnimation = Death.Object;
	bUseSingleNodeLocomotion = true;
	static ConstructorHelpers::FObjectFinder<UParticleSystem> FX(TEXT("/Game/ParagonMinions/FX/Particles/Minions/Shared/P_Minion_Melee_Impact"));
	ImpactFX = FX.Object;
	Telegraph = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("GroundWarning"));
	Telegraph->SetupAttachment(RootComponent);
	// Ground warnings remain in world space while the boss leaps or turns.
	Telegraph->SetAbsolute(true,true,true);
	Telegraph->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Telegraph->SetCanEverAffectNavigation(false);
	Telegraph->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
	Telegraph->SetStaticMesh(Plane.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Warning(TEXT("/Game/RPG/Boss/M_GuardianWarning"));
	Telegraph->SetMaterial(0, Warning.Object);
}
void ARuinsGuardian::BeginPlay()
{
	Super::BeginPlay();
	HealthComponent->SetInvulnerable(true);
	TelegraphMaterial = Telegraph->CreateDynamicMaterialInstance(0);
	GetMesh()->SetAnimInstanceClass(UTPSLayeredAnimInstance::StaticClass());
	Motion = CastChecked<UTPSLayeredAnimInstance>(GetMesh()->GetAnimInstance());
	Motion->PlaySequence(LocomotionAnimation, true);
	ImpactSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/RPG/Boss/S_GuardianImpact.S_GuardianImpact"));
	HealthComponent->OnDamaged.AddDynamic(this,&ARuinsGuardian::OnBossDamaged);
}
void ARuinsGuardian::EndPlay(const EEndPlayReason::Type Reason)
{
	for (auto Effect : LiveEffects) if (Effect.IsValid()) Effect->DestroyComponent();
	for (auto Sound : LiveSounds) if (UAudioComponent* Audio=Sound.Get()) { Audio->Stop(); Audio->DestroyComponent(); }
	Super::EndPlay(Reason);
}
bool ARuinsGuardian::IsEnraged() const { return HealthComponent->GetHealthPercent() <= .5f; }
void ARuinsGuardian::TurnToward(const FVector& Direction, float DeltaTime, float TurnRate)
{
	if (Direction.IsNearlyZero()) return;
	const float Rate=TurnRate>0.f ? TurnRate : (IsEnraged() ? 220.f : 180.f);
	const float Yaw=FMath::FixedTurn(GetActorRotation().Yaw,Direction.Rotation().Yaw,Rate*DeltaTime);
	SetActorRotation(FRotator(0,Yaw,0));
}
void ARuinsGuardian::Activate(ATPSCharacter* Player)
{
	if (Phase != EGuardianPhase::Dormant || !Player || Player->IsDead()) return;
	Target = Player;
	HealthComponent->SetInvulnerable(false);
	BeginObservation();
}
void ARuinsGuardian::AbortEncounter()
{
	if (Target.IsValid()) Target->Parry->Reset();
	Stagger->Reset();
	RecoilTime=0;
	ResetLeap(true);
	LeapCooldown=0.f;
	bComboActive=false;
	ComboStrike=0;
	Target.Reset();
	for (auto Effect : LiveEffects) if (Effect.IsValid()) Effect->DestroyComponent();
	LiveEffects.Reset();
	for (auto Sound : LiveSounds) if (UAudioComponent* Audio=Sound.Get()) { Audio->Stop(); Audio->DestroyComponent(); }
	LiveSounds.Reset();
	Telegraph->ClearInstances();
	GetCharacterMovement()->StopMovementImmediately();
	if (!HealthComponent->IsDead())
	{
		Phase = EGuardianPhase::Dormant;
		HealthComponent->SetInvulnerable(true);
		Motion->PlaySequence(LocomotionAnimation, true, 1.f, false);
	}
}
void ARuinsGuardian::GrantDeathRewards(AController* InstigatedBy)
{
	if (!HasAuthority() || !HealthComponent->IsDead() || Phase==EGuardianPhase::Dead) return;
	ResetLeap(true);
	Phase = EGuardianPhase::Dead;
	Stagger->Reset();
	bComboActive=false;
	Telegraph->ClearInstances();
	AController* Credit = InstigatedBy ? InstigatedBy : (Target.IsValid() ? Target->GetController() : nullptr);
	if (ARPGPlayerState* PS = Credit ? Credit->GetPlayerState<ARPGPlayerState>() : nullptr)
		{
  bFirstReward = PS->Progression->GrantGuardianLoot();
 }
}
void ARuinsGuardian::BeginAttack(EGuardianAttack NextAttack)
{
	bComboActive=NextAttack==EGuardianAttack::Slam;
	Attack = NextAttack;
	Phase = EGuardianPhase::Windup;
	bAttackEnraged=IsEnraged();
	AttackRangeScale=bAttackEnraged ? 1.2f : 1.f;
	AttackChargeSpeed=bAttackEnraged ? 1650.f : 1350.f;
	WarningDuration = (Attack == EGuardianAttack::Charge ? 1.f : 1.2f) * (bAttackEnraged ? .8f : 1.f);
	PhaseTime = WarningDuration;
	AttackOrigin = GetActorLocation();
	AttackDirection = GetActorForwardVector().GetSafeNormal2D();
	bHitThisAttack = false;
	++PatternCount;
	GetCharacterMovement()->StopMovementImmediately();
	ConsumeMovementInputVector();
	if (Attack == EGuardianAttack::Charge) ChargeReach = MeasureChargePath();
	if (Attack==EGuardianAttack::LeapSlam)
	{
		WarningDuration=PhaseTime=.8f;
		LeapCooldown=14.f;
		LeapMeshLocation=GetMesh()->GetRelativeLocation();
		bLeapLanded = false;
	}
	if (bComboActive)
	{
		ComboVariant=ComboSequenceCount++%2;
		ComboStrike=0;
		BeginComboStrike();
		return;
	}
	UpdateMotion();
	UpdateTelegraph();
}
void ARuinsGuardian::FinishAttack()
{
	bComboActive=false;
	Telegraph->ClearInstances();
	GetCharacterMovement()->StopMovementImmediately();
	Phase = EGuardianPhase::Recovery;
	RecoveryDuration = Attack==EGuardianAttack::LeapSlam ? 1.5f : GetRecoveryDuration();
	PhaseTime = RecoveryDuration;
}

FVector ARuinsGuardian::LeapPosition(float Alpha) const
{
	return FMath::Lerp(LeapStart,LeapLanding,Alpha)+FVector(0,0,2000.f*Alpha*(1.f-Alpha));
}

bool ARuinsGuardian::FindLanding(FVector& OutLanding) const
{
	if (!Target.IsValid()) return false;
	const FVector Desired=Target->GetActorLocation();
	// The arena is centred at the origin. Leave room for the capsule at its perimeter.
	if (Desired.Size2D()>1700.f || FVector::Dist2D(GetActorLocation(),Desired)>1800.f) return false;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(GuardianLeap),false,this);
	Query.AddIgnoredActor(Target.Get());
	FHitResult Ground;
	if (!GetWorld()->LineTraceSingleByChannel(Ground,Desired+FVector(0,0,200),Desired-FVector(0,0,600),ECC_WorldStatic,Query)
		|| Ground.ImpactNormal.Z<.7f) return false;
	OutLanding=Ground.ImpactPoint+FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.f);
	return FMath::Abs(OutLanding.Z-GetActorLocation().Z)<=150.f;
}

bool ARuinsGuardian::StartLeap()
{
	GetMesh()->SetRelativeLocation(LeapMeshLocation);
	if (!FindLanding(LeapLanding)) return false;
	LeapStart=GetActorLocation();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(GuardianLeapArc),false,this);
	Query.AddIgnoredActor(Target.Get());
	const FCollisionShape Capsule=GetCapsuleComponent()->GetCollisionShape();
	FVector Previous=LeapStart;
	for (int32 Step=1;Step<=24;++Step)
	{
		const FVector Next=LeapPosition(Step/24.f);
		FHitResult Block;
		if (GetWorld()->SweepSingleByChannel(Block,Previous,Next,FQuat::Identity,ECC_Pawn,Capsule,Query)) return false;
		Previous=Next;
	}
	LeapPreviousMovementMode=GetCharacterMovement()->MovementMode;
	LeapPreviousCustomMode=GetCharacterMovement()->CustomMovementMode;
	GetCharacterMovement()->DisableMovement();
	bLeapIgnoredTarget=!GetCapsuleComponent()->GetMoveIgnoreActors().Contains(Target.Get());
	if (bLeapIgnoredTarget) GetCapsuleComponent()->IgnoreActorWhenMoving(Target.Get(),true);
	bLeapInFlight=true;
	AttackOrigin=LeapLanding;
	Phase=EGuardianPhase::Leap;
	PhaseTime=.7f;
	return true;
}

void ARuinsGuardian::ResetLeap(bool ReturnToStart)
{
	if (bLeapInFlight)
	{
		if (ReturnToStart) SetActorLocation(LeapStart,false,nullptr,ETeleportType::TeleportPhysics);
		if (bLeapIgnoredTarget && Target.IsValid()) GetCapsuleComponent()->IgnoreActorWhenMoving(Target.Get(),false);
		GetCharacterMovement()->SetMovementMode(static_cast<EMovementMode>(LeapPreviousMovementMode),LeapPreviousCustomMode);
		GetCharacterMovement()->StopMovementImmediately();
	}
	if (Attack==EGuardianAttack::LeapSlam) GetMesh()->SetRelativeLocation(LeapMeshLocation);
	bLeapInFlight=false;
	bLeapIgnoredTarget=false;
}

void ARuinsGuardian::TickLeap(float DeltaTime)
{
	while (DeltaTime>0.f && (Phase==EGuardianPhase::Windup || Phase==EGuardianPhase::Leap))
	{
		const float Step=FMath::Min(DeltaTime,FMath::Max(0.f,PhaseTime));
		PhaseTime-=Step;
		DeltaTime-=Step;
		if (Phase==EGuardianPhase::Windup)
		{
			TurnToward(Target->GetActorLocation()-GetActorLocation(),Step,90.f);
			if (PhaseTime>KINDA_SMALL_NUMBER) return;
			if (!StartLeap()) { FinishAttack(); return; }
		}
		else
		{
			FHitResult Block;
			SetActorLocation(LeapPosition(FMath::Clamp(1.f-PhaseTime/.7f,0.f,1.f)),true,&Block);
			// A new obstacle during flight cancels the strike, rather than hitting through it.
			if (Block.bBlockingHit) { ResetLeap(true); FinishAttack(); return; }
			if (PhaseTime>KINDA_SMALL_NUMBER) return;
			ResetLeap(false);
			TryHit(AttackOrigin,AttackOrigin);
			if (!Target.IsValid() || Target->IsDead()) { AbortEncounter(); return; }
			Impact(LeapLanding-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
			bLeapLanded = true;
			FinishAttack();
			PhaseTime=FMath::Max(0.f,PhaseTime-DeltaTime);
		}
	}
}

void ARuinsGuardian::BeginObservation()
{
	Phase=EGuardianPhase::Approach;
	PhaseTime=IsEnraged() ? 1.4f : 1.8f;
	ObservationElapsed=0;
	OrbitDirection=PatternCount%2==0 ? 1.f : -1.f;
	Motion->PlaySequence(LocomotionAnimation, true, 1.f, false);
}

void ARuinsGuardian::ObservePlayer(float DeltaTime)
{
	ObservationElapsed+=DeltaTime;
	const FVector ToPlayer=Target->GetActorLocation()-GetActorLocation();
	TurnToward(ToPlayer,DeltaTime);
	// Watch briefly, then circle while correcting distance. Getting close does not skip this phase.
	FVector Direction=FVector::ZeroVector;
	if (ObservationElapsed>.35f && PhaseTime>.12f)
	{
		const FVector Forward=ToPlayer.GetSafeNormal2D();
		const FVector Side(-Forward.Y,Forward.X,0);
		const float Radial=FMath::Clamp((ToPlayer.Size2D()-480.f)/400.f,-.8f,1.f);
		Direction=Forward*Radial+Side*OrbitDirection*.7f;
		if (GetActorLocation().Size2D()>1550.f) Direction-=GetActorLocation().GetSafeNormal2D()*1.4f;
		FHitResult Wall;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(GuardianObserve),false,this);
		Query.AddIgnoredActor(Target.Get());
		if (GetWorld()->SweepSingleByChannel(Wall,GetActorLocation(),GetActorLocation()+Direction.GetSafeNormal()*200.f,
			FQuat::Identity,ECC_WorldStatic,FCollisionShape::MakeSphere(95.f),Query))
		{
			OrbitDirection=-OrbitDirection;
			Direction=(Direction-Wall.Normal*FVector::DotProduct(Direction,Wall.Normal)).GetSafeNormal2D();
		}
		const float Ease = FMath::SmoothStep(.35f, .58f, ObservationElapsed) * FMath::SmoothStep(.12f, .4f, PhaseTime);
		AddMovementInput(Direction.GetSafeNormal2D(), .65f * Ease);
	}
	UpdateFootwork();
}

EGuardianAttack ARuinsGuardian::SelectAttack(float Distance) const
{
	if (Distance>=650.f && Distance<=1800.f && LeapCooldown<=0.f && PatternCount%2==1) return EGuardianAttack::LeapSlam;
	if (IsEnraged() && PatternCount%3==2 && Distance<900.f) return EGuardianAttack::Shockwave;
	// Alternate pressure even at close range; never repeatedly choose slam just because the player is near.
	if (Distance>650.f || Attack==EGuardianAttack::Slam) return EGuardianAttack::Charge;
	return EGuardianAttack::Slam;
}

float ARuinsGuardian::ComboInterval() const
{
	static constexpr float Intervals[2][3]={{1.f,1.2f,.4f},{1.f,.7f,.4f}};
	return Intervals[ComboVariant][ComboStrike];
}

static float GuardianLinkTime(int32 NextStrike)
{
	return NextStrike == 1 ? .12f : NextStrike == 2 ? .2f : 0.f;
}

void ARuinsGuardian::BeginComboStrike()
{
	WarningDuration = ComboInterval() - GuardianLinkTime(ComboStrike);
	Phase=EGuardianPhase::Windup;
	PhaseTime=WarningDuration;
	AttackOrigin=GetActorLocation();
	AttackDirection=GetActorForwardVector().GetSafeNormal2D();
	bHitThisAttack=false;
	UpdateMotion();
	UpdateTelegraph();
}

void ARuinsGuardian::TickCombo(float DeltaTime)
{
	// Consume boundary remainders so low frame rates cannot stretch or skip the authored rhythm.
	while (DeltaTime>0.f && bComboActive)
	{
		const float Step=FMath::Min(DeltaTime,FMath::Max(0.f,PhaseTime));
		if (Phase==EGuardianPhase::Windup)
		{
			const float TrackingTime=FMath::Min(Step,FMath::Max(0.f,PhaseTime-LockTime()));
			if (TrackingTime>KINDA_SMALL_NUMBER)
			{
				TurnToward(Target->GetActorLocation()-AttackOrigin,TrackingTime,55.f);
				AttackDirection=GetActorForwardVector().GetSafeNormal2D();
			}
		}
		PhaseTime-=Step;
		DeltaTime-=Step;
		if (PhaseTime>KINDA_SMALL_NUMBER) break;
		if (Phase==EGuardianPhase::ComboLink) { BeginComboStrike(); continue; }
		TryHit(AttackOrigin,AttackOrigin);
		if (Phase>=EGuardianPhase::Parried) return;
		// Damage may synchronously abort the encounter if this strike kills the player.
		if (!bComboActive || !Target.IsValid() || Target->IsDead()) { AbortEncounter(); return; }
		Impact(AttackOrigin+AttackDirection*200.f-FVector(0,0,140));
		++ComboStrike;
		if (ComboStrike==3) { FinishAttack(); return; }
		// Keep the previous follow-through, but show the next strike immediately.
		Phase=EGuardianPhase::ComboLink;
		PhaseTime=GuardianLinkTime(ComboStrike);
		AttackOrigin = GetActorLocation();
		AttackDirection = GetActorForwardVector().GetSafeNormal2D();
	}
}

bool ARuinsGuardian::IsInsideComboShape(const FVector2D& Point, float Padding) const
{
	if (ComboStrike==1 || ComboStrike==2)
	{
		const FVector2D Size = AttackDimensions();
		const FVector2D Closest(FMath::Clamp(Point.X,0.,Size.X),FMath::Clamp(Point.Y,-Size.Y,Size.Y));
		return FVector2D::DistSquared(Point,Closest)<=FMath::Square(Padding)+KINDA_SMALL_NUMBER;
	}
	return Point.SizeSquared()<=FMath::Square(AttackDimensions().X+Padding) && Point.GetSafeNormal().X>=.5f;
}
void ARuinsGuardian::Impact(const FVector& Position)
{
	LiveEffects.RemoveAll([](const auto& Effect){ return !Effect.IsValid(); });
	if (ImpactFX) LiveEffects.Add(UGameplayStatics::SpawnEmitterAtLocation(GetWorld(),ImpactFX,Position,FRotator::ZeroRotator,FVector(2.f)));
	LiveSounds.RemoveAll([](const auto& Sound){ return !Sound.IsValid(); });
	if (ImpactSound) LiveSounds.Add(UGameplayStatics::SpawnSoundAtLocation(this,ImpactSound,Position,FRotator::ZeroRotator,.65f));
}
void ARuinsGuardian::OnBossDamaged(UHealthComponent*, float, AController*, AActor*)
{
	Impact(GetActorLocation());
}
void ARuinsGuardian::TryHit(const FVector& From, const FVector& To)
{
	if (bHitThisAttack || !Target.IsValid() || Target->IsDead()) return;
	const FVector P = Target->GetActorLocation();
	const FVector Offset = P - From;
	const float Radius = Target->GetCapsuleComponent()->GetScaledCapsuleRadius();
	bool Hit = false;
	if (Attack == EGuardianAttack::Charge)
	{
		const FVector Nearest = FMath::ClosestPointOnSegment(P,From,To);
		Hit = FVector::DistSquared2D(Nearest,P) <= FMath::Square(AttackDimensions().Y+Radius);
	}
	else if (Attack == EGuardianAttack::Shockwave || Attack == EGuardianAttack::LeapSlam)
		Hit = Offset.SizeSquared2D() <= FMath::Square(AttackDimensions().X+Radius);
	else
	{
		const FVector Side(-AttackDirection.Y,AttackDirection.X,0);
		Hit=IsInsideComboShape(FVector2D(FVector::DotProduct(Offset,AttackDirection),FVector::DotProduct(Offset,Side)),Radius);
	}
	if (!Hit || FMath::Abs(Offset.Z)>250.f) return;
	FHitResult Block;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(GuardianDamage),false,this);
	Query.AddIgnoredActor(Target.Get());
	if (GetWorld()->LineTraceSingleByChannel(Block,From,P,ECC_Visibility,Query)) return;
	// Consume even when an invulnerability frame rejects the hit: no late hit during the same charge.
	bHitThisAttack = true;
	if (TryDeflect()) return;
	const float Damage = Attack == EGuardianAttack::Slam ? 25.f : Attack == EGuardianAttack::Charge ? 30.f : 35.f;
	if (Target->GetHealthComponent()->TakeDamage(Damage,GetController(),this)>0) Impact(P);
}
float ARuinsGuardian::LockTime() const
{
	if (Attack == EGuardianAttack::Slam) return ComboStrike == 1 ? .3f : .25f;
	return Attack == EGuardianAttack::Charge ? WarningDuration * .45f : 0.f;
}

bool ARuinsGuardian::IsAimLocked() const
{
	if (Phase == EGuardianPhase::Leap || Phase == EGuardianPhase::Charge) return true;
	if (Phase == EGuardianPhase::ComboLink) return ComboStrike == 2;
	if (Phase != EGuardianPhase::Windup) return false;
	return Attack == EGuardianAttack::Shockwave || PhaseTime <= LockTime() + KINDA_SMALL_NUMBER;
}

float ARuinsGuardian::GetWarningProgress() const
{
	if (Phase == EGuardianPhase::Charge) return 1.f;
	if (Phase != EGuardianPhase::Windup && Phase != EGuardianPhase::ComboLink && Phase != EGuardianPhase::Leap) return 0.f;
	float Remaining = PhaseTime;
	float Duration = WarningDuration;
	if (Attack == EGuardianAttack::LeapSlam)
	{
		Duration += .7f;
		if (Phase == EGuardianPhase::Windup) Remaining += .7f;
	}
	else if (bComboActive)
	{
		Duration = ComboInterval();
		if (Phase == EGuardianPhase::ComboLink) Remaining += Duration - GuardianLinkTime(ComboStrike);
	}
	return FMath::Clamp(1.f - Remaining / Duration, 0.f, 1.f);
}

FVector2D ARuinsGuardian::AttackDimensions() const
{
	// Forward reach and half-width, shared by the ground material and damage queries.
	if (Attack == EGuardianAttack::Charge) return FVector2D(ChargeReach, 110.f * AttackRangeScale);
	if (Attack == EGuardianAttack::Shockwave) return FVector2D(500,500) * AttackRangeScale;
	if (Attack == EGuardianAttack::LeapSlam) return FVector2D(300,300) * AttackRangeScale;
	if (ComboStrike == 1) return FVector2D(320,420) * AttackRangeScale;
	if (ComboStrike == 2) return FVector2D(700,90) * AttackRangeScale;
	return FVector2D(380,380) * AttackRangeScale;
}

float ARuinsGuardian::MeasureChargePath() const
{
	// A close charge should end within counterattack distance, not across the arena.
	const float Distance = FVector::Dist2D(AttackOrigin, Target->GetActorLocation());
	const float Reach = FMath::Clamp(Distance + 280.f * AttackRangeScale, 500.f * AttackRangeScale, 1200.f * AttackRangeScale);
	FHitResult Wall;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(GuardianLane),false,this);
	Query.AddIgnoredActor(Target.Get());
	// A horizontal sweep tangent to the floor can report a zero-distance block.
	// Keep the lateral radius, but leave a small clearance at the feet for this preview only.
	const UCapsuleComponent* Body = GetCapsuleComponent();
	const FCollisionShape Preview = FCollisionShape::MakeCapsule(
		Body->GetScaledCapsuleRadius(), Body->GetScaledCapsuleHalfHeight() - 4.f);
	if (GetWorld()->SweepSingleByChannel(Wall, AttackOrigin, AttackOrigin + AttackDirection * Reach,
		FQuat::Identity, ECC_Pawn, Preview, Query))
		return Wall.Distance;
	return Reach;
}

void ARuinsGuardian::UpdateTelegraph()
{
	if (Phase != EGuardianPhase::Windup && Phase != EGuardianPhase::ComboLink &&
		Phase != EGuardianPhase::Leap && Phase != EGuardianPhase::Charge) return;

	FVector Center = AttackOrigin;
	if (Attack == EGuardianAttack::LeapSlam && Phase == EGuardianPhase::Windup && !FindLanding(Center))
	{
		Telegraph->ClearInstances();
		return;
	}

	const FVector2D Size = AttackDimensions();
	const bool bLane = Attack == EGuardianAttack::Charge;
	const bool bRect = Attack == EGuardianAttack::Slam && ComboStrike > 0;
	const float Shape = bLane ? 3.f : bRect ? 2.f : Attack == EGuardianAttack::Slam ? 1.f : 0.f;
	Center.Z -= GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 5.f;
	const FVector Pivot = Center + AttackDirection * ((bLane || bRect) ? Size.X * .5 : 0.);
	const double Length = bLane ? Size.X + 2. * Size.Y : bRect ? Size.X : Size.X * 2.;
	const FTransform Plane(AttackDirection.Rotation(), Pivot, FVector(Length / 100., Size.Y / 50., 1.));
	if (!Telegraph->GetInstanceCount()) Telegraph->AddInstance(Plane, true);
	else
	{
		FTransform Previous;
		Telegraph->GetInstanceTransform(0, Previous, true);
		if (!Previous.Equals(Plane, .0001f)) Telegraph->UpdateInstanceTransform(0, Plane, true, true, true);
	}

	const float Travel = Phase == EGuardianPhase::Charge ? 1.f - ChargeRemaining / FMath::Max(ChargeReach,1.f) : 0.f;
	TelegraphMaterial->SetVectorParameterValue(TEXT("Origin"), FLinearColor(Center.X, Center.Y, Center.Z));
	TelegraphMaterial->SetVectorParameterValue(TEXT("Facing"), FLinearColor(AttackDirection.X, AttackDirection.Y, 0));
	TelegraphMaterial->SetVectorParameterValue(TEXT("Dimensions"), FLinearColor(Size.X, Size.Y, Shape));
	TelegraphMaterial->SetVectorParameterValue(TEXT("Timing"), FLinearColor(GetWarningProgress(), IsAimLocked() ? 1.f : 0.f, Travel));
}

void ARuinsGuardian::UpdateFootwork()
{
	const FVector Local = GetActorQuat().UnrotateVector(GetVelocity());
	const float Speed = Local.Size2D();
	if (Speed < 20.f)
	{
		Motion->PlaySequence(LocomotionAnimation, true, 1.f, false);
		return;
	}
	UAnimSequenceBase* Step = Local.X < 0 ? StepBack.Get() : MoveAnimation.Get();
	if (FMath::Abs(Local.Y) > FMath::Abs(Local.X))
		Step = Local.Y > 0 ? StepRight.Get() : StepLeft.Get();
	Motion->PlaySequence(Step, true, FMath::Clamp(Speed / 450.f, .35f, 1.15f), false, .16f);
}

void ARuinsGuardian::UpdateMotion()
{
	if (Phase>=EGuardianPhase::Parried) { DuelMotion(); return; }
	if (Phase == EGuardianPhase::Charge)
	{
		Motion->PlaySequence(SprintAnimation, true, AttackChargeSpeed * GetSlowMultiplier() / 1100.f, false, .08f);
		return;
	}
	if (Phase == EGuardianPhase::Approach || Phase == EGuardianPhase::Dormant || Phase == EGuardianPhase::Dead) return;
	if (Phase == EGuardianPhase::Recovery && (Attack == EGuardianAttack::Charge ||
		(Attack == EGuardianAttack::LeapSlam && !bLeapLanded)))
	{
		Motion->PlaySequence(LocomotionAnimation, true, 1.f, false, .2f);
		return;
	}

	// Contact fractions measured from the hand trajectories in Buff_White clips 01, 04 and 02.
	const bool bLink = Phase == EGuardianPhase::ComboLink;
	const int32 Strike = ComboStrike - (bLink ? 1 : 0);
	UAnimSequenceBase* Clip = ShockAnimation;
	float Contact = .22f;
	if (Attack == EGuardianAttack::Slam && Strike == 0) { Clip = AttackAnimation; Contact = .19f; }
	if (Attack == EGuardianAttack::Slam && Strike == 1) { Clip = SweepAnimation; Contact = .18f; }

	float Fraction = Contact;
	if (bLink)
	{
		Fraction += .13f * (1.f - PhaseTime / GuardianLinkTime(ComboStrike));
	}
	else if (Phase == EGuardianPhase::Recovery)
	{
		Fraction = FMath::Lerp(Contact, 1.f, 1.f - PhaseTime / RecoveryDuration);
	}
	else if (Phase == EGuardianPhase::Leap)
	{
		const float Flight = 1.f - PhaseTime / .7f;
		Fraction = FMath::Lerp(.07f, Contact, Flight * Flight);
	}
	else
	{
		const float T = FMath::Clamp(1.f - PhaseTime / WarningDuration, 0.f, 1.f);
		if (Attack == EGuardianAttack::Charge)
		{
			Clip = BraceAnimation;
			Fraction = .11f * T;
		}
		else if (Attack == EGuardianAttack::LeapSlam)
		{
			Fraction = .07f * T;
			// Release the crouch before takeoff so the mesh never snaps back up at the boundary.
			const float Crouch = FMath::SmoothStep(0.f,.72f,T) * (1.f - FMath::SmoothStep(.78f,1.f,T));
			GetMesh()->SetRelativeLocation(LeapMeshLocation - FVector(0,0,18.f*Crouch));
		}
		else Fraction = Contact * (.35f * T + .65f * T * T * T);
	}
	Motion->SampleSequence(Clip, Fraction, Attack == EGuardianAttack::Slam && Strike == 2 ? .085f : .14f);
}

void ARuinsGuardian::Tick(float Dt)
{
	// The boss owns its movement/animation state; ordinary enemy leash and BT are deliberately excluded.
	ACharacter::Tick(Dt);
	PatrolSpeed=ChaseSpeed=IsEnraged() ? 420.f : 360.f;
	UpdateCrowdControl();
	if (HealthComponent->IsDead() || Phase==EGuardianPhase::Dormant) return;
	if (!Target.IsValid() || Target->IsDead()) { AbortEncounter(); return; }
	LeapCooldown=FMath::Max(0.f,LeapCooldown-Dt);
	Stagger->Update(Dt);
	if (Phase>=EGuardianPhase::Parried) TickDuel(Dt);
	else TickPattern(Dt);
	if (Stagger->IsFull() && !Stagger->IsBroken() && !bLeapInFlight && Fighting(Target.Get())) BeginStagger();
	UpdateMotion();
	UpdateTelegraph();
}

void ARuinsGuardian::TickPattern(float Dt)
{
	// A brief freeze can delay preparation but never suspends a committed airborne arc.
	if (Attack==EGuardianAttack::LeapSlam && (Phase==EGuardianPhase::Leap || (Phase==EGuardianPhase::Windup && !IsFrozen())))
	{ TickLeap(Dt); return; }
	if (IsFrozen()) return;
	if (bComboActive) { TickCombo(Dt); return; }
	PhaseTime -= Dt;
	if (Phase==EGuardianPhase::Approach)
	{
		const FVector Delta = Target->GetActorLocation()-GetActorLocation();
		ObservePlayer(Dt);
		if (PhaseTime<=0)
		{
			// Finish turning before beginning the warning; never snap to a player behind the boss.
			if (FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw,Delta.Rotation().Yaw))>25.f) return;
			BeginAttack(SelectAttack(Delta.Size2D()));
		}
	}
	else if (Phase==EGuardianPhase::Windup)
	{
		// Only consume the part of a long frame before the direction lock.
		const float Tracking = FMath::Clamp(PhaseTime + Dt - LockTime(), 0.f, Dt);
		if (Attack == EGuardianAttack::Charge && Tracking > KINDA_SMALL_NUMBER)
		{
			TurnToward(Target->GetActorLocation()-AttackOrigin, Tracking);
			AttackDirection = GetActorForwardVector().GetSafeNormal2D();
			ChargeReach = MeasureChargePath();
		}
		if (PhaseTime<=KINDA_SMALL_NUMBER)
		{
			if (Attack==EGuardianAttack::Charge)
			{
				ChargeRemaining = ChargeReach;
				Phase = EGuardianPhase::Charge;
			}
			else
			{
				TryHit(AttackOrigin,AttackOrigin);
				if (!Target.IsValid() || Target->IsDead()) { AbortEncounter(); return; }
				Impact(AttackOrigin - FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
				FinishAttack();
			}
		}
	}
	else if (Phase==EGuardianPhase::Charge)
	{
		const FVector From=GetActorLocation();
		const float Step=FMath::Min(ChargeRemaining,AttackChargeSpeed*GetSlowMultiplier()*Dt);
		FHitResult Block;
		AddActorWorldOffset(AttackDirection*Step,true,&Block);
		TryHit(From,GetActorLocation());
		if (Phase>=EGuardianPhase::Parried) return;
		if (!Target.IsValid() || Target->IsDead()) { AbortEncounter(); return; }
		ChargeRemaining-=FVector::Dist2D(From,GetActorLocation());
		if (Block.bBlockingHit || ChargeRemaining<=1.f) { Impact(GetActorLocation()); FinishAttack(); }
	}

	else if (Phase==EGuardianPhase::Recovery)
	{
		const float TurnTime = FMath::Clamp(RecoveryDuration - .18f - PhaseTime, 0.f, Dt);
		TurnToward(Target->GetActorLocation()-GetActorLocation(),TurnTime);
		if (PhaseTime<=0)
		{
			BeginObservation();
		}
	}
}
FString ARuinsGuardian::GetPatternText() const
{
	if (Phase==EGuardianPhase::Dormant) return TEXT("권장 Lv.5–6 · 안쪽 원으로 들어가면 전투 시작");
	if (Phase==EGuardianPhase::Dead) return TEXT("수호자 처치 · 입구의 귀환 지점 [F]");
	if (Phase==EGuardianPhase::Parried) return TEXT("패링 성공");
	if (Phase==EGuardianPhase::StaggerRecover) return TEXT("수호자 기상");
	if (Stagger->IsBroken()) return FString::Printf(TEXT("무력화  %.1f초"),Stagger->GetRemaining());
	if (Phase==EGuardianPhase::Recovery) return TEXT("공격 기회!");
	if (Attack==EGuardianAttack::LeapSlam && Phase==EGuardianPhase::Windup) return TEXT("도약 강타 · 착지 위치 추적 중");
	if (Phase==EGuardianPhase::Leap) return TEXT("도약 강타 · 착지 원 밖으로 이동 / 회피");
	if (bComboActive)
	{
		const TCHAR* Shape=ComboStrike==0 ? TEXT("내려치기 · 측면으로") : ComboStrike==1 ? TEXT("횡베기 · 뒤로 파고들기") : TEXT("전방 강타 · 옆으로 회피");
		return FString::Printf(TEXT("%d/3 %s"),FMath::Min(ComboStrike+1,3),Shape);
	}
	if (Phase==EGuardianPhase::Windup || Phase==EGuardianPhase::Charge)
		return Attack==EGuardianAttack::Slam ? TEXT("내려치기 · 옆으로 회피") : Attack==EGuardianAttack::Charge ? TEXT("돌진 · 경로에서 벗어나기") : TEXT("충격파 · 원 밖으로 이동 / 회피");
	return IsEnraged() ? TEXT("분노 · 움직임을 살피고 있다") : TEXT("움직임을 살피고 있다");
}

bool ARuinsGuardian::CanParry() const
{
	return (Phase==EGuardianPhase::Windup || Phase==EGuardianPhase::ComboLink || Phase==EGuardianPhase::Charge)
		&& (Attack==EGuardianAttack::Slam || Attack==EGuardianAttack::Charge);
}

void ARuinsGuardian::InterruptPattern(EGuardianPhase Next)
{
	if (Attack==EGuardianAttack::LeapSlam && Phase==EGuardianPhase::Windup) ResetLeap(false);
	bComboActive=false;
	bHitThisAttack=true;
	ChargeRemaining=0;
	Phase=Next;
	Telegraph->ClearInstances();
	ClearFreezeForDuel();
	ConsumeMovementInputVector();
	GetCharacterMovement()->StopMovementImmediately();
}

void ARuinsGuardian::DuelMotion()
{
	if (Phase==EGuardianPhase::Parried)
	{
		const float Age=ParryStun-PhaseTime;
		const float Push=FMath::SmoothStep(.06f,.32f,Age);
		const float Back=FMath::SmoothStep(.4f,ParryStun,Age);
		if (RecoilTime>0)
		{
			Motion->SampleSequence(LocomotionAnimation,.1f,.09f);
			Motion->OverlayReaction(Recoil,1.f-RecoilTime/.32f,1.f);
			Motion->SetDuelPose(0,-.8f*RecoilTime/.32f,-.25f);
		}
		else
		{
			if (Attack==EGuardianAttack::Charge)
				Motion->SampleSequence(BraceHit,.07f+.36f*Push+.52f*Back,.06f);
			else
			{
				// Keep the actual contact pose for the first 60 ms, then release the arm.
				const float Contact=ComboStrike==0 ? .19f : ComboStrike==1 ? .18f : .22f;
				auto* Strike=ComboStrike==0 ? AttackAnimation.Get() : ComboStrike==1 ? SweepAnimation.Get() : ShockAnimation.Get();
				Motion->SampleSequence(Strike,Contact+.18f*Push+(.82f-Contact)*Back,.04f);
				Motion->OverlayReaction(Recoil,.36f*Push+.64f*Back,1.f-Back);
			}
			Motion->SetDuelPose(0,(ComboStrike==1 ? -.85f : .85f)*(Push-Back),-.6f*(Push-Back));
		}
	}
	else if (Phase==EGuardianPhase::StaggerEnter)
	{
		const float T=FMath::Clamp(1.f-PhaseTime/.48f,0.f,1.f);
		Motion->SampleSequence(Collapse,T,.09f);
		Motion->SetDuelPose(0,-.4f*FMath::Sin(PI*T),T);
	}
	else if (Phase==EGuardianPhase::Staggered)
	{
		const float Age=Stagger->Duration-Stagger->GetRemaining();
		Motion->SampleSequence(Kneel,FMath::Fmod(Age,1.5f)/1.5f,.13f);
		Motion->SetDuelPose(0,.08f*FMath::Sin(Age*3),.92f+.08f*FMath::Cos(Age*4));
	}
	else if (Phase==EGuardianPhase::StaggerRecover)
	{
		const float T=FMath::Clamp(1.f-PhaseTime/.68f,0.f,1.f);
		Motion->SampleSequence(Rise,T,.15f);
		Motion->SetDuelPose(0,0,1.f-T);
	}
}

void ARuinsGuardian::SampleFinisher(float Time)
{
	if (Phase!=EGuardianPhase::FinisherVictim) return;
	const float Push=FMath::SmoothStep(1.25f,1.7f,Time);
	const float Back=FMath::SmoothStep(1.7f,2.f,Time);
	if (Time<UCombatFinisherComponent::Contact) Motion->SampleSequence(Kneel,.15f+.42f*Time,.15f);
	else
	{
		Motion->SampleSequence(Kneel,.61f+.32f*Push,.04f);
		Motion->OverlayReaction(Recoil,.12f+.58f*Push+.25f*Back,1.f-Back);
	}
	Motion->SetDuelPose(0,-.75f*(Push-Back),1.f-1.55f*Push+1.25f*Back);
}

FString ARuinsGuardian::DisplayTitle() const
{
	return IsEnraged() ? TEXT("폐허의 수호자   ·   분노") : TEXT("폐허의 수호자");
}
