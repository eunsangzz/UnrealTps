// Copyright Epic Games, Inc. All Rights Reserved.

#include "HealthComponent.h"
#include "RPGSkillComponent.h"
#include "DuelComponents.h"
#include "../Enemy/DuelBoss.h"
#include "../Enemy/EnemyCharacter.h"
#include "../Character/TPSCharacter.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGPlayerController.h"
#include "../World/RPGWorldGameMode.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

#include "GameFramework/Actor.h"

UHealthComponent::UHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	MaxHealth = FMath::Max(1.0f, MaxHealth);
	CurrentHealth = MaxHealth;
	bIsDead = false;
	bIsInvulnerable = false;

	if (AActor* Owner = GetOwner())
	{
		Owner->OnTakeAnyDamage.AddDynamic(this, &UHealthComponent::HandleOwnerTakeAnyDamage);
	}
}

float UHealthComponent::TakeDamage(float DamageAmount, AController* InstigatedBy, AActor* DamageCauser)
{
	if (const ARPGWorldGameMode* Mode = GetWorld()->GetAuthGameMode<ARPGWorldGameMode>())
	{
		const AActor* Source = InstigatedBy && InstigatedBy->GetPawn() ? InstigatedBy->GetPawn() : DamageCauser;
		if (Mode->IsSafePosition(GetOwner()->GetActorLocation()) || (Source && Mode->IsSafePosition(Source->GetActorLocation()))) return 0.f;
	}
	if (bIsInvulnerable && !bIsDead && FMath::IsFinite(DamageAmount) && DamageAmount > 0 &&
		(Cast<AEnemyCharacter>(DamageCauser) || (InstigatedBy && Cast<AEnemyCharacter>(InstigatedBy->GetPawn()))))
	{
		if (auto* Player = Cast<ATPSCharacter>(GetOwner())) Player->TryPerfectDodge();
	}
	if (bIsDead || bIsInvulnerable || DamageAmount <= 0.0f)
	{
		return 0.0f;
	}

	if (!FMath::IsFinite(DamageAmount)) return 0.f;
	if (auto* Player = Cast<ATPSCharacter>(GetOwner()))
	{
	 if (auto* Growth = Player->GetProgression()) { DamageAmount *= 100.f / (100.f + Growth->GetEquipmentBonus(ERPGEquipmentSlot::Armor)); Growth->MarkCombat(); }
	 if (auto* PC = Cast<ARPGPlayerController>(Player->GetController())) { PC->CancelMining(); PC->CloseMenus(); }
	 DamageAmount = Player->GetSkills()->AbsorbDamage(DamageAmount);
	}
	if (const auto* Boss=Cast<ADuelBoss>(GetOwner()))
	{
		const auto* Hero=Cast<ATPSCharacter>(InstigatedBy && InstigatedBy->GetPawn() ? InstigatedBy->GetPawn() : DamageCauser);
		if (Hero && Boss->Stagger->IsBroken() && !Hero->IsApplyingFinisher())
			DamageAmount*=Boss->Stagger->DamageScale;
	}
	const float PreviousHealth = CurrentHealth;
	CurrentHealth = FMath::Clamp(CurrentHealth - DamageAmount, 0.0f, MaxHealth);
	const float AppliedDamage = PreviousHealth - CurrentHealth;

	if (AppliedDamage <= 0.0f)
	{
		return 0.0f;
	}

	if (auto* Attacker = Cast<ATPSCharacter>(InstigatedBy && InstigatedBy->GetPawn() ? InstigatedBy->GetPawn() : DamageCauser))
	{
		if (Attacker->GetProgression()) Attacker->GetProgression()->MarkCombat();
		if (auto* Enemy = Cast<AEnemyCharacter>(GetOwner())) Attacker->ConfirmImpact(Enemy, AppliedDamage);
	}
	OnDamaged.Broadcast(this, AppliedDamage, InstigatedBy, DamageCauser);
	OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, -AppliedDamage, DamageCauser);

	if (CurrentHealth <= 0.0f)
	{
		Die(InstigatedBy, DamageCauser);
	}

	return AppliedDamage;
}

float UHealthComponent::Heal(float HealAmount)
{
	if (bIsDead || HealAmount <= 0.0f || CurrentHealth >= MaxHealth)
	{
		return 0.0f;
	}

	const float PreviousHealth = CurrentHealth;
	CurrentHealth = FMath::Clamp(CurrentHealth + HealAmount, 0.0f, MaxHealth);
	const float AppliedHealing = CurrentHealth - PreviousHealth;

	if (AppliedHealing > 0.0f)
	{
		OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, AppliedHealing, nullptr);
	}

	return AppliedHealing;
}

void UHealthComponent::Die(AController* InstigatedBy, AActor* DamageCauser)
{
	if (bIsDead)
	{
		return;
	}

	const float PreviousHealth = CurrentHealth;
	if (auto* Player = Cast<ATPSCharacter>(GetOwner()))
	 if (auto* PC = Cast<ARPGPlayerController>(Player->GetController())) { PC->CancelMining(); PC->CloseMenus(); }
	bIsDead = true;
	CurrentHealth = 0.0f;

	if (PreviousHealth > 0.0f)
	{
		OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, -PreviousHealth, DamageCauser);
	}

	OnDeath.Broadcast(this, InstigatedBy, DamageCauser);
}

void UHealthComponent::SetMaxHealth(float NewMaxHealth, bool bKeepFraction)
{
 if (!FMath::IsFinite(NewMaxHealth)) return;
 NewMaxHealth = FMath::Max(1.f, NewMaxHealth);
 const float Previous = CurrentHealth;
 const float Adjusted = bKeepFraction ? NewMaxHealth * GetHealthPercent() : CurrentHealth + NewMaxHealth - MaxHealth;
 CurrentHealth = bIsDead ? 0.f : FMath::Clamp(Adjusted, 0.f, NewMaxHealth);
 MaxHealth = NewMaxHealth;
 OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, CurrentHealth - Previous, nullptr);
}

float UHealthComponent::GetHealthPercent() const
{
	return MaxHealth > 0.0f ? CurrentHealth / MaxHealth : 0.0f;
}

void UHealthComponent::HandleOwnerTakeAnyDamage(
	AActor* DamagedActor,
	float DamageAmount,
	const UDamageType* DamageType,
	AController* InstigatedBy,
	AActor* DamageCauser)
{
	TakeDamage(DamageAmount, InstigatedBy, DamageCauser);
}
