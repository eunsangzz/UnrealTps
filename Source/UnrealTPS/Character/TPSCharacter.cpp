// Copyright Epic Games, Inc. All Rights Reserved.

#include "TPSCharacter.h"
#include "../Components/DuelComponents.h"
#include "../Enemy/DuelBoss.h"
#include "../World/RPGDungeon.h"
#include "../World/RPGSecretPassage.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "TPSLayeredAnimInstance.h"
#include "../World/RPGWorldGameMode.h"
#include "../Components/RPGSkillComponent.h"
#include "../RPG/RPGPlayerState.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../Components/StaminaComponent.h"

#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "../Enemy/EnemyCharacter.h"
#include "UObject/ConstructorHelpers.h"
#include "../Components/HealthComponent.h"
#include "../Components/WeaponComponent.h"
#include "../TPSGameMode.h"
#include "../Weapon/WeaponBase.h"
#include "../Weapon/WeaponData.h"

ATPSCharacter::ATPSCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	Parry=CreateDefaultSubobject<UParryComponent>(TEXT("Parry"));
	Finisher=CreateDefaultSubobject<UCombatFinisherComponent>(TEXT("Finisher"));
	static ConstructorHelpers::FObjectFinder<UParticleSystem> Contact(TEXT("/Game/ParagonAurora/FX/Particles/Abilities/Primary/FX/P_Aurora_Melee_SucessfulImpact"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Strike(TEXT("/Game/RPG/Boss/S_GuardianImpact"));
	ContactEffect = Contact.Object;
	EmberEffect = ConstructorHelpers::FObjectFinder<UParticleSystem>(
		TEXT("/Game/ParagonMinions/FX/Particles/Buffs/Buff_Red/FX/P_Buff_Red_BigSmash_Impact")).Object;
	ContactSound = Strike.Object;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->JumpZVelocity = JumpZVelocity;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.0f;
	GetCharacterMovement()->GroundFriction = 8.0f;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> AuroraMesh(
		TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Meshes/Aurora.Aurora"));
	GetMesh()->SetSkeletalMesh(AuroraMesh.Object);
	LoadSparrow();
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
	GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> IdleAnimationAsset(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Idle.Idle"));
	IdleAnimation = IdleAnimationAsset.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> MoveAnimationAsset(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Jog_Fwd.Jog_Fwd"));
	MoveAnimation = MoveAnimationAsset.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> DeathAnimationAsset(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Death.Death"));
	DeathAnimation = DeathAnimationAsset.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> DodgeAnimationAsset(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Ability_RMB_Fwd.Ability_RMB_Fwd"));
	DodgeAnimation = DodgeAnimationAsset.Object;
	// Clockwise octants, relative to the current pose (forward uses the editable default).
	DirectionalDodges.Add(nullptr);
	for (const TCHAR* Suffix : {TEXT("FwdRight"), TEXT("Right"), TEXT("BwdRight"), TEXT("Bwd"), TEXT("BwdLeft"), TEXT("Left"), TEXT("FwdLeft")})
	{
		const FString Path = FString(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Ability_RMB_")) + Suffix;
		ConstructorHelpers::FObjectFinder<UAnimSequenceBase> DodgeClip(*Path);
		DirectionalDodges.Add(DodgeClip.Object);
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> HeavyAttackAnimationAsset(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Primary_Attack_Slow_D.Primary_Attack_Slow_D"));
	HeavyAttackAnimation = HeavyAttackAnimationAsset.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> ChargeAnimationAsset(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Ability_Q_Targeting.Ability_Q_Targeting"));
	ChargeAnimation = ChargeAnimationAsset.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> AttackA(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Primary_Attack_A.Primary_Attack_A"));
	ComboAnimations.Add(AttackA.Object);
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> AttackB(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Primary_Attack_B.Primary_Attack_B"));
	ComboAnimations.Add(AttackB.Object);
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> AttackC(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Primary_Attack_C.Primary_Attack_C"));
	ComboAnimations.Add(AttackC.Object);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = CameraArmLength;
	CameraBoom->SocketOffset = ShoulderOffset;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->ProbeSize = CameraProbeSize;
	CameraBoom->ProbeChannel = ECC_Camera;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->FieldOfView = DefaultFOV;

	WeaponComponent = CreateDefaultSubobject<UWeaponComponent>(TEXT("WeaponComponent"));
	WeaponComponent->bEquipOnBeginPlay = false;
	HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));
	StaminaComponent = CreateDefaultSubobject<UStaminaComponent>(TEXT("StaminaComponent"));
 SkillComponent = CreateDefaultSubobject<URPGSkillComponent>(TEXT("SkillComponent"));
	DamageFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("DamageFlashLight"));
	DamageFlashLight->SetupAttachment(RootComponent);
	DamageFlashLight->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	DamageFlashLight->SetLightColor(FLinearColor::Red);
	DamageFlashLight->SetIntensity(3500.0f);
	DamageFlashLight->SetAttenuationRadius(300.0f);
	DamageFlashLight->SetVisibility(false);

	DefaultGroundFriction = GetCharacterMovement()->GroundFriction;
	DefaultBrakingDeceleration = GetCharacterMovement()->BrakingDecelerationWalking;

	ConfigureDefaultInput();
}

void ATPSCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
 if (IsInSafeArea() && (SkillComponent->IsCasting() || bMeleeAttacking || bChargingHeavy))
 {
  SkillComponent->CancelSkill();
  StopFire();
  StopHeavyCharge();
  CancelMelee();
 }
 SkillComponent->UpdateSkill(DeltaTime);
 Parry->Update(DeltaTime);
 const bool bSprintMoving = bIsSprinting && !bMeleeAttacking && !bChargingHeavy && !bIsDodging
  && GetCharacterMovement()->IsMovingOnGround() && GetVelocity().SizeSquared2D() > 1.f;
 StaminaComponent->Update(DeltaTime, bSprintMoving, bIsSprinting || bMeleeAttacking || bChargingHeavy || bIsDodging || DuelLocked(), IsDead());
 if (bIsSprinting && StaminaComponent->GetCurrent() <= 0.f) StopSprint();

	UpdateCamera(DeltaTime);
	UpdateRecoil(DeltaTime);
	UpdateAimOffsets();
	UpdateMelee(DeltaTime);
	UpdateLocomotionAnimation();

	if (bIsAiming)
	{
		UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
		if (AnimInstance && (!ActiveAimMontage || !AnimInstance->Montage_IsPlaying(ActiveAimMontage))
			&& !AnimInstance->IsAnyMontagePlaying())
		{
			ApplyAimAnimation();
		}
	}
}

void ATPSCharacter::BeginPlay()
{
	Super::BeginPlay();
	BindProgression();

	RestoreLocomotionAnimation();

	if (WeaponComponent)
	{
		WeaponComponent->OnWeaponFired.AddDynamic(this, &ATPSCharacter::HandleWeaponFired);
		WeaponComponent->OnWeaponReloaded.AddDynamic(this, &ATPSCharacter::HandleWeaponReloaded);
	}

	if (HealthComponent)
	{
		HealthComponent->OnDamaged.AddDynamic(this, &ATPSCharacter::HandleDamaged);
		HealthComponent->OnDeath.AddDynamic(this, &ATPSCharacter::HandleDeath);
	}

}

void ATPSCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		if (ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Subsystem->AddMappingContext(DefaultMappingContext, InputMappingPriority);
			}
		}
	}

	UEnhancedInputComponent* EnhancedInputComponent = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);

	EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ATPSCharacter::Move);
	EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &ATPSCharacter::StopMove);
	EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Canceled, this, &ATPSCharacter::StopMove);
	EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ATPSCharacter::Look);
	EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ATPSCharacter::Jump);
	EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Started, this, &ATPSCharacter::Dodge);
	EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &ATPSCharacter::StartSprint);
	EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &ATPSCharacter::StopSprint);
	EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Started, this, &ATPSCharacter::StartHeavyCharge);
	EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Completed, this, &ATPSCharacter::StopHeavyCharge);
	EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Canceled, this, &ATPSCharacter::StopHeavyCharge);
	EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Canceled, this, &ATPSCharacter::StopFire);
	EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Canceled, this, &ATPSCharacter::StopSprint);
	EnhancedInputComponent->BindAction(ParryAction, ETriggerEvent::Started, this, &ATPSCharacter::StartParry);
	EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this, &ATPSCharacter::StartFire);
	EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Completed, this, &ATPSCharacter::StopFire);
	EnhancedInputComponent->BindAction(FireModeAction, ETriggerEvent::Started, this, &ATPSCharacter::ToggleFireMode);
	EnhancedInputComponent->BindAction(ReloadAction, ETriggerEvent::Started, this, &ATPSCharacter::Reload);
	EnhancedInputComponent->BindAction(RestartAction, ETriggerEvent::Started, this, &ATPSCharacter::RestartCombat);
}

