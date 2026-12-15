// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "TPSCharacter.generated.h"

class UCameraComponent;
class URPGProgressionComponent;
class UStaminaComponent;
class URPGSkillComponent;
class UHealthComponent;
class UAnimationAsset;
class UAnimMontage;
class UAnimSequenceBase;
class UInputAction;
class UInputMappingContext;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UWeaponComponent;
class USpringArmComponent;
class UWeaponData;

USTRUCT()
struct FSparrowLoadout
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<USkeletalMesh> Mesh;
	UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Outfit;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Idle;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Jog;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Back;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Left;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Right;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Dodge;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Death;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Draw;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Release;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Volley;
	UPROPERTY() TObjectPtr<class UParticleSystem> Spark;
	UPROPERTY() TObjectPtr<class UParticleSystem> Burst;
	UPROPERTY() TArray<TObjectPtr<UAnimSequenceBase>> Shots;
	void ApplyOutfit(USkeletalMeshComponent* Body) const;
};

UCLASS()
class UNREALTPS_API ATPSCharacter : public ACharacter
{
	GENERATED_BODY()
	friend class FGuardianCombatProbe;
	friend class UParryComponent;
	friend class UCombatFinisherComponent;
	friend class FGuardianDuelTest;
	friend class FGuardianDuelView;
	friend class FDungeonJourneyStep;
	friend class FSecretCaveStep;
	void StartParry();
	void DuelHit(class ADuelBoss* Boss, float Power, bool bFinisher);
	UPROPERTY() TObjectPtr<UInputAction> ParryAction;

public:
	ATPSCharacter();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Duel") TObjectPtr<class UParryComponent> Parry;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Duel") TObjectPtr<class UCombatFinisherComponent> Finisher;
	bool DuelLocked() const;
	bool IsArcher() const { return bArcher; }
	UAnimSequenceBase* GetIdleClip() const { return IdleAnimation.Get(); }
	const FSparrowLoadout& ArcherClips() const { return Sparrow; }
	bool IsApplyingFinisher() const { return bApplyingFinisher; }
	struct FHitNumber
	{
		FVector Position;
		float Amount;
		float Time;
		bool bFinisher;
		bool bMelee;
	};
	const TArray<FHitNumber>& GetHitNumbers() const { return HitNumbers; }
	void ConfirmImpact(class AEnemyCharacter* Enemy, float AppliedDamage);
	void TryPerfectDodge();
	bool ShowPerfectDodge() const;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
 virtual void PossessedBy(AController* NewController) override;
 UFUNCTION(BlueprintPure, Category="RPG") URPGProgressionComponent* GetProgression() const;
 UFUNCTION(BlueprintPure, Category="RPG") UStaminaComponent* GetStamina() const { return StaminaComponent; }
 void PrepareForStatsMenu();
 bool CanStartSkill() const;
 bool IsInSafeArea() const;
 UFUNCTION(BlueprintPure, Category="RPG|Skills") URPGSkillComponent* GetSkills() const { return SkillComponent; }
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="RPG|Skills") TObjectPtr<URPGSkillComponent> SkillComponent;
 UFUNCTION() void ApplyProgression();
 float EquipmentMovementMultiplier() const;
 void BindProgression();
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="RPG") TObjectPtr<UStaminaComponent> StaminaComponent;

	UFUNCTION(BlueprintPure, Category = "Melee")
	int32 GetComboStep() const { return bMeleeAttacking && !bHeavyAttack ? ComboIndex + 1 : 0; }
	UFUNCTION(BlueprintPure, Category = "Melee")
	float GetChargePercent() const { return bChargingHeavy ? FMath::Clamp(ChargeElapsed / HeavyChargeTime, 0.0f, 1.0f) : 0.0f; }
	bool IsRolling() const { return bIsDodging; }
	UFUNCTION(BlueprintPure, Category = "Melee")
	bool IsChargingHeavy() const { return bChargingHeavy; }
	UFUNCTION(BlueprintPure, Category = "Melee")
	bool IsHeavyAttacking() const { return bMeleeAttacking && bHeavyAttack; }

	virtual void Tick(float DeltaTime) override;
	virtual void Jump() override;

	UFUNCTION(BlueprintCallable, Category = "Camera")
	void SetAiming(bool bNewAiming);

	UFUNCTION(BlueprintCallable, Category = "Camera")
	void SetScoped(bool bNewScoped);

	UFUNCTION(BlueprintPure, Category = "Aiming")
	bool IsAiming() const { return bIsAiming; }

	UFUNCTION(BlueprintPure, Category = "Aiming")
	float GetAimYaw() const { return AimYaw; }

	UFUNCTION(BlueprintPure, Category = "Aiming")
	float GetAimPitch() const { return AimPitch; }

	UFUNCTION(BlueprintPure, Category = "Damage")
	float GetDamageFlashAlpha() const { return DamageFlashAlpha; }

	UFUNCTION(BlueprintPure, Category = "UI")
	UHealthComponent* GetHealthComponent() const { return HealthComponent; }

	UFUNCTION(BlueprintPure, Category = "UI")
	UWeaponComponent* GetWeaponComponent() const { return WeaponComponent; }

	UFUNCTION(BlueprintPure, Category = "Health")
	bool IsDead() const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void HandleCombatEnded();

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	void Move(const FInputActionValue& Value);
	void StopMove(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void Dodge();
	void StartSprint();
	void StopSprint();
	void HandleAimClick();
	void ResolveSingleAimClick();
	void StartFire();
	void StopFire();
	void ToggleFireMode();
	void Reload();
	void RestartCombat();

	UFUNCTION()
	void HandleWeaponFired();

	UFUNCTION()
	void HandleWeaponReloaded();

	UFUNCTION()
	void HandleDamaged(UHealthComponent* Component, float DamageAmount, AController* InstigatedBy, AActor* DamageCauser);

	UFUNCTION()
	void HandleDeath(UHealthComponent* Component, AController* InstigatedBy, AActor* DamageCauser);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<UWeaponComponent> WeaponComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Health")
	TObjectPtr<UHealthComponent> HealthComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
	TObjectPtr<UPointLightComponent> DamageFlashLight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	float DefaultFOV = 90.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	float AimFOV = 65.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	float ScopeFOV = 35.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	float MouseSensitivity = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	float CameraArmLength = 350.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	FVector ShoulderOffset = FVector(0.0f, 75.0f, 60.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	FVector ScopeCameraOffset = FVector(10.0f, 0.0f, 70.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "1.0"))
	float AimTransitionSpeed = 14.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Recoil", meta = (ClampMin = "0.1"))
	float RecoilRecoverySpeed = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	float CameraProbeSize = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	float WalkSpeed = 420.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	float SprintSpeed = 720.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	float AimWalkSpeed = 260.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	float JumpZVelocity = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "100.0"))
	float DodgeSpeed = 1200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.05"))
	float DodgeDuration = 0.45f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.0"))
	float DodgeCooldown = 0.75f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.1"))
	float DodgeAnimationPlayRate = 1.35f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Aiming")
	float AimYaw = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Aiming")
	float AimPitch = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> DodgeAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ReloadAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FireModeAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> RestartAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	int32 InputMappingPriority = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (ClampMin = "0.1", ClampMax = "0.5"))
	float AimDoubleClickTime = 0.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimMontage> FireMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> FireAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> IdleAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> MoveAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> ReloadAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> AimLoopAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> DodgeAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> DeathAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.01"))
	float DamageFlashDuration = 0.2f;

