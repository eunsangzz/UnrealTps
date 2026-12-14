// Copyright Epic Games, Inc. All Rights Reserved.

#include "EnemyCharacter.h"
#include "../World/RPGRegion.h"
#include "../World/RPGWorldGameMode.h"
#include "BrainComponent.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Kismet/GameplayStatics.h"
#include "../RPG/RPGPlayerState.h"
#include "../RPG/RPGProgressionComponent.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace.h"
#include "Animation/BlendSpace1D.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "../AI/TPSAIController.h"
#include "../Components/EnemyCombatComponent.h"
#include "../Components/EnemyPerceptionComponent.h"
#include "../Components/HealthComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

AEnemyCharacter::AEnemyCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	AIControllerClass = ATPSAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 420.0f, 0.0f);
	GetCharacterMovement()->MaxAcceleration = 2400.0f;
	GetCharacterMovement()->BrakingDecelerationWalking = 800.0f;

	HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));
	HealthComponent->MaxHealth = 60.0f;
	static ConstructorHelpers::FObjectFinder<UParticleSystem> FrozenFX(TEXT("/Game/ParagonAurora/FX/Particles/Abilities/Ultimate/FX/P_Aurora_Ultimate_Frozen.P_Aurora_Ultimate_Frozen"));
	FrozenEffectTemplate = FrozenFX.Object;
	CombatComponent = CreateDefaultSubobject<UEnemyCombatComponent>(TEXT("CombatComponent"));
	PerceptionComponent = CreateDefaultSubobject<UEnemyPerceptionComponent>(TEXT("PerceptionComponent"));
	DamageFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("DamageFlashLight"));
	DamageFlashLight->SetupAttachment(RootComponent);
	DamageFlashLight->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	DamageFlashLight->SetLightColor(FLinearColor::Red);
	DamageFlashLight->SetIntensity(5000.0f);
	DamageFlashLight->SetAttenuationRadius(300.0f);
	DamageFlashLight->SetVisibility(false);
}

void AEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	SpawnLocation = GetActorLocation();
	if (FieldRegion) PatrolRadius = FMath::Min(400.f, FieldLeashRadius * 0.4f);
	ConfigureForEnemyType();
	GetCharacterMovement()->MaxWalkSpeed = PatrolSpeed;
	SpawnDefaultController();
	HealthComponent->OnDeath.AddDynamic(this, &AEnemyCharacter::HandleDeath);
	HealthComponent->OnDamaged.AddDynamic(this, &AEnemyCharacter::HandleDamaged);
	InitializeAnimation();
}

void AEnemyCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateCrowdControl();
	UpdateFieldLeash();

	DrawDetectionRange();

	if (CurrentState != EEnemyState::Dead && !IsFrozen())
	{
		UpdateLocomotionAnimation();
	}
}

void AEnemyCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (FrozenEffect) { FrozenEffect->DestroyComponent(); FrozenEffect=nullptr; }
	GetWorldTimerManager().ClearTimer(AnimationTimerHandle);
	GetWorldTimerManager().ClearTimer(DamageFlashTimerHandle);
	Super::EndPlay(Reason);
}

void AEnemyCharacter::DrawDetectionRange() const
{
	if (PerceptionComponent)
	{
		PerceptionComponent->DrawDetectionRange(this);
	}
}

float AEnemyCharacter::GetSightDistance() const
{
	return PerceptionComponent ? PerceptionComponent->GetSightDistance() : 0.0f;
}

AActor* AEnemyCharacter::GetTargetActor() const
{
	return PerceptionComponent ? PerceptionComponent->GetTargetActor() : nullptr;
}

const FVector& AEnemyCharacter::GetLastKnownTargetLocation() const
{
	static const FVector ZeroVector = FVector::ZeroVector;
	return PerceptionComponent ? PerceptionComponent->GetLastKnownTargetLocation() : ZeroVector;
}

float AEnemyCharacter::GetAttackRange() const
{
	return CombatComponent ? CombatComponent->GetAttackRange() : 0.0f;
}