void ATPSCharacter::Move(const FInputActionValue& Value)
{
	if (DuelLocked()) return;
	const FVector2D MovementVector = Value.Get<FVector2D>();

	if (!bCombatActive || IsDead() || SkillComponent->IsCasting() || !Controller || MovementVector.IsNearlyZero())
	{
		return;
	}

	const FRotator ControlRotation = Controller->GetControlRotation();
	const FRotator YawRotation(0.0f, ControlRotation.Yaw, 0.0f);

	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	CachedMoveDirection = (ForwardDirection * MovementVector.Y + RightDirection * MovementVector.X).GetSafeNormal();

	if (bIsDodging || (bMeleeAttacking && !bHeavyAttack && !bArcher))
	{
		return;
	}

	AddMovementInput(ForwardDirection, MovementVector.Y);
	AddMovementInput(RightDirection, MovementVector.X);
}

void ATPSCharacter::StopMove(const FInputActionValue& Value)
{
	CachedMoveDirection = FVector::ZeroVector;
}

void ATPSCharacter::Look(const FInputActionValue& Value)
{
	if (Parry->GetAction()==EDuelAction::Finisher) return;
	const FVector2D LookAxisVector = Value.Get<FVector2D>();

	if (!bCombatActive || IsDead() || !Controller || LookAxisVector.IsNearlyZero())
	{
		return;
	}

	AddControllerYawInput(LookAxisVector.X * MouseSensitivity);
	AddControllerPitchInput(-LookAxisVector.Y * MouseSensitivity);
}

void ATPSCharacter::Dodge()
{
	if (DuelLocked()) return;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!bCombatActive || SkillComponent->IsCasting() || !bCanDodge || bIsDodging || !Movement || !Movement->IsMovingOnGround()
		|| (HealthComponent && HealthComponent->IsDead()))
	{
		return;
	}

	if (!StaminaComponent->Spend(StaminaComponent->DodgeCost)) return;
	FVector DodgeDirection = CachedMoveDirection;
	// Only fresh input during the roll should carry momentum into the next step.
	CachedMoveDirection = FVector::ZeroVector;
	if (DodgeDirection.IsNearlyZero())
	{
		DodgeDirection = GetActorForwardVector();
	}
	DodgeDirection.Z = 0.0f;
	DodgeDirection.Normalize();

	CancelMelee();
	bIsDodging = true;
	PerfectWindowEnd = GetWorld()->GetTimeSeconds() + .16f;
	bCanDodge = false;
	GetWorldTimerManager().ClearTimer(AimClickTimerHandle);
	SetAiming(false);
	StopFire();

	const FVector LocalDodge = GetActorQuat().UnrotateVector(DodgeDirection);
	const int32 Octant = (FMath::RoundToInt(LocalDodge.Rotation().Yaw / 45.f) + 8) % 8;
	UAnimSequenceBase* DodgeClip = !bArcher && DirectionalDodges.IsValidIndex(Octant) ? DirectionalDodges[Octant].Get() : nullptr;
	ConsumeMovementInputVector();
	Movement->StopMovementImmediately();
	Movement->GroundFriction = 0.0f;
	Movement->BrakingDecelerationWalking = 0.0f;
	Movement->Velocity = DodgeDirection * DodgeSpeed;
	if (auto* Mode=GetWorld()->GetAuthGameMode<ARPGWorldGameMode>(); Mode && Mode->Passage())
		Mode->Passage()->OnRoll(this,DodgeDirection);
	Movement->bOrientRotationToMovement = false;

	if (HealthComponent)
	{
		HealthComponent->SetInvulnerable(true);
	}

	// The first 0.6 seconds contain the flip; the source clip has a long recovery tail.
	PlayCharacterAnimation(DodgeClip ? DodgeClip : DodgeAnimation.Get(), false, DodgeAnimationPlayRate);

	GetWorldTimerManager().SetTimer(
		DodgeTimerHandle,
		this,
		&ATPSCharacter::EndDodge,
		DodgeDuration,
		false);
	GetWorldTimerManager().SetTimer(
		DodgeCooldownTimerHandle,
		this,
		&ATPSCharacter::ResetDodgeCooldown,
		DodgeCooldown,
		false);
}

