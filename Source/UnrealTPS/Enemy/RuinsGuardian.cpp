#include "RuinsGuardian.h"
#include "AIController.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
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
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Shock(TEXT("/Game/ParagonMinions/Characters/Buff/Buff_White/Animations/Melee_Attack_06_A"));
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
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
	Telegraph->SetStaticMesh(Cube.Object);
}
void ARuinsGuardian::BeginPlay()
{
	Super::BeginPlay();
	HealthComponent->SetInvulnerable(true);
	TelegraphMaterial = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/RPG/Boss/M_Telegraph.M_Telegraph"));
	if (TelegraphMaterial) Telegraph->SetMaterial(0,TelegraphMaterial);
	ImpactSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/RPG/Boss/S_GuardianImpact.S_GuardianImpact"));
	HealthComponent->OnDamaged.AddDynamic(this,&ARuinsGuardian::OnBossDamaged);
}
void ARuinsGuardian::PlayMotion(UAnimSequenceBase* Animation, bool Loop)
{
	if (Animation) GetMesh()->PlayAnimation(Animation,Loop);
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
	PlayMotion(MoveAnimation,true);
}
void ARuinsGuardian::AbortEncounter()
{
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
		PlayMotion(LocomotionAnimation,true);
	}
}
void ARuinsGuardian::ApplyFreeze(float Duration)
{
	if (!HasAuthority() || !FMath::IsFinite(Duration) || Duration <= 0 || Phase == EGuardianPhase::Dormant || HealthComponent->IsDead() || GetWorld()->GetTimeSeconds() < FreezeImmuneUntil) return;
	FreezeImmuneUntil = GetWorld()->GetTimeSeconds() + 5.f;
	Super::ApplyFreeze(FMath::Min(Duration,.3f));
}
void ARuinsGuardian::ApplySlow(float Fraction, float Duration)
{
	Super::ApplySlow(FMath::Clamp(Fraction,0.f,.15f),Duration);
}
void ARuinsGuardian::GrantDeathRewards(AController* InstigatedBy)
{
	if (!HasAuthority() || !HealthComponent->IsDead() || Phase==EGuardianPhase::Dead) return;
	ResetLeap(true);
	Phase = EGuardianPhase::Dead;
	bComboActive=false;
	Telegraph->ClearInstances();
	AController* Credit = InstigatedBy ? InstigatedBy : (Target.IsValid() ? Target->GetController() : nullptr);
	if (ARPGPlayerState* PS = Credit ? Credit->GetPlayerState<ARPGPlayerState>() : nullptr)
		{
  bFirstReward = PS->Progression->GrantGuardianVictory();
  if (FMath::RandHelper(100) < PS->Progression->GetEquipmentData()->CoreDropPercent) PS->Progression->GrantMaterial(ERPGMaterial::Core,1);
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
	WarningDuration = (Attack == EGuardianAttack::Slam ? .8f : Attack == EGuardianAttack::Charge ? 1.f : 1.2f) * (bAttackEnraged ? .8f : 1.f);
	PhaseTime = WarningDuration;
	AttackOrigin = GetActorLocation();
	AttackDirection = GetActorForwardVector().GetSafeNormal2D();
	bHitThisAttack = false;
	++PatternCount;
	GetCharacterMovement()->StopMovementImmediately();
	ConsumeMovementInputVector();
	if (Attack==EGuardianAttack::LeapSlam)
	{
		WarningDuration=PhaseTime=.8f;
		LeapCooldown=14.f;
		LeapMeshLocation=GetMesh()->GetRelativeLocation();
		Telegraph->ClearInstances();
		PlayMotion(ShockAnimation,false);
		if (ShockAnimation && GetMesh()->GetSingleNodeInstance())
			GetMesh()->GetSingleNodeInstance()->SetPlayRate(ShockAnimation->GetPlayLength()*.35f/.8f);
		return;
	}
	if (bComboActive)
	{
		ComboVariant=ComboSequenceCount++%2;
		ComboStrike=0;
		BeginComboStrike();
		return;
	}
	if (Attack==EGuardianAttack::Charge) PlayMotion(LocomotionAnimation,true);
	else
	{
		UAnimSequenceBase* Motion=Attack==EGuardianAttack::Shockwave ? ShockAnimation : AttackAnimation;
		PlayMotion(Motion,false);
		if (Motion && GetMesh()->GetSingleNodeInstance())
			GetMesh()->GetSingleNodeInstance()->SetPlayRate(Motion->GetPlayLength()*.35f/WarningDuration);
	}
	UpdateTelegraph();
}
void ARuinsGuardian::FinishAttack()
{
	bComboActive=false;
	Telegraph->ClearInstances();
	GetCharacterMovement()->StopMovementImmediately();
	Phase = EGuardianPhase::Recovery;
	PhaseTime = Attack==EGuardianAttack::LeapSlam ? 1.5f : GetRecoveryDuration();
}

FVector ARuinsGuardian::LeapPosition(float Alpha) const
{
	return FMath::Lerp(LeapStart,LeapLanding,Alpha)+FVector(0,0,2000.f*Alpha*(1.f-Alpha));
}

bool ARuinsGuardian::StartLeap()
{
	GetMesh()->SetRelativeLocation(LeapMeshLocation);
	if (!Target.IsValid()) return false;
	LeapStart=GetActorLocation();
	const FVector Desired=Target->GetActorLocation();
	// The arena is centred at the origin. Leave room for the capsule at its perimeter.
	if (Desired.Size2D()>1700.f || FVector::Dist2D(LeapStart,Desired)>1800.f) return false;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(GuardianLeap),false,this);
	Query.AddIgnoredActor(Target.Get());
	FHitResult Ground;
	if (!GetWorld()->LineTraceSingleByChannel(Ground,Desired+FVector(0,0,200),Desired-FVector(0,0,600),ECC_WorldStatic,Query)
		|| Ground.ImpactNormal.Z<.7f) return false;
	LeapLanding=Ground.ImpactPoint+FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.f);
	if (FMath::Abs(LeapLanding.Z-LeapStart.Z)>150.f) return false;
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
	if (GetMesh()->GetSingleNodeInstance()) GetMesh()->GetSingleNodeInstance()->SetPlaying(false);
	UpdateTelegraph();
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
			GetMesh()->SetRelativeLocation(LeapMeshLocation-FVector(0,0,35.f*(1.f-PhaseTime/.8f)));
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
			if (ShockAnimation && GetMesh()->GetSingleNodeInstance())
			{
				GetMesh()->GetSingleNodeInstance()->SetPosition(ShockAnimation->GetPlayLength()*.35f,false);
				GetMesh()->GetSingleNodeInstance()->SetPlayRate(ShockAnimation->GetPlayLength()*.65f/1.5f);
				GetMesh()->GetSingleNodeInstance()->SetPlaying(true);
			}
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
	PlayMotion(LocomotionAnimation,true);
}