void AEnemyCharacter::ConfigureForEnemyType()
{
	if (PerceptionComponent)
	{
		PerceptionComponent->ConfigureForEnemyType(EnemyType);
	}

	if (CombatComponent)
	{
		CombatComponent->ConfigureForEnemyType(EnemyType);
	}
}

void AEnemyCharacter::ChangeState(EEnemyState NewState)
{
	if (CurrentState == NewState)
	{
		return;
	}

	const EEnemyState PreviousState = CurrentState;
	CurrentState = NewState;

	if (NewState == EEnemyState::Idle)
	{
		GetCharacterMovement()->MaxWalkSpeed = PatrolSpeed;

		if (AAIController* AIController = Cast<AAIController>(GetController()))
		{
			AIController->StopMovement();
			AIController->ClearFocus(EAIFocusPriority::Gameplay);
		}
	}
	else if (NewState == EEnemyState::Patrol)
	{
		GetCharacterMovement()->MaxWalkSpeed = PatrolSpeed;
		LastMoveRequestDestination = FVector(FLT_MAX);
	}
	else if (NewState == EEnemyState::Chase)
	{
		GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed;
		LastMoveRequestDestination = FVector(FLT_MAX);
	}

	OnEnemyStateChanged.Broadcast(PreviousState, NewState);
	UpdateCrowdControl();
}

void AEnemyCharacter::SetAIState(EEnemyState NewState)
{
	ChangeState(NewState);
}

void AEnemyCharacter::SetAITarget(AActor* NewTarget)
{
	if (NewTarget && !IsAllowedFieldTarget(NewTarget)) return;
	if (PerceptionComponent)
	{
		PerceptionComponent->SetTarget(NewTarget, GetWorld());
	}
}

void AEnemyCharacter::ClearAITarget()
{
	if (PerceptionComponent)
	{
		PerceptionComponent->ClearTarget();
	}
	LastMoveRequestDestination = FVector(FLT_MAX);
}

void AEnemyCharacter::SelectPatrolDestination()
{
	const FVector PatrolCenter = FieldRegion ? SpawnLocation : GetActorLocation();
	const float PatrolAngle = FMath::FRandRange(0.0f, 2.0f * UE_PI);
	const float PatrolDistance = FMath::FRandRange(PatrolRadius * 0.5f, PatrolRadius);
	const FVector RandomOffset(
		FMath::Cos(PatrolAngle) * PatrolDistance,
		FMath::Sin(PatrolAngle) * PatrolDistance,
		0.0f);
	PatrolDestination = PatrolCenter + RandomOffset;

	if (UNavigationSystemV1* NavigationSystem = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		FNavLocation NavLocation;
		if (NavigationSystem->GetRandomReachablePointInRadius(PatrolCenter, PatrolRadius, NavLocation))
		{
			PatrolDestination = NavLocation.Location;
		}
	}
}

bool AEnemyCharacter::HasReachedPatrolDestination() const
{
	return FVector::DistSquared2D(GetActorLocation(), PatrolDestination) <= FMath::Square(PatrolAcceptanceRadius);
}

bool AEnemyCharacter::RequestAIMove(const FVector& Destination, float AcceptanceRadius)
{
	return RequestNavigationMove(Destination, AcceptanceRadius);
}

bool AEnemyCharacter::RequestNavigationMove(const FVector& Destination, float AcceptanceRadius)
{
	if (IsFrozen() || CurrentState == EEnemyState::Dead) return false;
	AAIController* AIController = Cast<AAIController>(GetController());
	if (!AIController)
	{
		return false;
	}

	const bool bDestinationChanged =
		FVector::DistSquared2D(LastMoveRequestDestination, Destination) > FMath::Square(100.0f);
	const UPathFollowingComponent* PathFollowing = AIController->GetPathFollowingComponent();
	const bool bMoveInactive = !PathFollowing || PathFollowing->GetStatus() == EPathFollowingStatus::Idle;

	if (!bDestinationChanged && !bMoveInactive)
	{
		return true;
	}

	LastMoveRequestDestination = Destination;
	const EPathFollowingRequestResult::Type MoveResult =
		AIController->MoveToLocation(
			Destination,
			AcceptanceRadius,
			true,
			true,
			true,
			false,
			nullptr,
			true);

	return MoveResult != EPathFollowingRequestResult::Failed;
}