void ATPSCharacter::StartSprint()
{
	if (DuelLocked()) return;
	if (!bCombatActive || IsDead() || SkillComponent->IsCasting() || StaminaComponent->GetCurrent() <= 0.f) return;
	bIsSprinting = true;
	UpdateMeleeMovement();
}

void ATPSCharacter::StopSprint()
{
	bIsSprinting = false;
	UpdateMeleeMovement();
}

void ATPSCharacter::HandleAimClick()
{
	if (!bCombatActive || IsDead())
	{
		return;
	}

	if (GetWorldTimerManager().IsTimerActive(AimClickTimerHandle))
	{
		GetWorldTimerManager().ClearTimer(AimClickTimerHandle);

		if (bIsScoped)
		{
			SetAiming(false);
		}
		else
		{
			SetScoped(true);
		}
		return;
	}

	GetWorldTimerManager().SetTimer(
		AimClickTimerHandle,
		this,
		&ATPSCharacter::ResolveSingleAimClick,
		AimDoubleClickTime,
		false);
}

void ATPSCharacter::ResolveSingleAimClick()
{
	if (!bCombatActive || IsDead())
	{
		return;
	}

	if (bIsAiming)
	{
		SetAiming(false);
	}
	else
	{
		SetAiming(true);
	}
}

bool ATPSCharacter::DuelLocked() const
{
	return Parry->Busy();
}

void ATPSCharacter::StartParry()
{
	if (auto* Mode=GetWorld()->GetAuthGameMode<ARPGWorldGameMode>()) Parry->Start(Mode->GetDuelBoss());
}

void ATPSCharacter::DuelHit(ADuelBoss* Boss, float Power, bool bFinisher)
{
	if (!HasAuthority() || !Boss->Fighting(this)) return;
	const float Attack=GetProgression() ? GetProgression()->AttackPower() : LightAttackDamage;
	TGuardValue<bool> SendingFinisher(bApplyingFinisher,bFinisher);
	TGuardValue<bool> Contact(bMeleeContact,true);
	TGuardValue<bool> Feedback(bImpactPlayed,true);
	const float Applied=Boss->HealthComponent->TakeDamage(Attack*Power,Controller,this);
	if (Applied<=0.f) return;
	CameraImpulse=bFinisher ? 1.45f : .85f;
	ImpactTime=GetWorld()->GetTimeSeconds();
	if (!bFinisher) Boss->RegisterHit(EStaggerHit::Counter);
}

void ATPSCharacter::StartFire()
{
	if (Parry->HandleClick()) return;
	if (auto* Mode=GetWorld()->GetAuthGameMode<ARPGWorldGameMode>())
		if (Finisher->Start(Mode->GetDuelBoss())) return;
	if (IsInSafeArea()) return;
	if (!bCombatActive || IsDead() || bIsDodging || SkillComponent->IsCasting()) return;
	if (GetProgression()) GetProgression()->MarkCombat();
	bLightHeld = true;
	if (!bMeleeAttacking && !bChargingHeavy && !bHeavyHeld && GetCharacterMovement()->IsMovingOnGround())
	{
		BeginMeleeAttack(false);
	}
}

void ATPSCharacter::StopFire()
{
	bLightHeld = false;
	if (WeaponComponent) WeaponComponent->StopFire();
}

void ATPSCharacter::StartHeavyCharge()
{
	if (DuelLocked()) return;
	if (IsInSafeArea()) return;
	if (!bCombatActive || IsDead() || SkillComponent->IsCasting() || bIsDodging || bHeavyHeld || !GetCharacterMovement()->IsMovingOnGround() || !StaminaComponent->CanSpend(StaminaComponent->HeavyCost)) return;
	if (GetProgression()) GetProgression()->MarkCombat();
	bHeavyHeld = true;
	if (bMeleeAttacking || !GetCharacterMovement()->IsMovingOnGround()) return;
	bChargingHeavy = true;
	ChargeElapsed = 0.0f;
	GetWorldTimerManager().ClearTimer(AnimationTimerHandle);
	bPlayingActionAnimation = true;
	if (auto* Animation = Cast<UTPSLayeredAnimInstance>(GetMesh()->GetAnimInstance()))
		Animation->PlaySequence(ChargeAnimation, !bArcher, bArcher ? ChargeAnimation->GetPlayLength() / HeavyChargeTime : 1.f);
	UpdateMeleeMovement();
}

void ATPSCharacter::StopHeavyCharge()
{
	bHeavyHeld = false;
	if (!bChargingHeavy) return;
	bChargingHeavy = false;
	ChargeElapsed = 0.0f;
	RestoreLocomotionAnimation();
	UpdateMeleeMovement();
}

void ATPSCharacter::BeginMeleeAttack(bool bHeavy, int32 Step)
{
	if (DuelLocked()) return;
	if (IsInSafeArea()) { StopHeavyCharge(); return; }
	if (!bCombatActive || IsDead() || bIsDodging || SkillComponent->IsCasting()) return;
	UAnimSequenceBase* Animation = bHeavy ? HeavyAttackAnimation.Get()
		: (ComboAnimations.IsValidIndex(Step) ? ComboAnimations[Step].Get() : nullptr);
	if (!Animation) return;
	if (bHeavy && !StaminaComponent->Spend(StaminaComponent->HeavyCost)) { StopHeavyCharge(); return; }
	if (GetProgression()) GetProgression()->MarkCombat();
	bChargingHeavy = false;
	bMeleeAttacking = true;
	bImpactPlayed = false;
	HitStop = 0.f;
	bHeavyAttack = bHeavy;
	bCheckedEmber = false;
	ComboIndex = Step;
	AttackElapsed = 0.0f;
	AttackDuration = Animation->GetPlayLength() / FMath::Max(0.1f, AttackPlayRate);
	HitActors.Reset();
	AttackFacingYaw = Controller ? Controller->GetControlRotation().Yaw : GetActorRotation().Yaw;
	if (!bHeavy && !bArcher)
	{
		ConsumeMovementInputVector();
		GetCharacterMovement()->StopMovementImmediately();
	}
	PlayCharacterAnimation(Animation, false, AttackPlayRate);
	UpdateMeleeMovement();
}

