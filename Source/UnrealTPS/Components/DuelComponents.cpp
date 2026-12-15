#include "DuelComponents.h"
#include "../Character/TPSCharacter.h"
#include "../Character/TPSLayeredAnimInstance.h"
#include "../Enemy/DuelBoss.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../World/RPGBossGameMode.h"
#include "StaminaComponent.h"
#include "HealthComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Camera/CameraTypes.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

bool UStaggerComponent::Add(EStaggerHit Hit)
{
	if (bBroken || Immunity>0 || IsFull() || !GetOwner()->HasAuthority()) return false;
	const float Points = Hit==EStaggerHit::Parry ? Parry : Hit==EStaggerHit::Counter ? Counter :
		Hit==EStaggerHit::Heavy ? Heavy : ComboEnd;
	Value=FMath::Clamp(Value+Points,0.f,Maximum);
	return IsFull();
}

void UStaggerComponent::Update(float Dt)
{
	Remaining=FMath::Max(0.f,Remaining-Dt);
	Immunity=FMath::Max(0.f,Immunity-Dt);
}

void UStaggerComponent::Break()
{
	bBroken=true;
	Remaining=Duration;
}

void UStaggerComponent::Recover()
{
	Reset();
	Immunity=ImmunitySeconds;
}

void UStaggerComponent::Reset()
{
	bBroken=false;
	Value=Remaining=Immunity=0;
}

namespace Duel
{
	static UAnimSequenceBase* Clip(const TCHAR* Name)
	{
		const FString Path=FString(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/"))+Name;
		return ConstructorHelpers::FObjectFinder<UAnimSequenceBase>(*Path).Object;
	}

	static UTPSLayeredAnimInstance* Motion(ATPSCharacter* P)
	{
		return Cast<UTPSLayeredAnimInstance>(P->GetMesh()->GetAnimInstance());
	}

	static bool Reachable(const ATPSCharacter* P, const ADuelBoss* B, float Range)
	{
		const FVector A=P->GetActorLocation(), C=B->GetActorLocation();
		if (FVector::Dist2D(A,C)>Range || FMath::Abs(A.Z-C.Z)>200) return false;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DuelPath),false,P);
		Query.AddIgnoredActor(B);
		return !P->GetWorld()->LineTraceTestByChannel(A,C,ECC_Visibility,Query);
	}
}

UParryComponent::UParryComponent()
{
	ParrySound=ConstructorHelpers::FObjectFinder<USoundBase>(TEXT("/Game/RPG/Boss/S_DuelParry")).Object;
	RushSound=ConstructorHelpers::FObjectFinder<USoundBase>(TEXT("/Game/RPG/Boss/S_DuelRush")).Object;
	ShatterSound=ConstructorHelpers::FObjectFinder<USoundBase>(TEXT("/Game/RPG/Boss/S_DuelShatter")).Object;
	Ready=Duel::Clip(TEXT("Ability_Q_Targeting"));
	Deflection=Duel::Clip(TEXT("Primary_Attack_Fast_B"));
	Dash=Duel::Clip(TEXT("Ability_E_InMotion"));
	Riposte=Duel::Clip(TEXT("Primary_Attack_Slow_A"));
	Ice=ConstructorHelpers::FObjectFinder<UParticleSystem>(TEXT("/Game/ParagonAurora/FX/Particles/Abilities/Primary/FX/P_Aurora_Melee_SucessfulImpact")).Object;
	Trail=ConstructorHelpers::FObjectFinder<UParticleSystem>(TEXT("/Game/ParagonAurora/FX/Particles/Abilities/Ultimate/FX/P_Aurora_Ultimate_Slowed")).Object;
	Shatter=ConstructorHelpers::FObjectFinder<UParticleSystem>(TEXT("/Game/ParagonAurora/FX/Particles/Abilities/Ultimate/FX/P_Aurora_Ultimate_Explode")).Object;
}

void UParryComponent::PlayIce(const FVector& At, float Scale, float Pitch, bool bBurst)
{
	auto* Player = CastChecked<ATPSCharacter>(GetOwner());
	auto* Effect = Player->IsArcher() ? (bBurst ? Player->ArcherClips().Burst.Get() : Player->ArcherClips().Spark.Get())
		: (bBurst ? Shatter.Get() : Ice.Get());
	if (Effect)
		UGameplayStatics::SpawnEmitterAtLocation(this,Effect,At,FRotator::ZeroRotator,FVector(Scale));
	if (auto* Sound=bBurst ? ShatterSound.Get() : ParrySound.Get())
		UGameplayStatics::PlaySoundAtLocation(this,Sound,At,FMath::Min(Scale*(bBurst ? 1.1f : .38f),1.f),Pitch);
}