void AEnemyCharacter::MoveDirectlyTo(const FVector& Destination)
{
	if (IsFrozen() || CurrentState == EEnemyState::Dead) return;
	FVector MoveDirection = Destination - GetActorLocation();
	MoveDirection.Z = 0.0f;

	if (MoveDirection.IsNearlyZero())
	{
		return;
	}

	const FVector NormalizedDirection = MoveDirection.GetSafeNormal();
	const float DesiredSpeed = (CurrentState == EEnemyState::Chase ? ChaseSpeed : PatrolSpeed) * GetSlowMultiplier();
	UCharacterMovementComponent* MovementComponent = GetCharacterMovement();
	MovementComponent->MaxWalkSpeed = DesiredSpeed;

	AddMovementInput(NormalizedDirection);

	// Some navigation layouts accept a move request without producing useful velocity.
	const float SpeedAlongDirection = FVector::DotProduct(MovementComponent->Velocity, NormalizedDirection);
	if (SpeedAlongDirection < DesiredSpeed * 0.8f)
	{
		MovementComponent->Velocity.X = NormalizedDirection.X * DesiredSpeed;
		MovementComponent->Velocity.Y = NormalizedDirection.Y * DesiredSpeed;
	}
}

void AEnemyCharacter::PerformAttack()
{
	if (CombatComponent)
	{
		CombatComponent->PerformAttack(this, GetTargetActor());
	}
}

bool AEnemyCharacter::CanSeeTarget(const AActor* Target) const
{
	return IsAllowedFieldTarget(Target) && PerceptionComponent && PerceptionComponent->CanSeeTarget(this, Target);
}

bool AEnemyCharacter::IsTargetInAttackRange() const
{
	return CombatComponent && CombatComponent->IsTargetInAttackRange(this, GetTargetActor());
}

bool AEnemyCharacter::ShouldLoseTarget() const
{
	return PerceptionComponent && PerceptionComponent->ShouldLoseTarget(this);
}

bool AEnemyCharacter::HasLineOfSightToTarget(const AActor* Target) const
{
	return IsAllowedFieldTarget(Target) && PerceptionComponent && PerceptionComponent->HasLineOfSightToTarget(this, Target);
}

void AEnemyCharacter::HandleDeath(UHealthComponent* Component, AController* InstigatedBy, AActor* DamageCauser)
{
	SlowEnds = FreezeEnds = 0;
	bWasFrozen = false;
	GetMesh()->bPauseAnims = false;
	if (FrozenEffect) { FrozenEffect->DestroyComponent(); FrozenEffect = nullptr; }
	GrantDeathRewards(InstigatedBy);
	ChangeState(EEnemyState::Dead);
	ClearAITarget();
	PlayDeathAnimation();

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
		AIController->ClearFocus(EAIFocusPriority::Gameplay);
	}

	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);

	if (CorpseLifetime > 0.0f)
	{
		SetLifeSpan(CorpseLifetime);
	}
}

void AEnemyCharacter::GrantDeathRewards(AController* InstigatedBy)
{
	if (!HealthComponent || !HealthComponent->IsDead()) return;
 if (HasAuthority() && !bRewardGranted)
 {
  bRewardGranted = true;
  if (InstigatedBy && InstigatedBy->IsPlayerController())
   if (ARPGPlayerState* State = InstigatedBy->GetPlayerState<ARPGPlayerState>())
    {
     if (FieldRegion) State->Progression->GrantFieldVictory(EnemyLevel,ExperienceReward,GoldReward);
     else State->Progression->GrantRewards(ExperienceReward,GoldReward);
    }
 }
}

void AEnemyCharacter::HandleDamaged(UHealthComponent* Component, float DamageAmount, AController* InstigatedBy, AActor* DamageCauser)
{
	if (CurrentState != EEnemyState::Dead)
	{
		AActor* Aggressor = InstigatedBy ? InstigatedBy->GetPawn() : DamageCauser;
		if (Aggressor)
		{
			SetAITarget(Aggressor);
			ChangeState(IsTargetInAttackRange() ? EEnemyState::Attack : EEnemyState::Chase);
		}

		StartDamageFlash();
		PlayHitAnimation(Aggressor);
	}
}