void ATPSCharacter::UpdateMelee(float DeltaTime)
{
	if (DuelLocked()) return;
	if (!bCombatActive || IsDead() || bIsDodging || SkillComponent->IsCasting()) return;
	if (bChargingHeavy)
	{
		if (Controller)
		{
			const float Yaw = FMath::FixedTurn(GetActorRotation().Yaw, Controller->GetControlRotation().Yaw, 720.f * DeltaTime);
			SetActorRotation(FRotator(0, Yaw, 0));
		}
		ChargeElapsed += DeltaTime;
		if (ChargeElapsed >= HeavyChargeTime) BeginMeleeAttack(true);
		return;
	}
	if (bMeleeAttacking)
	{
		// Commit to the camera heading sampled at attack start by the first contact frame.
		const float Held = FMath::Min(HitStop, DeltaTime);
		DeltaTime -= Held;
		HitStop -= Held;
		if (DeltaTime <= 0) return;
		if (bArcher && Controller) AttackFacingYaw = Controller->GetControlRotation().Yaw;
		const float TurnLeft = AttackDuration * .25f - AttackElapsed;
		if (TurnLeft > 0.f)
		{
			const float Yaw = GetActorRotation().Yaw;
			const float DeltaYaw = FMath::FindDeltaAngleDegrees(Yaw, AttackFacingYaw);
			SetActorRotation(FRotator(0, Yaw + DeltaYaw * FMath::Min(1.f, DeltaTime / TurnLeft), 0));
		}
		const float PreviousElapsed = AttackElapsed;
		AttackElapsed += DeltaTime;
		// Intersect the animation's contact window, including frames that skip over it.
		if (AttackElapsed >= AttackDuration * 0.25f && PreviousElapsed <= AttackDuration * 0.65f)
		{
			if (!bArcher) TraceMeleeHit();
			else if (PreviousElapsed < AttackDuration * .25f) ShootArrow();
		}
		// Damage can synchronously end combat (the final enemy in a wave).
		if (!bCombatActive || IsDead() || !bMeleeAttacking) return;
		if (AttackElapsed < AttackDuration) return;
		const int32 NextStep = bHeavyAttack ? 0 : (ComboIndex + 1) % 3;
		bMeleeAttacking = false;
		if (bHeavyHeld && !bHeavyAttack)
		{
			bHeavyHeld = false;
			StartHeavyCharge();
			return;
		}
		if (bLightHeld && !bHeavyHeld)
		{
			BeginMeleeAttack(false, NextStep);
			return;
		}
		RestoreLocomotionAnimation();
		UpdateMeleeMovement();
	}
	else if (bLightHeld && !bHeavyHeld && GetCharacterMovement()->IsMovingOnGround())
	{
		BeginMeleeAttack(false);
	}
}

void ATPSCharacter::TraceMeleeHit()
{
	const FVector Start = GetActorLocation();
	const FVector End = Start + GetActorForwardVector() * (MeleeReach - MeleeRadius);
	if (bHeavyAttack)
		if (auto* Mode=GetWorld()->GetAuthGameMode<ARPGWorldGameMode>(); Mode && Mode->Passage())
			Mode->Passage()->OnHeavyContact(this, End, MeleeRadius);
	// Finish the direct hits before applying the secondary damage.
	AEnemyCharacter* Primary = nullptr;
	FVector Center = FVector::ZeroVector;
	float BurstDamage = 0;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AuroraMelee), false, this);
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(MeleeRadius), Params);
	for (const FHitResult& Hit : Hits)
	{
		AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Hit.GetActor());
		if (!Enemy || HitActors.Contains(Enemy)) continue;
		const FVector ToEnemy = Enemy->GetActorLocation() - Start;
		if (FVector::DotProduct(GetActorForwardVector(), ToEnemy.GetSafeNormal2D()) < 0.15f) continue;
		FHitResult Obstruction;
		if (GetWorld()->LineTraceSingleByChannel(Obstruction, Start, Enemy->GetActorLocation(), ECC_Visibility, Params)
			&& Obstruction.GetActor() != Enemy) continue;
		HitActors.Add(Enemy);
		const float Attack = GetProgression() ? GetProgression()->GetStat(ERPGStat::Melee) : LightAttackDamage;
        const float Damage = Attack * (bHeavyAttack ? 3.4f : (ComboIndex == 2 ? 1.4f : 1.0f));
		TGuardValue<bool> MeleeScope(bMeleeContact, true);
		const float Before=Enemy->HealthComponent->GetCurrentHealth();
		UGameplayStatics::ApplyDamage(Enemy, Damage, Controller, this, UDamageType::StaticClass());
		if ((bHeavyAttack || ComboIndex==2) && Enemy->HealthComponent->GetCurrentHealth()<Before)
		{
			if (auto* Boss=Cast<ADuelBoss>(Enemy))
				Boss->RegisterHit(bHeavyAttack ? EStaggerHit::Heavy : EStaggerHit::ComboEnd);
			if (bHeavyAttack && !bCheckedEmber)
			{
				bCheckedEmber = true;
				Primary = Enemy;
				Center = Hit.bStartPenetrating ? Start + ToEnemy : FVector(Hit.ImpactPoint);
				BurstDamage = Attack;
			}
		}
		if (!bCombatActive || IsDead()) return;
	}
	if (Primary) TryEmberBurst(Center, Primary, BurstDamage);
}