void UParryComponent::Lock(ADuelBoss* Boss, EDuelAction Next)
{
	auto* P=CastChecked<ATPSCharacter>(GetOwner());
	Action=Next;
	Enemy=Boss;
	Time=0;
	P->StopSprint();
	P->StopFire();
	P->StopJumping();
	P->ConsumeMovementInputVector();
	P->CachedMoveDirection=FVector::ZeroVector;
	P->GetCharacterMovement()->StopMovementImmediately();
	P->GetWorldTimerManager().ClearTimer(P->AnimationTimerHandle);
	P->bPlayingActionAnimation=true;
	if (auto* Progress=P->GetProgression()) Progress->MarkCombat();
}

void UParryComponent::Reset()
{
	if (!Busy()) return;
	auto* P=CastChecked<ATPSCharacter>(GetOwner());
	Action=EDuelAction::Idle;
	P->Finisher->Reset();
	Time=0;
	bQueued=false;
	Enemy.Reset();
	if (!P->IsDead() && !P->IsActorBeingDestroyed())
	{
		P->RestoreLocomotionAnimation();
		P->UpdateMeleeMovement();
	}
}

bool UParryComponent::Start(ADuelBoss* Boss)
{
	auto* P=CastChecked<ATPSCharacter>(GetOwner());
	if (!IsValid(Boss) || !Boss->Fighting(P) || P->GetNetMode()!=NM_Standalone ||
		Boss->Stagger->IsBroken() || !P->CanStartSkill() || !P->GetStamina()->Spend(Cost)) return false;
	Lock(Boss,EDuelAction::ParryWindow);
	if (P->GetController()) P->SetActorRotation(FRotator(0,P->GetControlRotation().Yaw,0));
	PlayIce(P->GetActorLocation()+P->GetActorForwardVector()*65,.35f,1.38f);
	Update(0);
	return true;
}

bool UParryComponent::Deflect(ADuelBoss* Boss)
{
	auto* P=CastChecked<ATPSCharacter>(GetOwner());
	if (Action!=EDuelAction::ParryWindow || Time>=Window || Enemy.Get()!=Boss ||
		!Boss->CanParry() || !Boss->Fighting(P) || P->IsDead() || P->IsInSafeArea()) return false;
	const FVector Towards=(Boss->GetActorLocation()-P->GetActorLocation()).GetSafeNormal2D();
	if (FVector::DotProduct(Towards,P->GetActorForwardVector()) < FMath::Cos(FMath::DegreesToRadians(HalfAngle))) return false;
	Action=EDuelAction::ParrySuccess;
	Time=0;
	PlayIce(P->GetActorLocation()+Towards*75+FVector(0,0,30),1.7f,1.04f);
	P->ImpactTime=GetWorld()->GetTimeSeconds();
	P->CameraImpulse=.72f;
	Update(0);
	return true;
}

bool UParryComponent::HandleClick()
{
	if (CanCounter()) bQueued=true;
	return Busy();
}

void UParryComponent::BeginCounter()
{
	auto* P=CastChecked<ATPSCharacter>(GetOwner());
	ADuelBoss* B=Enemy.Get();
	if (!Duel::Reachable(P,B,CounterRange)) { Reset(); return; }
	const FVector Delta=B->GetActorLocation()-P->GetActorLocation();
	Direction=Delta.GetSafeNormal2D();
	P->SetActorRotation(Direction.Rotation());
	DashLength=FMath::Max(0.f,float(Delta.Size2D())-180.f);
	DashTime=FMath::Min(.32f,DashLength/2200.f);
	Action=EDuelAction::CounterDash;
	LastTrail=-.1f;
	if (RushSound) UGameplayStatics::PlaySoundAtLocation(this,RushSound,P->GetActorLocation(),.50f);
	Time=0;
	bQueued=false;
}

