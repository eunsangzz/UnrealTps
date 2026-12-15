#include "DungeonBoss.h"
#include "AIController.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "../Character/TPSCharacter.h"
#include "../Character/TPSLayeredAnimInstance.h"
#include "../Components/HealthComponent.h"
#include "../Components/DuelComponents.h"
#include "../Components/EnemyPerceptionComponent.h"
#include "../RPG/RPGPlayerState.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../World/RPGDungeon.h"

bool FDungeonZone::Contains(const FVector& Point) const
{
	const FVector Delta=Point-Center;
	if (HalfWidth==0) return Delta.SizeSquared2D()<=FMath::Square(Reach);
	const double Along=FVector::DotProduct(Delta,Axis);
	return Along>=0 && Along<=Reach && FMath::Abs(Axis.X*Delta.Y-Axis.Y*Delta.X)<=HalfWidth;
}

ADungeonBoss::ADungeonBoss()
{
	AIControllerClass=AAIController::StaticClass();
	PerceptionComponent->bDrawDetectionRange=false;
	GetCharacterMovement()->bOrientRotationToMovement=false;
	GetCapsuleComponent()->InitCapsuleSize(94,162);
	bUseSingleNodeLocomotion=true;
	GetMesh()->bUseAttachParentBound=true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Warning(TEXT("/Game/RPG/Boss/M_GuardianWarning"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Crystal(TEXT("/Engine/BasicShapes/Cube"));
	for (int32 I=0;I<8;I++)
	{
		auto* Mark=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Warning%d"),I));
		Mark->SetupAttachment(RootComponent);
		Mark->SetAbsolute(true,true,true);
		Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mark->SetCanEverAffectNavigation(false);
		Mark->SetCastShadow(false);
		Mark->SetStaticMesh(Plane.Object);
		Mark->SetMaterial(0,Warning.Object);
		Mark->SetVisibility(false);
		Marks.Add(Mark);
		if (I>=5) continue;
		auto* Gem=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Crown%d"),I));
		Gem->SetupAttachment(RootComponent);
		Gem->SetStaticMesh(Crystal.Object);
		Gem->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Gem->SetCanEverAffectNavigation(false);
		Gem->SetCastShadow(false);
		Crown.Add(Gem);
	}
}

AEmberLord::AEmberLord() { Configure(false); }
AStarJudge::AStarJudge() { Configure(true); }

void ADungeonBoss::Configure(bool Stars)
{
	bStars=Stars;
	EnemyLevel=Stars ? 12 : 9;
	HealthComponent->MaxHealth=Stars ? 3200.f : 2650.f;
	ChaseSpeed=PatrolSpeed=Stars ? 285.f : 345.f;
	const FString Name=Stars ? TEXT("Buff_Blue") : TEXT("Buff_Red");
	const FString Folder=TEXT("/Game/ParagonMinions/Characters/Buff/")+Name+TEXT("/");
	auto Clip=[&](const TCHAR* Key)
	{
		return ConstructorHelpers::FObjectFinder<UAnimSequenceBase>(*(Folder+TEXT("Animations/")+Key)).Object;
	};
	GetMesh()->SetSkeletalMeshAsset(ConstructorHelpers::FObjectFinder<USkeletalMesh>(*(Folder+TEXT("Meshes/")+Name)).Object);
	const float Size=1.54f;
	GetMesh()->SetRelativeScale3D(FVector(Size*(Stars ? 2.28f : .9f)));
	BaseZ=Stars ? 12.f : -162.f;
	RestorePivot();
	LocomotionAnimation=Clip(Stars ? TEXT("Idle_A") : TEXT("Idle"));
	MoveAnimation=Clip(Stars ? TEXT("Fly_Fwd_FullSpeed") : TEXT("Run_Fwd"));
	AttackAnimation=Clip(Stars ? TEXT("Fire_A") : TEXT("Attack_Punch_02"));
	Burst=Clip(Stars ? TEXT("Fire_B") : TEXT("Attack_BigSmash"));
	Recoil=Clip(Stars ? TEXT("KnockBack_Bwd") : TEXT("Knock_Bwd"));
	Stun=Clip(TEXT("Stunned"));
	DeathAnimation=Clip(TEXT("Death_Fwd"));
	StageFX=ConstructorHelpers::FObjectFinder<UParticleSystem>(Stars ?
		TEXT("/Game/ParagonAurora/FX/Particles/Abilities/Ultimate/FX/P_Aurora_Ultimate_Explode_Cheap") :
		TEXT("/Game/ParagonMinions/FX/Particles/Buffs/Buff_Red/FX/P_Buff_Red_SpawnFX")).Object;
	HitFX=ConstructorHelpers::FObjectFinder<UParticleSystem>(Stars ?
		TEXT("/Game/ParagonMinions/FX/Particles/Buffs/Buff_Blue/FX/P_Spit_Attack_Impact") :
		TEXT("/Game/ParagonMinions/FX/Particles/Buffs/Buff_Red/FX/P_Buff_Red_Melee_Impact")).Object;
	Sound=ConstructorHelpers::FObjectFinder<USoundBase>(Stars ? TEXT("/Game/RPG/Boss/S_DuelShatter") : TEXT("/Game/RPG/Boss/S_GuardianImpact")).Object;
	auto* Glow=ConstructorHelpers::FObjectFinder<UMaterialInterface>(Stars ? TEXT("/Game/RPG/Dungeons/M_AstralVein") : TEXT("/Game/RPG/Dungeons/M_EmberVein")).Object.Get();
	for (UStaticMeshComponent* Gem:Crown) Gem->SetMaterial(0,Glow);
}

void ADungeonBoss::RestorePivot()
{
	GetMesh()->SetRelativeLocationAndRotation(FVector(0,0,BaseZ),FRotator(0,-90,0));
}

void ADungeonBoss::BeginPlay()
{
	Super::BeginPlay();
	Home=GetActorLocation();
	for (UStaticMeshComponent* Mark:Marks) Ink.Add(Mark->CreateDynamicMaterialInstance(0));
	GetMesh()->SetAnimInstanceClass(UTPSLayeredAnimInstance::StaticClass());
	Motion=CastChecked<UTPSLayeredAnimInstance>(GetMesh()->GetAnimInstance());
	if (bStars) Motion->AnchorBody(TEXT("body"));
	HealthComponent->SetInvulnerable(true);
	Motion->PlaySequence(LocomotionAnimation,true);
	UpdateCrown();
}

void ADungeonBoss::Engage(ATPSCharacter* Hero)
{
	if (!HasAuthority() || !Hero || Hero->IsDead() || Phase!=EGuardianPhase::Dormant) return;
	Target=Hero;
	HealthComponent->SetInvulnerable(false);
	BeginObservation();
	PhaseTime=.45f;
}

void ADungeonBoss::ResetFight()
{
	if (Phase==EGuardianPhase::Dead) return;
	if (Target.IsValid()) Target->Parry->Reset();
	InterruptPattern(EGuardianPhase::Dormant);
	Target.Reset();
	Stagger->Reset();
	CurrentStage=1;
	Sequence=Pulse=0;
	FreezeImmuneUntil=Clock=PhaseTime=RecoilTime=0;
	HealthComponent->SetInvulnerable(true);
	HealthComponent->Heal(HealthComponent->GetMaxHealth());
	SetActorLocationAndRotation(Home,FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
	Motion->PlaySequence(LocomotionAnimation,true);
	UpdateCrown();
}

void ADungeonBoss::GrantDeathRewards(AController* Credit)
{
	if (Phase==EGuardianPhase::Dead || !HasAuthority() || !HealthComponent->IsDead()) return;
	Phase=EGuardianPhase::Dead;
	// Death switches to single-node playback, which uses the original imported pivot.
	if (bStars) BaseZ=-335.f*1.54f;
	ClearMarks();
	RestorePivot();
	Stagger->Reset();
	for (UStaticMeshComponent* Gem:Crown) Gem->SetVisibility(false);
	if (!Credit && Target.IsValid()) Credit=Target->GetController();
	if (auto* PS=Credit ? Credit->GetPlayerState<ARPGPlayerState>() : nullptr)
		PS->Progression->GrantDungeonLoot(bStars,EnemyLevel,true,true);
	if (auto* Mode=GetWorld()->GetAuthGameMode<ARPGDungeonMode>()) Mode->CheckClear();
}

void ADungeonBoss::UpdateCrown()
{
	const int32 Count=CurrentStage+2;
	for (int32 I=0;I<Crown.Num();++I)
	{
		auto* Gem=Crown[I].Get();
		Gem->SetVisibility(I<Count && !Stagger->IsBroken());
		if (I>=Count || Stagger->IsBroken()) continue;
		const float Angle=I*360.f/Count+Clock*(bStars ? 48 : -32);
		const FVector Out=FVector::ForwardVector.RotateAngleAxis(Angle,FVector::UpVector);
		const float Height=(bStars ? 106.f : 147.f)+9.f*FMath::Sin(Clock*3+I);
		Gem->SetRelativeLocationAndRotation(Out*(bStars ? 92 : 78)+FVector(0,0,Height),FRotator(45,Angle,0));
		Gem->SetRelativeScale3D(FVector(.19f,.08f,.19f)*(1+GetWarningProgress()*.65f));
	}
}

void ADungeonBoss::ClearMarks()
{
	for (UStaticMeshComponent* Mark:Marks) Mark->SetVisibility(false);
	Zones.Reset();
}

void ADungeonBoss::ShowMarks()
{
	check(Zones.Num()<=Marks.Num());
	for (int32 I=0;I<Zones.Num();I++)
	{
		const auto& Z=Zones[I];
		const bool Line=Z.HalfWidth>0;
		const float W=Line ? Z.HalfWidth : Z.Reach;
		const FVector Pivot=Line ? Z.Center+Z.Axis*(Z.Reach*.5f) : Z.Center;
		Marks[I]->SetWorldTransform(FTransform(Z.Axis.Rotation(),Pivot,FVector(Z.Reach/(Line ? 100.f : 50.f),W/50.f,1)));
		auto* Mat=Ink[I].Get();
		Mat->SetVectorParameterValue(TEXT("Origin"),FLinearColor(Z.Center.X,Z.Center.Y,Z.Center.Z));
		Mat->SetVectorParameterValue(TEXT("Facing"),FLinearColor(Z.Axis.X,Z.Axis.Y,0));
		Mat->SetVectorParameterValue(TEXT("Dimensions"),FLinearColor(Z.Reach,W,Line ? 2 : 0));
		Mat->SetVectorParameterValue(TEXT("Timing"),FLinearColor(GetWarningProgress(),1,0));
		Marks[I]->SetVisibility(true);
	}
}

EDungeonMove ADungeonBoss::NextMove() const
{
	using M=EDungeonMove;
	static constexpr M Mine[]={M::MoltenFist,M::Rift,M::MoltenFist,M::Eruption,M::Caldera};
	static constexpr M Stars[]={M::StarLance,M::Meteors,M::StarLance,M::Cross,M::Eclipse};
	const int32 Count=CurrentStage==1 ? 2 : CurrentStage==2 ? 4 : 5;
	return (bStars ? Stars : Mine)[Sequence%Count];
}

bool ADungeonBoss::CanParry() const
{
	return Phase==EGuardianPhase::Windup && (Move==EDungeonMove::MoltenFist || Move==EDungeonMove::StarLance);
}

float ADungeonBoss::GetWarningProgress() const
{
	return Phase==EGuardianPhase::Windup ? FMath::Clamp(1.f-PhaseTime/CastDuration,0.f,1.f) : 0.f;
}

void ADungeonBoss::CastMove(EDungeonMove Next,int32 PulseIndex)
{
	ClearMarks();
	Move=Next;
	Pulse=PulseIndex;
	Phase=EGuardianPhase::Windup;
	GetCharacterMovement()->StopMovementImmediately();
	ConsumeMovementInputVector();
	FVector Ground=GetActorLocation(), Point=Target->GetActorLocation();
	Ground.Z=Point.Z=9;
	if (!Pulse || Move==EDungeonMove::Eruption)
	{
		Aim=(Point-Ground).GetSafeNormal2D();
		if (Aim.IsNearlyZero()) Aim=GetActorForwardVector();
		SetActorRotation(Aim.Rotation());
	}
	auto Ray=[&](float Angle,float Length,float Width)
	{
		Zones.Add({Ground,Aim.RotateAngleAxis(Angle,FVector::UpVector),Length,Width});
	};
	auto Disc=[&](FVector Center,float Radius){ Zones.Add({Center,FVector::ForwardVector,Radius,0}); };
	switch (Move)
	{
	case EDungeonMove::MoltenFist:
		Ray(0,650,145); CastDuration=1.05f; break;
	case EDungeonMove::StarLance:
		Ray(0,875,95); CastDuration=.98f; break;
	case EDungeonMove::Rift:
		for (int I=-1;I<=1;I++) Ray(I*44,1350,90);
		CastDuration=1.32f;
		break;
	case EDungeonMove::Eruption:
		Disc(Point,245); CastDuration=Pulse ? .86f : 1.13f; break;
	case EDungeonMove::Caldera:
		Disc(Ground,455);
		for (int I=0;I<6;I++) Ray(60*I,1500,80);
		CastDuration=1.65f;
		break;
	case EDungeonMove::Meteors:
		Disc(Point,212);
		for (int I=0;I<CurrentStage+1;I++)
			Disc(Point+Aim.RotateAngleAxis(360.f*I/(CurrentStage+1)+90,FVector::UpVector)*470,163);
		CastDuration=1.25f;
		break;
	case EDungeonMove::Cross:
		for (int I=0;I<4;I++) Ray(I*90+Pulse*45,1900,97);
		CastDuration=Pulse ? .90f : 1.28f;
		break;
	case EDungeonMove::Eclipse:
		// Four offset beams leave the central square open, then the core bursts.
		if (Pulse) Disc(Ground,420);
		else for (int I=0;I<4;I++)
		{
			const FVector D=Aim.RotateAngleAxis(I*90,FVector::UpVector);
			const FVector Side=FVector::CrossProduct(FVector::UpVector,D);
			Zones.Add({Ground+D*650-Side*1600,Side,3200,345});
		}
		CastDuration=Pulse ? 1.06f : 1.58f;
		break;
	}
	CastDuration-=.06f*(CurrentStage-1);
	PhaseTime=CastDuration;
	ShowMarks();
	Pose(0);
}

void ADungeonBoss::Resolve()
{
	auto* P=Target.Get();
	const FVector Pos=P->GetActorLocation();
	const bool InArea=Zones.ContainsByPredicate([&](const FDungeonZone& Zone){return Zone.Contains(Pos);});
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DungeonBossSight),false,this);
	Q.AddIgnoredActor(P);
	const bool Hits=InArea && !P->IsInSafeArea() && FMath::Abs(Pos.Z-9)<260 &&
		!GetWorld()->LineTraceTestByChannel(GetActorLocation(),Pos,ECC_Visibility,Q);
	if (Hits && TryDeflect()) return;
	if (Sound) UGameplayStatics::PlaySoundAtLocation(this,Sound,GetActorLocation(),.6f,bStars ? 1.35f : .78f);
	if (HitFX)
	{
		for (const auto& Z:Zones)
		{
			const int32 Count=Z.HalfWidth>0 ? 4 : 1;
			for (int32 I=0;I<Count;I++)
			{
				const FVector At=Z.HalfWidth>0 ? Z.Center+Z.Axis*((I+.5f)*Z.Reach/Count) : Z.Center;
				UGameplayStatics::SpawnEmitterAtLocation(this,HitFX,At,FRotator::ZeroRotator,FVector(Count==1 ? 1.65 : .77));
			}
		}
	}
	ClearMarks();
	// All intersecting zones in the same pulse count as a single hit.
	if (Hits)
	{
		const float Power=(bStars ? 32.f : 28.f)+4*(CurrentStage-1);
		P->GetHealthComponent()->TakeDamage(Move==EDungeonMove::Eruption ? Power*.7f : Power,GetController(),this);
	}
	if (!Fighting(P)) { ResetFight(); return; }
	const int32 Last=(Move==EDungeonMove::Eruption ? 2 : Move==EDungeonMove::Cross || Move==EDungeonMove::Eclipse ? 1 : 0);
	if (Pulse<Last) { CastMove(Move,Pulse+1); return; }
	Phase=EGuardianPhase::Recovery;
	PhaseTime=.85f;
}

void ADungeonBoss::InterruptPattern(EGuardianPhase Next)
{
	Phase=Next;
	ClearMarks();
	ClearFreezeForDuel();
	ConsumeMovementInputVector();
	GetCharacterMovement()->StopMovementImmediately();
	RestorePivot();
}

void ADungeonBoss::BeginObservation()
{
	Phase=EGuardianPhase::Approach;
	PhaseTime=.85f-.1f*(CurrentStage-1);
	RestorePivot();
	Motion->PlaySequence(LocomotionAnimation,true,1.f,false,.16f);
}

void ADungeonBoss::Pose(float T)
{
	const bool Single=Move==EDungeonMove::MoltenFist || Move==EDungeonMove::StarLance;
	auto* Clip=Single ? AttackAnimation.Get() : Burst.Get();
	const float Contact=Single ? .38f : .60f;
	const float Sample=T<=1 ? Contact*T : Contact+(1-Contact)*(T-1);
	if (bStars)
	{
		// Fire_A and Fire_B are authored as local-space offsets over the flying idle.
		Motion->SampleSequence(LocomotionAnimation,FMath::Fmod(Clock*.52f,1.f),.12f);
		Motion->OverlayReaction(Clip,Sample,1.f);
		const float Lift=FMath::Sin(PI*FMath::Min(1.f,T));
		GetMesh()->SetRelativeLocationAndRotation(FVector(0,0,BaseZ+28*Lift),FRotator(-13*Lift,-90,0));
	}
	else Motion->SampleSequence(Clip,Sample,.11f);
}

void ADungeonBoss::DuelMotion()
{
	if (Phase==EGuardianPhase::FinisherVictim) return;
	if (Phase==EGuardianPhase::Parried)
	{
		const float T=RecoilTime>0 ? 1.f-RecoilTime/.32f : FMath::Clamp(1.f-PhaseTime/ParryStun,0.f,1.f);
		Motion->SampleSequence(Recoil,.08f+.78f*T,.09f);
		return;
	}
	const float Down=Phase==EGuardianPhase::StaggerEnter ? FMath::SmoothStep(0.f,.48f,.48f-PhaseTime)
		: Phase==EGuardianPhase::StaggerRecover ? FMath::SmoothStep(0.f,.68f,PhaseTime) : 1.f;
	Motion->SampleSequence(Stun,.1f+.37f*Down+.06f*FMath::Sin(Clock*4),.14f);
	if (bStars) GetMesh()->SetRelativeLocationAndRotation(FVector(0,0,BaseZ-48*Down),FRotator(16*Down,-90,0));
}

void ADungeonBoss::SampleFinisher(float Time)
{
	if (Phase!=EGuardianPhase::FinisherVictim) return;
	if (Time<UCombatFinisherComponent::Contact) Motion->SampleSequence(Stun,.43f+.08f*Time,.1f);
	else
	{
		const float T=FMath::SmoothStep(1.25f,1.93f,Time);
		Motion->SampleSequence(Recoil,.19f+.57f*T,.055f);
		if (bStars) GetMesh()->SetRelativeLocationAndRotation(FVector(0,0,BaseZ-48+48*FMath::Sin(PI*T)),FRotator(16-42*FMath::Sin(PI*T),-90,0));
	}
}

void ADungeonBoss::Tick(float Dt)
{
	ACharacter::Tick(Dt);
	if (!HasAuthority() || Phase==EGuardianPhase::Dead || Phase==EGuardianPhase::Dormant) return;
	if (!Fighting(Target.Get())) { ResetFight(); return; }
	UpdateCrowdControl();
	Stagger->Update(Dt);
	if (IsFrozen()) return;
	Clock+=Dt;
	UpdateCrown();
	if (Phase>=EGuardianPhase::Parried)
	{
		TickDuel(Dt);
		if (Phase>=EGuardianPhase::Parried) DuelMotion();
		return;
	}
	PhaseTime-=Dt;
	if (Phase==EGuardianPhase::Windup)
	{
		Pose(GetWarningProgress());
		if (PhaseTime<=0) Resolve();
		else ShowMarks();
		return;
	}
	if (Phase==EGuardianPhase::Recovery)
	{
		if (PhaseTime<=0) BeginObservation();
		else Pose(1.f+FMath::Min(1.f,(.85f-PhaseTime)/.55f));
		return;
	}
	// Promote only between casts. A threshold crossing cannot change a visible telegraph.
	const float Life=HealthComponent->GetHealthPercent();
	const int32 Wanted=Life<=.30f ? 3 : Life<=.70f ? 2 : 1;
	if (Wanted>CurrentStage)
	{
		CurrentStage=Wanted;
		Sequence=Wanted==3 ? 4 : 3;
		PhaseTime=1.15f;
		UpdateCrown();
		if (StageFX && GetNetMode()!=NM_DedicatedServer)
			UGameplayStatics::SpawnEmitterAtLocation(this,StageFX,GetActorLocation()-FVector(0,0,bStars ? 0 : 100),
				FRotator::ZeroRotator,FVector(Wanted==3 ? 1.3f : 1.f));
		if (Sound) UGameplayStatics::PlaySoundAtLocation(this,Sound,GetActorLocation(),.78f,.65f);
	}
	const FVector To=Target->GetActorLocation()-GetActorLocation();
	SetActorRotation(FRotator(0,FMath::FixedTurn(GetActorRotation().Yaw,To.Rotation().Yaw,340*Dt),0));
	const auto Next=NextMove();
	const bool Close=Next==EDungeonMove::MoltenFist || Next==EDungeonMove::StarLance;
	const float Range=Close ? (bStars ? 740.f : 440.f) : 1050.f;
	if (To.Size2D()>Range)
	{
		SetAIState(EEnemyState::Chase);
		MoveDirectlyTo(Target->GetActorLocation());
		Motion->PlaySequence(MoveAnimation,true,GetSlowMultiplier(),false,.12f);
	}
	else
	{
		GetCharacterMovement()->StopMovementImmediately();
		Motion->PlaySequence(LocomotionAnimation,true,1.f,false,.15f);
		if (PhaseTime<=0 && FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw,To.Rotation().Yaw))<24)
		{
			++Sequence;
			CastMove(Next);
		}
	}
}