void AEnemyCharacter::StartDamageFlash()
{
	SetDamageMaterialParameters(FLinearColor::Red, 1.0f);
	DamageFlashLight->SetVisibility(true);
	GetWorldTimerManager().SetTimer(
		DamageFlashTimerHandle,
		this,
		&AEnemyCharacter::EndDamageFlash,
		DamageFlashDuration,
		false);
}

void AEnemyCharacter::EndDamageFlash()
{
	SetDamageMaterialParameters(FLinearColor::White, 0.0f);
	DamageFlashLight->SetVisibility(false);
}

void AEnemyCharacter::SetDamageMaterialParameters(const FLinearColor& Color, float Strength)
{
	USkeletalMeshComponent* EnemyMesh = GetMesh();
	if (!EnemyMesh)
	{
		return;
	}

	if (DamageMaterials.IsEmpty())
	{
		for (int32 MaterialIndex = 0; MaterialIndex < EnemyMesh->GetNumMaterials(); ++MaterialIndex)
		{
			if (!EnemyMesh->GetMaterial(MaterialIndex)) continue;
			if (UMaterialInstanceDynamic* Material = EnemyMesh->CreateAndSetMaterialInstanceDynamic(MaterialIndex))
			{
				DamageMaterials.Add(Material);
			}
		}
	}

	for (UMaterialInstanceDynamic* Material : DamageMaterials)
	{
		if (!Material)
		{
			continue;
		}

		if (Strength <= 0.0f)
		{
			Material->ClearParameterValues();
			continue;
		}

		Material->SetVectorParameterValue(TEXT("DamageColor"), Color);
		Material->SetVectorParameterValue(TEXT("TintColor"), Color);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Material->SetScalarParameterValue(TEXT("DamageAmount"), Strength);
		Material->SetScalarParameterValue(TEXT("HitFlash"), Strength);
	}
}

void AEnemyCharacter::InitializeAnimation()
{
	if (!bUseSingleNodeLocomotion || (!LocomotionBlendSpace && !LocomotionAnimation))
	{
		return;
	}

	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	UAnimationAsset* Animation = LocomotionBlendSpace ? Cast<UAnimationAsset>(LocomotionBlendSpace) : LocomotionAnimation.Get();
	GetMesh()->PlayAnimation(Animation, true);
}

void AEnemyCharacter::UpdateLocomotionAnimation()
{
	if (IsFrozen()) return;
	if (!bUseSingleNodeLocomotion || bPlayingActionAnimation)
	{
		return;
	}

	if (!LocomotionBlendSpace)
	{
		const float Speed = GetVelocity().Size2D();
		UAnimSequenceBase* Desired = Speed > 5.f && MoveAnimation ? MoveAnimation.Get() : LocomotionAnimation.Get();
		if (Desired)
		{
			UAnimSingleNodeInstance* Instance = GetMesh()->GetSingleNodeInstance();
			if (!Instance || Instance->GetAnimationAsset() != Desired)
			{
				GetMesh()->PlayAnimation(Desired, true);
				Instance = GetMesh()->GetSingleNodeInstance();
			}
			if (Instance) Instance->SetPlayRate(Desired == MoveAnimation ? FMath::Clamp(Speed / 450.f, 0.5f, 1.5f) : 1.f);
		}
		return;
	}

	if (UAnimSingleNodeInstance* SingleNodeInstance = GetMesh()->GetSingleNodeInstance())
	{
		const float Speed = GetVelocity().Size2D();
		const float DesiredSpeed = CurrentState == EEnemyState::Chase ? ChaseSpeed : PatrolSpeed;
		// The minion's 2D locomotion asset is X=Direction (degrees), Y=Speed (cm/s).
		// Feeding speed into X kept Y at zero and selected idle even while chasing.
		const bool bOneDimensional = LocomotionBlendSpace->IsA<UBlendSpace1D>();
		const FBlendParameter& SpeedParameter = LocomotionBlendSpace->GetBlendParameter(bOneDimensional ? 0 : 1);
		const float BlendSpeed = FMath::Clamp(Speed, SpeedParameter.Min, SpeedParameter.Max);
		float Direction = 0.f;
		if (Speed > 5.f && !bOneDimensional)
		{
			const FVector LocalVelocity = GetActorRotation().UnrotateVector(GetVelocity());
			const FBlendParameter& DirectionParameter = LocomotionBlendSpace->GetBlendParameter(0);
			Direction = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(LocalVelocity.Y, LocalVelocity.X)),
				DirectionParameter.Min, DirectionParameter.Max);
		}
		SingleNodeInstance->SetBlendSpacePosition(bOneDimensional ? FVector(BlendSpeed,0,0) : FVector(Direction,BlendSpeed,0));
		SingleNodeInstance->SetPlaying(true);

		const float PlayRate = Speed > 5.0f
			? FMath::GetMappedRangeValueClamped(
				FVector2D(0.0f, FMath::Max(DesiredSpeed, 1.0f)),
				FVector2D(0.9f, 1.25f),
				Speed)
			: 1.0f;
		SingleNodeInstance->SetPlayRate(PlayRate);
	}
}