private:
	friend class FArcherStep;
	friend class ASparrowArrow;
	UPROPERTY() FSparrowLoadout Sparrow;
	bool bArcher = false;
	void LoadSparrow();
	void ApplyClass(bool bUseArcher);
	void ShootArrow();
	UPROPERTY() TArray<TObjectPtr<UAnimSequenceBase>> DirectionalDodges;
	float AttackFacingYaw = 0.f;
	void StartHeavyCharge();
	void StopHeavyCharge();
	void BeginMeleeAttack(bool bHeavy, int32 Step = 0);
	void UpdateMelee(float DeltaTime);
	void TraceMeleeHit();
	void TryEmberBurst(const FVector& Center, AEnemyCharacter* Primary, float Attack);
	UPROPERTY() TObjectPtr<class UParticleSystem> EmberEffect;
	double EmberReady = 0;
	double RefluxReady = 0;
	bool bCheckedEmber = false;
	friend class FRPGSpecialTest;
	void CancelMelee();
	void UpdateMeleeMovement();

	UPROPERTY(EditDefaultsOnly, Category = "Melee|Animation")
	TArray<TObjectPtr<UAnimSequenceBase>> ComboAnimations;
	UPROPERTY(EditDefaultsOnly, Category = "Melee|Animation")
	TObjectPtr<UAnimSequenceBase> HeavyAttackAnimation;
	UPROPERTY(EditDefaultsOnly, Category = "Melee|Animation")
	TObjectPtr<UAnimSequenceBase> ChargeAnimation;
	UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "0.1"))
	float HeavyChargeTime = 0.8f;
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	float LightAttackDamage = 25.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	float HeavyAttackDamage = 85.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	float MeleeReach = 180.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	float MeleeRadius = 65.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "0.1"))
	float AttackPlayRate = 1.15f;
	TSet<TWeakObjectPtr<AActor>> HitActors;
	float AttackElapsed = 0.0f;
	float AttackDuration = 0.0f;
	float ChargeElapsed = 0.0f;
	int32 ComboIndex = 0;
	bool bLightHeld = false;
	bool bHeavyHeld = false;
	bool bChargingHeavy = false;
	bool bMeleeAttacking = false;
	bool bHeavyAttack = false;
	friend class FAuroraMeleeTest;
	friend class FRPGPIEVerify;
	friend class FRPGCombatTest;
 friend class URPGSkillComponent;
	friend class FRPGSkillCombatTest;

	void ConfigureDefaultInput();
	void UpdateCamera(float DeltaTime);
	void UpdateRecoil(float DeltaTime);
	void ApplyRecoil();
	void ApplyScopedVisibility();
	void ApplyAimingState();
	void StartDamageFlash();
	void EndDamageFlash();
	void SetDamageMaterialParameters(const FLinearColor& Color, float Strength);
	void PlayDeathAnimation();
	void PlayCharacterAnimation(UAnimationAsset* Animation, bool bRestoreLocomotion, float PlayRate = 1.0f);
	void RestoreLocomotionAnimation();
	void UpdateLocomotionAnimation();
	void UpdateAimOffsets();
	void ApplyAimAnimation();
	void EndDodge();
	void ResetDodgeCooldown();

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveAimMontage;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DamageMaterials;

	FVector CachedMoveDirection = FVector::ZeroVector;
	float RecoilPitchOffset = 0.0f;
	float RecoilYawOffset = 0.0f;
	UPROPERTY() TObjectPtr<class UParticleSystem> ContactEffect;
	UPROPERTY() TObjectPtr<class USoundBase> ContactSound;
	UPROPERTY(EditDefaultsOnly, Category="Feedback", meta=(ClampMin="0", ClampMax="2"))
	float ImpactCameraScale = 1.f;
	TArray<FHitNumber> HitNumbers;
	bool bApplyingFinisher = false;
	bool bMeleeContact = false;
	bool bImpactPlayed = false;
	float HitStop = 0.f;
	float CameraImpulse = 0.f;
	float ImpactTime = -1.f;
	float PerfectWindowEnd = -1.f;
	float PerfectLabelEnd = -1.f;
	bool bOwnsSlowMotion = false;
	FTimerHandle PerfectTimer;
	void EndPerfectDodge();
	float DamageFlashAlpha = 0.0f;
	float DefaultGroundFriction = 8.0f;
	float DefaultBrakingDeceleration = 2000.0f;
	FTimerHandle DodgeTimerHandle;
	FTimerHandle DodgeCooldownTimerHandle;
	FTimerHandle AimClickTimerHandle;
	FTimerHandle DamageFlashTimerHandle;
	FTimerHandle AnimationTimerHandle;
	bool bIsDodging = false;
	bool bCanDodge = true;
	bool bIsSprinting = false;
	bool bIsAiming = false;
	bool bIsScoped = false;
	bool bCombatActive = true;
	bool bPlayingActionAnimation = false;
};