FString ADungeonBoss::DisplayTitle() const
{
	return FString::Printf(TEXT("Lv.%d  %s   ·   %d단계"),EnemyLevel,bStars ? TEXT("별빛의 심판자") : TEXT("용암의 군주"),CurrentStage);
}

FString ADungeonBoss::GetPatternText() const
{
	if (Phase==EGuardianPhase::Parried) return TEXT("패링 성공");
	if (Phase==EGuardianPhase::StaggerRecover) return TEXT("자세 회복 중");
	if (Stagger->IsBroken()) return FString::Printf(TEXT("무력화  %.1f초"),Stagger->GetRemaining());
	if (Phase==EGuardianPhase::Recovery) return TEXT("공격 기회!");
	if (Phase!=EGuardianPhase::Windup) return CurrentStage==3 ? TEXT("최종 단계  ·  패턴 강화") : TEXT("다음 공격 준비 중");
	switch (Move)
	{
	case EDungeonMove::MoltenFist: return TEXT("용암 강타");
	case EDungeonMove::StarLance: return TEXT("별빛 관통");
	case EDungeonMove::Rift: return TEXT("삼중 균열  ·  틈으로");
	case EDungeonMove::Eruption: return FString::Printf(TEXT("연속 분출 %d/3  ·  계속 이동"),Pulse+1);
	case EDungeonMove::Caldera: return TEXT("화산 붕괴  ·  원 밖 틈으로");
	case EDungeonMove::Meteors: return TEXT("유성우  ·  원 밖으로");
	case EDungeonMove::Cross: return Pulse ? TEXT("십자 광선 2/2  ·  방향 전환") : TEXT("십자 광선 1/2  ·  대각선으로");
	case EDungeonMove::Eclipse: return Pulse ? TEXT("일식 2/2  ·  원 밖으로") : TEXT("일식 1/2  ·  중앙으로");
	}
	return FString();
}