void ATPSCharacter::TryEmberBurst(const FVector& Center, AEnemyCharacter* Primary, float Attack)
{
	const double Now = GetWorld()->GetTimeSeconds();
	auto* Progression = GetProgression();
	if (!HasAuthority() || Now < EmberReady || !Progression || IsInSafeArea()
		|| !Progression->HasSpecial(ERPGSpecialOption::EmberBurst)) return;
	EmberReady = Now + 5.0;
	Progression->Notify(TEXT("화염 폭발  ·  반경 3m"), ERPGGrade::Epic);
	if (EmberEffect && GetNetMode() != NM_DedicatedServer)
		UGameplayStatics::SpawnEmitterAtLocation(this, EmberEffect, Center, FRotator::ZeroRotator, FVector(1.f));

	constexpr float Radius = 300.f;
	TArray<FHitResult> Hits;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EmberBurst), false, this);
	GetWorld()->SweepMultiByObjectType(Hits, Center, Center, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Query);
	TSet<AEnemyCharacter*> Seen;
	Query.AddIgnoredActor(Primary);
	for (const auto& Hit : Hits)
	{
		auto* Enemy = Cast<AEnemyCharacter>(Hit.GetActor());
		if (!Enemy || Seen.Contains(Enemy) || Enemy->HealthComponent->IsDead()
			|| Enemy->HealthComponent->IsInvulnerable() || Enemy->IsReturningHome()) continue;
		Seen.Add(Enemy);
		if (Enemy != Primary)
		{
			const FVector Target = Enemy->GetActorLocation();
			if (FVector::DistSquared(Center, Target) > FMath::Square(Radius)) continue;
			FCollisionQueryParams Sight(Query);
			Sight.AddIgnoredActor(Enemy);
			if (GetWorld()->LineTraceTestByChannel(Center, Target, ECC_Visibility, Sight)) continue;
		}
		UGameplayStatics::ApplyDamage(Enemy, Attack, Controller, this, UDamageType::StaticClass());
		if (!bCombatActive || IsDead()) break;
	}
}

void ATPSCharacter::UpdateMeleeMovement()
{
	if (IsDead() || !bCombatActive || bIsDodging) return;
	if (DuelLocked())
	{
		GetCharacterMovement()->bOrientRotationToMovement=false;
		GetCharacterMovement()->MaxWalkSpeed=0;
		return;
	}
	GetCharacterMovement()->bOrientRotationToMovement = !bMeleeAttacking && !bChargingHeavy;
	GetCharacterMovement()->MaxWalkSpeed = bMeleeAttacking && !bHeavyAttack && !bArcher ? 0.0f
		: (bChargingHeavy || IsHeavyAttacking() || (bArcher && bMeleeAttacking) ? WalkSpeed * 0.35f : bIsAiming ? AimWalkSpeed : (bIsSprinting ? SprintSpeed : WalkSpeed)) * EquipmentMovementMultiplier();
}

void ATPSCharacter::CancelMelee()
{
	bLightHeld = false;
	bHeavyHeld = false;
	bChargingHeavy = false;
	bMeleeAttacking = false;
	bHeavyAttack = false;
	ChargeElapsed = 0.0f;
	ComboIndex = 0;
	HitActors.Reset();
	GetWorldTimerManager().ClearTimer(AnimationTimerHandle);
	RestoreLocomotionAnimation();
	UpdateMeleeMovement();
}

void ATPSCharacter::ToggleFireMode()
{
	if (bCombatActive && !IsDead() && WeaponComponent)
	{
		WeaponComponent->ToggleFireMode();
	}
}

void ATPSCharacter::Reload()
{
	if (bCombatActive && !IsDead() && WeaponComponent)
	{
		WeaponComponent->Reload();
	}
}

void ATPSCharacter::RestartCombat()
{
	if (ARPGWorldGameMode* Mode = GetWorld()->GetAuthGameMode<ARPGWorldGameMode>()) { Mode->RespawnInTown(Controller); return; }
	if (ATPSGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSGameMode>() : nullptr)
	{
		GameMode->RestartCombat();
	}
}

void ATPSCharacter::HandleWeaponFired()
{
	ApplyRecoil();

	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		if (FireMontage && !GetMesh()->GetSingleNodeInstance())
		{
			AnimInstance->Montage_Play(FireMontage);
			return;
		}
	}

	PlayCharacterAnimation(FireAnimation, true);
}

void ATPSCharacter::HandleDamaged(
	UHealthComponent* Component,
	float DamageAmount,
	AController* InstigatedBy,
	AActor* DamageCauser)
{
	StartDamageFlash();
}

void ATPSCharacter::HandleDeath(
	UHealthComponent* Component,
	AController* InstigatedBy,
	AActor* DamageCauser)
{
	Parry->Reset();
	SkillComponent->ClearPersistentEffects();
	EndPerfectDodge();
	SkillComponent->CancelSkill();
	CancelMelee();
	GetWorldTimerManager().ClearTimer(DodgeTimerHandle);
	GetWorldTimerManager().ClearTimer(DodgeCooldownTimerHandle);
	GetWorldTimerManager().ClearTimer(AimClickTimerHandle);
	GetWorldTimerManager().ClearTimer(DamageFlashTimerHandle);
	GetWorldTimerManager().ClearTimer(AnimationTimerHandle);

	StopFire();
	bIsDodging = false;
	bCanDodge = false;
	bIsSprinting = false;
	bIsAiming = false;
	bIsScoped = false;
	ActiveAimMontage = nullptr;

	ApplyScopedVisibility();
	EndDamageFlash();

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlayDeathAnimation();

	if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		PlayerController->SetIgnoreMoveInput(true);
		PlayerController->SetIgnoreLookInput(true);
	}

	if (CameraBoom && FollowCamera)
	{
		CameraBoom->TargetArmLength = CameraArmLength;
		CameraBoom->SocketOffset = ShoulderOffset;
		FollowCamera->SetFieldOfView(DefaultFOV);
	}
}

void ATPSCharacter::HandleWeaponReloaded()
{
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		if (ReloadAnimation && !GetMesh()->GetSingleNodeInstance())
		{
			AnimInstance->PlaySlotAnimationAsDynamicMontage(
				ReloadAnimation,
				TEXT("DefaultSlot"),
				0.15f,
				0.2f);
			return;
		}
	}

	PlayCharacterAnimation(ReloadAnimation, true);
}

void ATPSCharacter::Jump()
{
	if (DuelLocked()) return;
	if (!bCombatActive || IsDead() || SkillComponent->IsCasting())
	{
		return;
	}

	Super::Jump();
}

bool ATPSCharacter::IsDead() const
{
	return HealthComponent && HealthComponent->IsDead();
}