void AEnemyCharacter::PlayAttackAnimation()
{
	if (AttackMontage)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_Play(AttackMontage);
		}
		return;
	}

	PlayActionAnimation(AttackAnimation, true);
}

void AEnemyCharacter::PlayHitAnimation(const AActor* Source)
{
	UAnimSequenceBase* Reaction = HitAnimation;
	if (Source && HitLeft && HitRight && HitBack)
	{
		const FVector Local = GetActorQuat().UnrotateVector(Source->GetActorLocation() - GetActorLocation());
		if (FMath::Abs(Local.Y) > FMath::Abs(Local.X)) Reaction = Local.Y > 0 ? HitRight : HitLeft;
		else if (Local.X < 0) Reaction = HitBack;
	}
	PlayActionAnimation(Reaction, true);
}

void AEnemyCharacter::PlayDeathAnimation()
{
	GetWorldTimerManager().ClearTimer(AnimationTimerHandle);
	bPlayingActionAnimation = true;

	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		if (DeathAnimation && !bUseSingleNodeLocomotion)
		{
			AnimInstance->PlaySlotAnimationAsDynamicMontage(DeathAnimation, TEXT("DefaultSlot"), 0.1f, 0.2f);
			return;
		}
	}

	if (DeathAnimation)
	{
		GetMesh()->PlayAnimation(DeathAnimation, false);
	}
}

void AEnemyCharacter::PlayActionAnimation(UAnimSequenceBase* Animation, bool bRestoreLocomotion)
{
	if (!Animation || CurrentState == EEnemyState::Dead)
	{
		return;
	}
	// Additive clips require a base-pose blend graph. Single-node playback cannot
	// evaluate them in cooked builds; retain locomotion and the damage flash instead.
	if (bUseSingleNodeLocomotion && Animation->IsValidAdditive()) return;

	if (!bUseSingleNodeLocomotion)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->PlaySlotAnimationAsDynamicMontage(Animation, TEXT("DefaultSlot"), 0.1f, 0.15f);
		}
		return;
	}

	bPlayingActionAnimation = true;
	GetMesh()->PlayAnimation(Animation, false);

	if (bRestoreLocomotion)
	{
		GetWorldTimerManager().SetTimer(
			AnimationTimerHandle,
			this,
			&AEnemyCharacter::RestoreLocomotionAnimation,
			FMath::Max(0.1f, Animation->GetPlayLength()),
			false);
	}
}

void AEnemyCharacter::RestoreLocomotionAnimation()
{
	if (CurrentState == EEnemyState::Dead || (!LocomotionBlendSpace && !LocomotionAnimation))
	{
		return;
	}

	bPlayingActionAnimation = false;
	UAnimationAsset* Animation = LocomotionBlendSpace ? Cast<UAnimationAsset>(LocomotionBlendSpace) : LocomotionAnimation.Get();
	GetMesh()->PlayAnimation(Animation, true);
}