void UParryComponent::AdvanceCounter(float Previous)
{
	auto* P=CastChecked<ATPSCharacter>(GetOwner());
	ADuelBoss* B=Enemy.Get();
	auto* M=Duel::Motion(P);
	if (Action==EDuelAction::CounterDash && DashTime>KINDA_SMALL_NUMBER)
	{
		const float Step=FMath::Min(Time,DashTime)-FMath::Min(Previous,DashTime);
		FHitResult Block;
		P->GetCharacterMovement()->SafeMoveUpdatedComponent(Direction*DashLength*Step/DashTime,P->GetActorQuat(),true,Block);
		if (Block.bBlockingHit && Block.GetActor()!=B) { Reset(); return; }
		if (auto* FX = P->IsArcher() ? P->ArcherClips().Spark.Get() : Trail.Get(); FX && Time-LastTrail>=.07f)
		{
			UGameplayStatics::SpawnEmitterAtLocation(this,FX,P->GetActorLocation()-FVector(0,0,70),FRotator::ZeroRotator,FVector(.52f));
			LastTrail=Time;
		}
		if (Time<DashTime && M) M->SampleSequence(P->IsArcher() ? P->ArcherClips().Dodge.Get() : Dash.Get(),.12f+.45f*Time/DashTime,.06f);
	}
	if (Time<DashTime) return;
	Action=EDuelAction::CounterStrike;
	const float Contact=DashTime+.14f;
	if (M)
	{
		const float Swing=FMath::Clamp((Time-DashTime)/.14f,0.f,1.f);
		const float Follow=FMath::Clamp((Time-Contact)/(.75f-Contact),0.f,1.f);
		// The second sweep crosses the forward axis at 22% of Slow_A.
		M->SampleSequence(P->IsArcher() ? P->ArcherClips().Release.Get() : Riposte.Get(),.145f+.075f*Swing+.78f*Follow,.055f);
		M->SetDuelPose(0,.55f-Swing+.45f*Follow,.22f*(1-Follow));
	}
	if (Previous<Contact && Time>=Contact && Duel::Reachable(P,B,245.f))
	{
		PlayIce(P->GetActorLocation()+Direction*90,1.35f,1.23f);
		P->DuelHit(B,CounterScale,false);
	}
	if (Time>=.75f) Reset();
}

void UParryComponent::Update(float Dt)
{
	if (!Busy()) return;
	auto* P=CastChecked<ATPSCharacter>(GetOwner());
	if (!Enemy.IsValid() || P->IsDead() || P->IsInSafeArea() || !P->bCombatActive) { Reset(); return; }
	if (Action==EDuelAction::Finisher) { P->Finisher->Update(Dt); return; }
	if (!Enemy->Fighting(P)) { Reset(); return; }
	float Previous=Time;
	Time+=Dt;
	auto* M=Duel::Motion(P);
	if (Action==EDuelAction::ParryWindow && Time+KINDA_SMALL_NUMBER>=Window)
	{
		Action=EDuelAction::ParryFailed;
		Time=FMath::Max(Time-Window,0.f);
	}
	if (Action==EDuelAction::ParryWindow || Action==EDuelAction::ParryFailed)
	{
		if (Action==EDuelAction::ParryFailed && Time>=Recovery) { Reset(); return; }
		const float Alpha=Action==EDuelAction::ParryWindow ? FMath::SmoothStep(0.f,.075f,Time) :
			1.f-FMath::SmoothStep(0.f,Recovery,Time);
		if (M)
		{
			M->SampleSequence(P->IsArcher() ? P->ArcherClips().Draw.Get() : Ready.Get(),.13f+.38f*Alpha,.045f);
			M->SetDuelPose(Alpha,.55f*Alpha,.42f*Alpha);
		}
		return;
	}
	if (Action==EDuelAction::ParrySuccess)
	{
		if (Time>=.25f && Enemy->Stagger->IsBroken()) { Reset(); return; }
		if (Time>=.25f && bQueued)
		{
			// Only the portion after this click (or the end of the deflection) belongs to the dash.
			const float Remainder=FMath::Min(Dt,Time-.25f);
			BeginCounter();
			if (IsCountering()) Time=Remainder;
			Previous=0;
		}
		else
		{
			if (Time>=CounterWindow) { Reset(); return; }
			if (M)
			{
				const float Push=FMath::SmoothStep(.06f,.25f,Time);
				const float Settle=FMath::SmoothStep(.25f,.45f,Time);
				M->SampleSequence(P->IsArcher() ? P->ArcherClips().Volley.Get() : Deflection.Get(),.30f+.10f*Push+.18f*Settle,.035f);
				M->SetDuelPose(1-Push,.7f-1.5f*Push+.45f*Settle,.4f- .35f*Push+.25f*Settle);
			}
			return;
		}
	}
	if (IsCountering()) AdvanceCounter(Previous);
}

UCombatFinisherComponent::UCombatFinisherComponent()
{
	Strike=Duel::Clip(TEXT("Primary_Attack_Fast_D"));
}

bool UCombatFinisherComponent::CanStart(const ADuelBoss* B) const
{
	const auto* P=CastChecked<ATPSCharacter>(GetOwner());
	return IsValid(B) && B->Fighting(P) && B->GetPhase()==EGuardianPhase::Staggered
		&& P->CanStartSkill() && Duel::Reachable(P,B,Range) && P->GetNetMode()==NM_Standalone;
}