void ATPSCharacter::HandleCombatEnded()
{
	Parry->Reset();
	SkillComponent->ClearPersistentEffects();
	EndPerfectDodge();
 SkillComponent->CancelSkill();
	CancelMelee();
	if (HealthComponent) HealthComponent->SetInvulnerable(false);
	GetWorldTimerManager().ClearTimer(DodgeTimerHandle);
	GetWorldTimerManager().ClearTimer(DodgeCooldownTimerHandle);
	GetWorldTimerManager().ClearTimer(AimClickTimerHandle);
	GetWorldTimerManager().ClearTimer(AnimationTimerHandle);
	StopFire();
	bIsDodging = false;
	bIsSprinting = false;

	if (!IsDead())
	{
		SetAiming(false);
	}

	bCombatActive = false;
	bCanDodge = false;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}

	if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		PlayerController->SetIgnoreMoveInput(true);
		PlayerController->SetIgnoreLookInput(true);
	}
}

void ATPSCharacter::SetAiming(bool bNewAiming)
{
	if (!bCombatActive || IsDead())
	{
		return;
	}

	bIsAiming = bNewAiming;

	if (!bIsAiming)
	{
		bIsScoped = false;
	}

	ApplyAimingState();
	ApplyScopedVisibility();
	ApplyAimAnimation();
}

void ATPSCharacter::SetScoped(bool bNewScoped)
{
	if (!bCombatActive || IsDead())
	{
		return;
	}

	bIsScoped = bNewScoped;

	if (bIsScoped)
	{
		bIsAiming = true;
	}

	ApplyAimingState();
	ApplyScopedVisibility();
	ApplyAimAnimation();
}

void ATPSCharacter::ConfigureDefaultInput()
{
	MoveAction = CreateDefaultSubobject<UInputAction>(TEXT("IA_Move"));
	MoveAction->ValueType = EInputActionValueType::Axis2D;
	MoveAction->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;

	LookAction = CreateDefaultSubobject<UInputAction>(TEXT("IA_Look"));
	LookAction->ValueType = EInputActionValueType::Axis2D;

	JumpAction = CreateDefaultSubobject<UInputAction>(TEXT("IA_Jump"));
	JumpAction->ValueType = EInputActionValueType::Boolean;

	DodgeAction = CreateDefaultSubobject<UInputAction>(TEXT("IA_Dodge"));
	DodgeAction->ValueType = EInputActionValueType::Boolean;

	SprintAction = CreateDefaultSubobject<UInputAction>(TEXT("IA_Sprint"));
	SprintAction->ValueType = EInputActionValueType::Boolean;

	AimAction = CreateDefaultSubobject<UInputAction>(TEXT("IA_Aim"));
	AimAction->ValueType = EInputActionValueType::Boolean;

	FireAction = CreateDefaultSubobject<UInputAction>(TEXT("IA_Fire"));
	FireAction->ValueType = EInputActionValueType::Boolean;

	ReloadAction = CreateDefaultSubobject<UInputAction>(TEXT("IA_Reload"));
	ReloadAction->ValueType = EInputActionValueType::Boolean;

	FireModeAction = CreateDefaultSubobject<UInputAction>(TEXT("IA_FireMode"));
	FireModeAction->ValueType = EInputActionValueType::Boolean;

	RestartAction = CreateDefaultSubobject<UInputAction>(TEXT("IA_Restart"));
	RestartAction->ValueType = EInputActionValueType::Boolean;

	DefaultMappingContext = CreateDefaultSubobject<UInputMappingContext>(TEXT("IMC_Default"));

	UInputModifierSwizzleAxis* MoveSwizzle = CreateDefaultSubobject<UInputModifierSwizzleAxis>(TEXT("MoveSwizzle"));
	MoveSwizzle->Order = EInputAxisSwizzle::YXZ;

	UInputModifierNegate* MoveNegate = CreateDefaultSubobject<UInputModifierNegate>(TEXT("MoveNegate"));
	MoveNegate->bX = true;
	MoveNegate->bY = false;
	MoveNegate->bZ = false;

	UInputModifierNegate* MoveSwizzledNegate = CreateDefaultSubobject<UInputModifierNegate>(TEXT("MoveSwizzledNegate"));
	MoveSwizzledNegate->bX = false;
	MoveSwizzledNegate->bY = true;
	MoveSwizzledNegate->bZ = false;

	FEnhancedActionKeyMapping& MoveForward = DefaultMappingContext->MapKey(MoveAction, EKeys::W);
	MoveForward.Modifiers.Add(MoveSwizzle);

	FEnhancedActionKeyMapping& MoveBackward = DefaultMappingContext->MapKey(MoveAction, EKeys::S);
	MoveBackward.Modifiers.Add(MoveSwizzle);
	MoveBackward.Modifiers.Add(MoveSwizzledNegate);

	FEnhancedActionKeyMapping& MoveLeft = DefaultMappingContext->MapKey(MoveAction, EKeys::A);
	MoveLeft.Modifiers.Add(MoveNegate);

	DefaultMappingContext->MapKey(MoveAction, EKeys::D);
	DefaultMappingContext->MapKey(LookAction, EKeys::Mouse2D);
	ParryAction = CreateDefaultSubobject<UInputAction>(TEXT("IA_Parry"));
	ParryAction->ValueType = EInputActionValueType::Boolean;
	DefaultMappingContext->MapKey(ParryAction, EKeys::E);
	DefaultMappingContext->MapKey(DodgeAction, EKeys::SpaceBar);
	DefaultMappingContext->MapKey(SprintAction, EKeys::LeftShift);
	DefaultMappingContext->MapKey(AimAction, EKeys::RightMouseButton);
	DefaultMappingContext->MapKey(FireAction, EKeys::LeftMouseButton);
	DefaultMappingContext->MapKey(RestartAction, EKeys::Enter);
}