AMeleeEnemyCharacter::AMeleeEnemyCharacter()
{
	EnemyType = EEnemyType::Melee;
	bUseSingleNodeLocomotion = true;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 88.0f);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MinionMesh(
		TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Meshes/Minion_Lane_Melee_Dawn.Minion_Lane_Melee_Dawn"));
	if (MinionMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(MinionMesh.Object);
		GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -88.0f));
		GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	}

	static ConstructorHelpers::FObjectFinder<UBlendSpace> MinionLocomotion(
		TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee/Blendspaces/IdleToRun_A_Combat.IdleToRun_A_Combat"));
	LocomotionBlendSpace = MinionLocomotion.Object;

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> MinionAttack(
		TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee/Attack_A.Attack_A"));
	AttackAnimation = MinionAttack.Object;

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> MinionHit(
		TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee/HitReact_Front.HitReact_Front"));
	HitAnimation = MinionHit.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> ReactBack(TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee/HitReact_Back"));
	HitBack = ReactBack.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> ReactLeft(TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee/HitReact_Left"));
	HitLeft = ReactLeft.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> ReactRight(TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee/HitReact_Right"));
	HitRight = ReactRight.Object;

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> MinionDeath(
		TEXT("/Game/ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee/Death_A.Death_A"));
	DeathAnimation = MinionDeath.Object;
}

ARangedEnemyCharacter::ARangedEnemyCharacter()
{
	EnemyType = EEnemyType::Ranged;
	bUseSingleNodeLocomotion = true;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> WraithMesh(
		TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Meshes/Wraith.Wraith"));
	if (WraithMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(WraithMesh.Object);
		GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
		GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> WraithLocomotion(
		TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Locomotion_Combat/Idle_Combat.Idle_Combat"));
	LocomotionAnimation = WraithLocomotion.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> WraithMove(
		TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Locomotion_Combat/Jog_Fwd_Combat.Jog_Fwd_Combat"));
	MoveAnimation = WraithMove.Object;

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> WraithAttack(
		TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Fire_A_Slow.Fire_A_Slow"));
	AttackAnimation = WraithAttack.Object;

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> WraithHit(
		TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/HitReact_Front.HitReact_Front"));
	HitAnimation = WraithHit.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> ReactBack(TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/HitReact_Back"));
	HitBack = ReactBack.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> ReactLeft(TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/HitReact_Left"));
	HitLeft = ReactLeft.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> ReactRight(TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/HitReact_Right"));
	HitRight = ReactRight.Object;

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> WraithDeath(
		TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith/Animations/Death_Forward.Death_Forward"));
	DeathAnimation = WraithDeath.Object;
}

bool AEnemyCharacter::IsFrozen() const
{
 return CurrentState != EEnemyState::Dead && GetWorld() && FreezeEnds > GetWorld()->GetTimeSeconds();
}
float AEnemyCharacter::GetSlowMultiplier() const
{
 return GetWorld() && SlowEnds > GetWorld()->GetTimeSeconds() ? 1.f - SlowFraction : 1.f;
}
void AEnemyCharacter::ApplySlow(float Fraction, float Duration)
{
 if (!HasAuthority() || CurrentState == EEnemyState::Dead || !FMath::IsFinite(Duration) || Duration <= 0 || !FMath::IsFinite(Fraction)) return;
 const float Existing = GetSlowMultiplier() < 1.f ? SlowFraction : 0.f;
 SlowFraction = FMath::Max(Existing, FMath::Clamp(Fraction, 0.f, 0.9f));
 SlowEnds = FMath::Max(SlowEnds, double(GetWorld()->GetTimeSeconds() + Duration));
 UpdateCrowdControl();
}
void AEnemyCharacter::ApplyFreeze(float Duration)
{
 if (!HasAuthority() || CurrentState == EEnemyState::Dead || !FMath::IsFinite(Duration) || Duration <= 0) return;
 FreezeEnds = FMath::Max(FreezeEnds, double(GetWorld()->GetTimeSeconds() + Duration));
 UpdateCrowdControl();
}
void AEnemyCharacter::UpdateCrowdControl()
{
 if (CurrentState == EEnemyState::Dead) return;
 const bool bFrozen = IsFrozen();
 if (bFrozen != bWasFrozen)
 {
  bWasFrozen = bFrozen;
  GetMesh()->bPauseAnims = bFrozen;
  if (AAIController* AI = Cast<AAIController>(GetController()))
  {
   if (bFrozen) AI->StopMovement();
   if (AI->BrainComponent)
   {
    if (bFrozen) AI->BrainComponent->PauseLogic(TEXT("Frozen by Frost Nova"));
    else if (!bReturningHome) AI->BrainComponent->ResumeLogic(TEXT("Freeze expired"));
   }
  }
  if (bFrozen && FrozenEffectTemplate)
   FrozenEffect = UGameplayStatics::SpawnEmitterAttached(FrozenEffectTemplate, GetMesh(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
  else if (FrozenEffect) { FrozenEffect->DestroyComponent(); FrozenEffect = nullptr; }
 }
 GetCharacterMovement()->MaxWalkSpeed = bFrozen ? 0.f : (CurrentState == EEnemyState::Chase || CurrentState == EEnemyState::Attack ? ChaseSpeed : PatrolSpeed) * GetSlowMultiplier();
 if (bFrozen) { GetCharacterMovement()->StopMovementImmediately(); ConsumeMovementInputVector(); }
}

bool AEnemyCharacter::IsAllowedFieldTarget(const AActor* Target) const
{
	if (!Target || bReturningHome) return false;
	const ARPGWorldGameMode* Mode = GetWorld()->GetAuthGameMode<ARPGWorldGameMode>();
	if (Mode && Mode->IsSafePosition(Target->GetActorLocation())) return false;
	if (!FieldRegion) return true;
	return Mode && Mode->GetRegionAt(Target->GetActorLocation()) == FieldRegion
		&& FVector::DistSquared2D(Target->GetActorLocation(), SpawnLocation) <= FMath::Square(FieldLeashRadius);
}

void AEnemyCharacter::ReturnHome()
{
	if (!FieldRegion || bReturningHome || CurrentState == EEnemyState::Dead) return;
	bReturningHome = true;
	ReturnStarted = GetWorld()->GetTimeSeconds();
	ClearAITarget();
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
		AI->ClearFocus(EAIFocusPriority::Gameplay);
		if (AI->BrainComponent) AI->BrainComponent->PauseLogic(TEXT("Returning home"));
	}
}

void AEnemyCharacter::UpdateFieldLeash()
{
	if (!FieldRegion || CurrentState == EEnemyState::Dead) return;
	AAIController* AI = Cast<AAIController>(GetController());
	if (!bReturningHome && (FVector::DistSquared2D(GetActorLocation(), SpawnLocation) > FMath::Square(FieldLeashRadius)
		|| !FieldRegion->ContainsPosition(GetActorLocation()) || (GetTargetActor() && !IsAllowedFieldTarget(GetTargetActor()))))
	{
		ReturnHome();
	}
	if (!bReturningHome || IsFrozen()) return;
	// MoveToLocation includes the capsule radius when stop-on-overlap is enabled.
	// The completion radius must cover the distance at which navigation stops.
	constexpr float HomeMoveAcceptanceRadius = 80.f;
	const float HomeCompletionRadius = HomeMoveAcceptanceRadius + GetSimpleCollisionRadius() + 10.f;
	if (FVector::DistSquared2D(GetActorLocation(), SpawnLocation) <= FMath::Square(HomeCompletionRadius)
		|| GetWorld()->GetTimeSeconds() - ReturnStarted > 10.f)
	{
		if (GetWorld()->GetTimeSeconds() - ReturnStarted > 10.f) SetActorLocation(SpawnLocation);
		HealthComponent->Heal(HealthComponent->MaxHealth);
		bReturningHome = false;
		ChangeState(EEnemyState::Idle);
		if (AI && AI->BrainComponent)
		{
			AI->BrainComponent->ResumeLogic(TEXT("Returned home"));
			// The previous target/task is no longer valid after a leash reset.
			AI->BrainComponent->RestartLogic();
		}
	}
	else if (!RequestAIMove(SpawnLocation, HomeMoveAcceptanceRadius)) MoveDirectlyTo(SpawnLocation);
}