void ARuinsGuardian::ObservePlayer(float DeltaTime)
{
	ObservationElapsed+=DeltaTime;
	const FVector ToPlayer=Target->GetActorLocation()-GetActorLocation();
	TurnToward(ToPlayer,DeltaTime);
	// Watch briefly, then circle while correcting distance. Getting close does not skip this phase.
	FVector Direction=FVector::ZeroVector;
	if (ObservationElapsed>.35f && PhaseTime>.2f)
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
		AddMovementInput(Direction.GetSafeNormal2D(),.65f);
	}
	else GetCharacterMovement()->StopMovementImmediately();
	UAnimSequenceBase* Motion=Direction.IsNearlyZero() ? LocomotionAnimation : MoveAnimation;
	if (GetMesh()->GetSingleNodeInstance() && GetMesh()->GetSingleNodeInstance()->GetAnimationAsset()!=Motion) PlayMotion(Motion,true);
}

EGuardianAttack ARuinsGuardian::SelectAttack(float Distance) const
{
	if (Distance>=650.f && Distance<=1800.f && LeapCooldown<=0.f && PatternCount%2==1) return EGuardianAttack::LeapSlam;
	if (IsEnraged() && PatternCount%3==2 && Distance<900.f) return EGuardianAttack::Shockwave;
	// Alternate pressure even at close range; never repeatedly choose slam just because the player is near.
	if (Distance>650.f || Attack==EGuardianAttack::Slam) return EGuardianAttack::Charge;
	return EGuardianAttack::Slam;
}