void ATPSCharacter::UpdateCamera(float DeltaTime)
{
	if (!FollowCamera || !CameraBoom)
	{
		return;
	}

	const auto* Dungeon=GetWorld()->GetAuthGameMode<ARPGDungeonMode>();
	const bool BossRoom=Dungeon && Dungeon->InCombat() && Dungeon->GetDuelBoss();
	const float TargetArmLength = bIsScoped ? 0.0f : CameraArmLength+(BossRoom ? 155.f : 0.f);
	const FVector TargetOffset = bIsScoped ? ScopeCameraOffset : ShoulderOffset+FVector(0,0,BossRoom ? 58 : 0);
	const float TargetFOV = bIsScoped ? ScopeFOV : (bIsAiming ? AimFOV : DefaultFOV);

	CameraBoom->TargetArmLength = FMath::FInterpTo(
		CameraBoom->TargetArmLength,
		TargetArmLength,
		DeltaTime,
		AimTransitionSpeed);
	CameraBoom->SocketOffset = FMath::VInterpTo(
		CameraBoom->SocketOffset,
		TargetOffset,
		DeltaTime,
		AimTransitionSpeed);
	FollowCamera->SetFieldOfView(FMath::FInterpTo(
		FollowCamera->FieldOfView,
		TargetFOV,
		DeltaTime,
		AimTransitionSpeed));
}

void ATPSCharacter::UpdateRecoil(float DeltaTime)
{
	if (!Controller || (FMath::IsNearlyZero(RecoilPitchOffset) && FMath::IsNearlyZero(RecoilYawOffset)))
	{
		return;
	}

	const float NewPitchOffset = FMath::FInterpTo(RecoilPitchOffset, 0.0f, DeltaTime, RecoilRecoverySpeed);
	const float NewYawOffset = FMath::FInterpTo(RecoilYawOffset, 0.0f, DeltaTime, RecoilRecoverySpeed);

	AddControllerPitchInput(RecoilPitchOffset - NewPitchOffset);
	AddControllerYawInput(NewYawOffset - RecoilYawOffset);

	RecoilPitchOffset = NewPitchOffset;
	RecoilYawOffset = NewYawOffset;
}

void ATPSCharacter::ApplyRecoil()
{
	if (!Controller)
	{
		return;
	}

	const float AimScale = bIsScoped ? 0.55f : (bIsAiming ? 0.75f : 1.0f);
	const UWeaponData* WeaponData = WeaponComponent && WeaponComponent->CurrentWeapon
		? WeaponComponent->CurrentWeapon->GetWeaponData()
		: nullptr;
	const float RecoilPitch = WeaponData ? WeaponData->RecoilPitch : 1.0f;
	const float RecoilYaw = WeaponData ? WeaponData->RecoilYaw : 0.35f;
	const float PitchKick = RecoilPitch * AimScale;
	const float YawKick = FMath::FRandRange(-RecoilYaw, RecoilYaw) * AimScale;

	AddControllerPitchInput(-PitchKick);
	AddControllerYawInput(YawKick);
	RecoilPitchOffset += PitchKick;
	RecoilYawOffset += YawKick;
}

void ATPSCharacter::StartDamageFlash()
{
	DamageFlashAlpha = 0.45f;
	SetDamageMaterialParameters(FLinearColor::Red, 1.0f);
	DamageFlashLight->SetVisibility(true);

	GetWorldTimerManager().SetTimer(
		DamageFlashTimerHandle,
		this,
		&ATPSCharacter::EndDamageFlash,
		DamageFlashDuration,
		false);
}

void ATPSCharacter::EndDamageFlash()
{
	DamageFlashAlpha = 0.0f;
	SetDamageMaterialParameters(FLinearColor::White, 0.0f);
	DamageFlashLight->SetVisibility(false);
}