bool UCombatFinisherComponent::Start(ADuelBoss* B)
{
	if (!CanStart(B) || !B->StartFinisher()) return false;
	auto* P=CastChecked<ATPSCharacter>(GetOwner());
	P->Parry->Lock(B,EDuelAction::Finisher);
	Elapsed=0;
	Enemy=B;
	bLethal=false;
	StartLocation=P->GetActorLocation();
	HeroFacing=P->GetActorRotation();
	EnemyFacing=B->GetActorRotation();
	Approach=(B->GetActorLocation()-StartLocation).GetSafeNormal2D();
	Side=FVector::CrossProduct(FVector::UpVector,Approach);
	if (FVector::DotProduct(Side,P->GetControlRotation().Vector())>0) Side*=-1;
	const FVector Focus=(StartLocation+B->GetActorLocation())*.5+FVector(0,0,20);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DuelCamera),false,P);
	Q.AddIgnoredActor(B);
	auto Blocked=[&](){ return GetWorld()->SweepTestByChannel(Focus,Focus+Side*510+FVector(0,0,60),
		FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(18),Q); };
	if (Blocked()) { Side*=-1; if (Blocked()) Side=FVector::ZeroVector; }
	P->Parry->PlayIce(B->GetActorLocation(),.7f,.75f,false);
	Update(0);
	return true;
}

void UCombatFinisherComponent::Update(float Dt)
{
	auto* P=CastChecked<ATPSCharacter>(GetOwner());
	auto* B=Enemy.Get();
	if (!B || (!bLethal && B->GetPhase()!=EGuardianPhase::FinisherVictim)) { P->Parry->Reset(); return; }
	const float Was=Elapsed;
	Elapsed+=Dt;
	if (Was<.30f)
	{
		const float Alpha=FMath::SmoothStep(0.f,.30f,Elapsed);
		FVector End=B->GetActorLocation()-Approach*180;
		End.Z=StartLocation.Z;
		const FVector Dest=FMath::Lerp(StartLocation,End,Alpha);
		FHitResult Block;
		const FRotator Facing=FMath::Lerp(HeroFacing,Approach.Rotation(),Alpha);
		P->GetCharacterMovement()->SafeMoveUpdatedComponent(Dest-P->GetActorLocation(),Facing.Quaternion(),true,Block);
		B->SetActorRotation(FMath::Lerp(EnemyFacing,(-Approach).Rotation(),Alpha));
	}
	const float Wind=FMath::SmoothStep(.10f,.80f,Elapsed);
	const float Swing=FMath::SmoothStep(.80f,Contact,Elapsed);
	const float Recover=FMath::SmoothStep(1.25f,Duration,Elapsed);
	if (auto* M=Duel::Motion(P))
	{
		// Hand travel peaks near 13% of Fast_D. Hold contact until 1.25s.
		M->SampleSequence(P->IsArcher() ? P->ArcherClips().Release.Get() : Strike.Get(),.080f*Wind+.052f*Swing+.868f*Recover,.12f);
		M->SetDuelPose(.24f*(Wind-Swing),.65f*Wind-1.4f*Swing+.75f*Recover,.6f*(Swing-Recover));
	}
	if (!bLethal) B->SampleFinisher(Elapsed);
	if (Was<Contact && Elapsed>=Contact)
	{
		if (!Duel::Reachable(P,B,Range)) { P->Parry->Reset(); return; }
		P->Parry->PlayIce(B->GetActorLocation()-Approach*60,.63f,1.f,true);
		P->DuelHit(B,Power,true);
		bLethal=B->HealthComponent->IsDead();
	}
	if (Elapsed>=Duration-KINDA_SMALL_NUMBER) P->Parry->Reset();
}

void UCombatFinisherComponent::Reset()
{
	if (Enemy.IsValid()) Enemy->EndFinisher();
	Enemy.Reset();
	Elapsed=0;
	bLethal=false;
}

void UCombatFinisherComponent::FrameCamera(FMinimalViewInfo& View) const
{
	if (!Enemy.IsValid() || Side.IsNearlyZero()) return;
	const auto* P=CastChecked<ATPSCharacter>(GetOwner());
	const FVector Focus=(P->GetActorLocation()+Enemy->GetActorLocation())*.5+FVector(0,0,18);
	const float Tighten=FMath::SmoothStep(.6f,1.08f,Elapsed)-FMath::SmoothStep(1.25f,1.8f,Elapsed);
	const float Alpha=FMath::SmoothStep(0.f,.30f,Elapsed)*(1.f-FMath::SmoothStep(1.7f,Duration,Elapsed));
	const FVector Camera=Focus+Side*(510.f-58.f*Tighten)+FVector(0,0,56);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DuelLens),false,P);
	Query.AddIgnoredActor(Enemy.Get());
	const FVector Next=FMath::Lerp(View.Location,Camera,Alpha);
	if (GetWorld()->SweepTestByChannel(Focus,Next,FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(12),Query)) return;
	View.Location=Next;
	View.Rotation=FMath::Lerp(View.Rotation,(Focus-Camera).Rotation(),Alpha);
	View.FOV=FMath::Lerp(View.FOV,74.f-4.f*Tighten,Alpha);
}