void ARuinsGuardian::BeginComboStrike()
{
	// Second hit is slightly delayed; the long forward finisher follows in 0.4 seconds.
	const float Intervals[2][3]={{1.f,1.2f,.4f},{1.f,.7f,.4f}};
	const float PreviousFollowThrough=ComboStrike==0 ? 0.f : ComboStrike==1 ? .12f : .2f;
	WarningDuration=Intervals[ComboVariant][ComboStrike]-PreviousFollowThrough;
	Phase=EGuardianPhase::Windup;
	PhaseTime=WarningDuration;
	AttackOrigin=GetActorLocation();
	AttackDirection=GetActorForwardVector().GetSafeNormal2D();
	bHitThisAttack=false;
	PlayMotion(AttackAnimation,false);
	if (AttackAnimation && GetMesh()->GetSingleNodeInstance())
		GetMesh()->GetSingleNodeInstance()->SetPlayRate(AttackAnimation->GetPlayLength()*.35f/WarningDuration);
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
			const float LockTime=ComboStrike==1 ? .3f : .25f;
			const float TrackingTime=FMath::Min(Step,FMath::Max(0.f,PhaseTime-LockTime));
			if (TrackingTime>0.f)
			{
				TurnToward(Target->GetActorLocation()-AttackOrigin,TrackingTime,55.f);
				AttackDirection=GetActorForwardVector().GetSafeNormal2D();
				UpdateTelegraph();
			}
		}
		PhaseTime-=Step;
		DeltaTime-=Step;
		if (PhaseTime>KINDA_SMALL_NUMBER) break;
		if (Phase==EGuardianPhase::ComboLink) { BeginComboStrike(); continue; }
		TryHit(AttackOrigin,AttackOrigin);
		// Damage may synchronously abort the encounter if this strike kills the player.
		if (!bComboActive || !Target.IsValid() || Target->IsDead()) { AbortEncounter(); return; }
		Impact(AttackOrigin+AttackDirection*200.f-FVector(0,0,140));
		Telegraph->ClearInstances();
		++ComboStrike;
		const float FollowThrough=ComboStrike==1 ? .12f : ComboStrike==2 ? .2f : .15f;
		if (AttackAnimation && GetMesh()->GetSingleNodeInstance())
		{
			GetMesh()->GetSingleNodeInstance()->SetPosition(AttackAnimation->GetPlayLength()*.35f,false);
			GetMesh()->GetSingleNodeInstance()->SetPlayRate(AttackAnimation->GetPlayLength()*.65f/FollowThrough);
		}
		if (ComboStrike==3) { FinishAttack(); return; }
		Phase=EGuardianPhase::ComboLink;
		PhaseTime=FollowThrough;
	}
}