void ATPSCharacter::SetDamageMaterialParameters(const FLinearColor& Color, float Strength)
{
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	if (!CharacterMesh)
	{
		return;
	}

	if (DamageMaterials.IsEmpty())
	{
		for (int32 MaterialIndex = 0; MaterialIndex < CharacterMesh->GetNumMaterials(); ++MaterialIndex)
		{
			if (UMaterialInstanceDynamic* Material = CharacterMesh->CreateAndSetMaterialInstanceDynamic(MaterialIndex))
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

void ATPSCharacter::PlayDeathAnimation()
{
	if (!DeathAnimation)
	{
		return;
	}

	if (Cast<UTPSLayeredAnimInstance>(GetMesh()->GetAnimInstance()) || GetMesh()->GetSingleNodeInstance())
	{
		PlayCharacterAnimation(DeathAnimation, false);
		return;
	}

	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->StopAllMontages(0.05f);
		AnimInstance->PlaySlotAnimationAsDynamicMontage(
			DeathAnimation,
			TEXT("DefaultSlot"),
			0.05f,
			0.2f);
	}
}

void ATPSCharacter::PlayCharacterAnimation(UAnimationAsset* Animation, bool bRestoreLocomotion, float PlayRate)
{
	if (!Animation)
	{
		return;
	}

	bPlayingActionAnimation = true;
	GetWorldTimerManager().ClearTimer(AnimationTimerHandle);
	if (!Cast<UTPSLayeredAnimInstance>(GetMesh()->GetAnimInstance()))
		GetMesh()->SetAnimInstanceClass(UTPSLayeredAnimInstance::StaticClass());
	if (auto* Instance = Cast<UTPSLayeredAnimInstance>(GetMesh()->GetAnimInstance()))
		Instance->PlaySequence(Cast<UAnimSequenceBase>(Animation), false, PlayRate, true, bIsDodging ? .06f : .1f);

	if (bRestoreLocomotion)
	{
		GetWorldTimerManager().SetTimer(
			AnimationTimerHandle,
			this,
			&ATPSCharacter::RestoreLocomotionAnimation,
			FMath::Max(0.1f, Animation->GetPlayLength() / FMath::Max(0.1f, PlayRate)),
			false);
	}
}

void ATPSCharacter::RestoreLocomotionAnimation()
{
	bPlayingActionAnimation = false;
	UpdateLocomotionAnimation();
}

void ATPSCharacter::UpdateLocomotionAnimation()
{
	if (DuelLocked() || bPlayingActionAnimation || IsDead())
	{
		return;
	}

	UAnimationAsset* DesiredAnimation = GetVelocity().SizeSquared2D() > FMath::Square(20.0f)
		? MoveAnimation.Get()
		: IdleAnimation.Get();
	if (!DesiredAnimation)
	{
		return;
	}

	if (!Cast<UTPSLayeredAnimInstance>(GetMesh()->GetAnimInstance()))
		GetMesh()->SetAnimInstanceClass(UTPSLayeredAnimInstance::StaticClass());
	if (auto* Instance = Cast<UTPSLayeredAnimInstance>(GetMesh()->GetAnimInstance()))
	{
		if (DesiredAnimation == MoveAnimation)
			Instance->PlayJog(MoveAnimation, GetActorQuat().UnrotateVector(GetVelocity()), FMath::Clamp(GetVelocity().Size2D() / WalkSpeed, .35f, 1.8f));
		else
			Instance->PlaySequence(IdleAnimation, true, 1.f, false);
	}
}

void ATPSCharacter::ApplyScopedVisibility()
{
	if (USkeletalMeshComponent* CharacterMesh = GetMesh())
	{
		CharacterMesh->SetOwnerNoSee(bIsScoped);
	}

	if (WeaponComponent && WeaponComponent->CurrentWeapon && WeaponComponent->CurrentWeapon->WeaponMesh)
	{
		WeaponComponent->CurrentWeapon->WeaponMesh->SetOwnerNoSee(bIsScoped);
	}
}

void ATPSCharacter::ApplyAimingState()
{
	if (bIsAiming)
	{
		bUseControllerRotationYaw = true;
		GetCharacterMovement()->bOrientRotationToMovement = false;
		GetCharacterMovement()->MaxWalkSpeed = AimWalkSpeed * EquipmentMovementMultiplier();
	}
	else
	{
		bUseControllerRotationYaw = false;
		GetCharacterMovement()->bOrientRotationToMovement = true;
		GetCharacterMovement()->MaxWalkSpeed = (bIsSprinting ? SprintSpeed : WalkSpeed) * EquipmentMovementMultiplier();
	}
}

void ATPSCharacter::EndDodge()
{
	bIsDodging = false;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->GroundFriction = DefaultGroundFriction;
		Movement->BrakingDecelerationWalking = DefaultBrakingDeceleration;
		Movement->bOrientRotationToMovement = true;
		Movement->MaxWalkSpeed = (bIsSprinting ? SprintSpeed : WalkSpeed) * EquipmentMovementMultiplier();
		// Keep only momentum along held input, never re-launch after hitting a wall.
		const float Carry = FMath::Clamp(float(FVector::DotProduct(Movement->Velocity, CachedMoveDirection)), 0.f, Movement->MaxWalkSpeed);
		Movement->Velocity = CachedMoveDirection * Carry + FVector(0, 0, Movement->Velocity.Z);
	}
	RestoreLocomotionAnimation();

	if (HealthComponent)
	{
		HealthComponent->SetInvulnerable(false);
	}
}

void ATPSCharacter::ResetDodgeCooldown()
{
	bCanDodge = true;
}

void ATPSCharacter::UpdateAimOffsets()
{
	if (!Controller)
	{
		AimYaw = 0.0f;
		AimPitch = 0.0f;
		return;
	}

	const FRotator ControlRotation = Controller->GetControlRotation();
	const FRotator ActorRotation = GetActorRotation();
	const FRotator DeltaRotation = (ControlRotation - ActorRotation).GetNormalized();

	AimYaw = DeltaRotation.Yaw;
	AimPitch = DeltaRotation.Pitch;
}

void ATPSCharacter::ApplyAimAnimation()
{
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (!AnimInstance || !AimLoopAnimation)
	{
		return;
	}

	if (bIsAiming)
	{
		if (!ActiveAimMontage || !AnimInstance->Montage_IsPlaying(ActiveAimMontage))
		{
			ActiveAimMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(
				AimLoopAnimation,
				TEXT("DefaultSlot"),
				0.2f,
				0.2f,
				1.0f,
				100);
		}
	}
	else if (ActiveAimMontage)
	{
		AnimInstance->Montage_Stop(0.2f, ActiveAimMontage);
		ActiveAimMontage = nullptr;
	}
}

URPGProgressionComponent* ATPSCharacter::GetProgression() const
{
 const ARPGPlayerState* State = GetPlayerState<ARPGPlayerState>();
 return State ? State->Progression.Get() : nullptr;
}
void ATPSCharacter::PossessedBy(AController* NewController)
{
 Super::PossessedBy(NewController);
 BindProgression();
}
void ATPSCharacter::BindProgression()
{
 if (URPGProgressionComponent* Progression = GetProgression())
 {
  Progression->OnProgressionChanged.AddUniqueDynamic(this, &ATPSCharacter::ApplyProgression);
  ApplyProgression();
 }
}
void ATPSCharacter::ApplyProgression()
{
 if (URPGProgressionComponent* Progression = GetProgression())
 {
  const bool bSwapping = IsArcher() != Progression->GetProfileView().bArcher;
  ApplyClass(Progression->GetProfileView().bArcher);
  UpdateMeleeMovement();
  HealthComponent->SetMaxHealth(Progression->GetStat(ERPGStat::Health), bSwapping);
  StaminaComponent->SetMaximum(Progression->GetStat(ERPGStat::Stamina), IsDead());
 }
}
void ATPSCharacter::PrepareForStatsMenu()
{
 SkillComponent->CancelSkill();
 StopFire();
 StopSprint();
 StopHeavyCharge();
 CancelMelee();
 StopJumping();
 if (bIsDodging) { GetWorldTimerManager().ClearTimer(DodgeTimerHandle); EndDodge(); }
 GetWorldTimerManager().ClearTimer(AimClickTimerHandle);
 SetAiming(false);
 CachedMoveDirection = FVector::ZeroVector;
 ConsumeMovementInputVector();
 GetCharacterMovement()->StopMovementImmediately();
}

bool ATPSCharacter::CanStartSkill() const
{
 return !DuelLocked() && !IsInSafeArea() && bCombatActive && !IsDead() && !bMeleeAttacking && !bChargingHeavy && !bIsDodging
  && !SkillComponent->IsCasting() && GetCharacterMovement()->IsMovingOnGround();
}

bool ATPSCharacter::IsInSafeArea() const
{
 const ARPGWorldGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ARPGWorldGameMode>() : nullptr;
 return Mode && Mode->IsSafePosition(GetActorLocation());
}

float ATPSCharacter::EquipmentMovementMultiplier() const
{
 return 1.f + (GetProgression() ? GetProgression()->GetEquipmentBonus(ERPGEquipmentSlot::Boots) : 0.f);
}