bool ARuinsGuardian::IsInsideComboShape(const FVector2D& Point, float Padding) const
{
	if (ComboStrike==1 || ComboStrike==2)
	{
		const float Length=(ComboStrike==1 ? 320.f : 700.f)*AttackRangeScale;
		const float HalfWidth=(ComboStrike==1 ? 420.f : 90.f)*AttackRangeScale;
		const FVector2D Closest(FMath::Clamp(Point.X,0.f,Length),FMath::Clamp(Point.Y,-HalfWidth,HalfWidth));
		return FVector2D::DistSquared(Point,Closest)<=FMath::Square(Padding)+KINDA_SMALL_NUMBER;
	}
	return Point.SizeSquared()<=FMath::Square(380.f*AttackRangeScale+Padding) && Point.GetSafeNormal().X>=.5f;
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
		Hit = FVector::DistSquared2D(Nearest,P) <= FMath::Square(110.f*AttackRangeScale+Radius);
	}
	else if (Attack == EGuardianAttack::Shockwave) Hit = Offset.SizeSquared2D() <= FMath::Square(500.f*AttackRangeScale+Radius);
	else if (Attack == EGuardianAttack::LeapSlam) Hit = Offset.SizeSquared2D() <= FMath::Square(300.f*AttackRangeScale+Radius);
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
	const float Damage = Attack == EGuardianAttack::Slam ? 25.f : Attack == EGuardianAttack::Charge ? 30.f : 35.f;
	if (Target->GetHealthComponent()->TakeDamage(Damage,GetController(),this)>0) Impact(P);
}
void ARuinsGuardian::UpdateTelegraph()
{
	Telegraph->ClearInstances();
	const float Yaw = AttackDirection.Rotation().Yaw;
	const FVector Floor(AttackOrigin.X,AttackOrigin.Y,AttackOrigin.Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+4.f);
	auto Tile = [&](float X,float Y,float SX,float SY)
	{
		const FVector Position = Floor + FRotator(0,Yaw,0).RotateVector(FVector(X,Y,0));
		Telegraph->AddInstance(FTransform(FRotator(0,Yaw,0),Position,FVector(SX/100.f,SY/100.f,.025f)),true);
	};
	if (Attack == EGuardianAttack::Charge) Tile(600*AttackRangeScale,0,1200*AttackRangeScale,220*AttackRangeScale);
	else if (Attack==EGuardianAttack::Slam && (ComboStrike==1 || ComboStrike==2))
	{
		const float Length=(ComboStrike==1 ? 320.f : 700.f)*AttackRangeScale;
		const float Width=(ComboStrike==1 ? 840.f : 180.f)*AttackRangeScale;
		Tile(Length*.5f,0,Length,Width);
	}
	else
	{
		const float Range = (Attack == EGuardianAttack::Slam ? 380.f : Attack==EGuardianAttack::LeapSlam ? 300.f : 500.f)*AttackRangeScale;
		for (float X=-Range; X<=Range; X+=45.f)
			for (float Y=-Range; Y<=Range; Y+=45.f)
			{
				const FVector V(X,Y,0);
				if (V.SizeSquared2D()>Range*Range) continue;
				if (Attack==EGuardianAttack::Slam && V.GetSafeNormal2D().X<.5f) continue;
				Tile(X,Y,41,41);
			}
	}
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
		// Lock direction for the final 45% of the visible warning.
		if (PhaseTime>WarningDuration*.45f)
		{
			TurnToward(Target->GetActorLocation()-AttackOrigin,Dt);
			AttackDirection=GetActorForwardVector().GetSafeNormal2D();
			UpdateTelegraph();
		}
		if (PhaseTime<=0)
		{
			if (Attack==EGuardianAttack::Charge)
			{
				Telegraph->ClearInstances();
				Phase=EGuardianPhase::Charge;
				ChargeRemaining=1200.f*AttackRangeScale;
				PlayMotion(MoveAnimation,true);
			}
			else
			{
				UAnimSequenceBase* Motion=Attack==EGuardianAttack::Shockwave ? ShockAnimation : AttackAnimation;
				if (Motion && GetMesh()->GetSingleNodeInstance())
				{
					GetMesh()->GetSingleNodeInstance()->SetPosition(Motion->GetPlayLength()*.35f,false);
					GetMesh()->GetSingleNodeInstance()->SetPlayRate(Motion->GetPlayLength()*.65f/GetRecoveryDuration());
				}
				TryHit(AttackOrigin,AttackOrigin);
				Impact(AttackOrigin+AttackDirection*200.f-FVector(0,0,140));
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
		ChargeRemaining-=FVector::Dist2D(From,GetActorLocation());
		if (Block.bBlockingHit || ChargeRemaining<=1.f) { Impact(GetActorLocation()); FinishAttack(); }
	}

	else if (Phase==EGuardianPhase::Recovery)
	{
		TurnToward(Target->GetActorLocation()-GetActorLocation(),Dt);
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
	if (Phase==EGuardianPhase::Recovery) return TEXT("공격 기회!");
	if (Attack==EGuardianAttack::LeapSlam && Phase==EGuardianPhase::Windup) return TEXT("도약 강타 · 착지에 대비");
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
