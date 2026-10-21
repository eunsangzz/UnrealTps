#include "RPGSkillComponent.h"
#include "../Character/TPSCharacter.h"
#include "../Enemy/EnemyCharacter.h"
#include "../RPG/RPGProgressionComponent.h"
#include "HealthComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

URPGSkillComponent::URPGSkillComponent()
{
	static ConstructorHelpers::FObjectFinder<URPGSkillData> DefaultData(TEXT("/Game/RPG/DA_RPGSkills.DA_RPGSkills"));
	SkillData = DefaultData.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> DashAnim(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Ability_E_InMotion.Ability_E_InMotion"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> NovaAnim(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Ability_R_InPlace.Ability_R_InPlace"));
	static ConstructorHelpers::FObjectFinder<UParticleSystem> DashFX(TEXT("/Game/ParagonAurora/FX/Particles/Abilities/Ultimate/FX/P_Aurora_Ultimate_Slowed.P_Aurora_Ultimate_Slowed"));
	static ConstructorHelpers::FObjectFinder<UParticleSystem> NovaFX(TEXT("/Game/ParagonAurora/FX/Particles/Abilities/Ultimate/FX/P_Aurora_Ultimate_InitialBlast.P_Aurora_Ultimate_InitialBlast"));
	DashAnimation = DashAnim.Object;
	NovaAnimation = NovaAnim.Object;
	DashEffect = DashFX.Object;
	NovaEffect = NovaFX.Object;
}

const URPGSkillData* URPGSkillComponent::GetSkillData() const { return SkillData ? SkillData.Get() : GetDefault<URPGSkillData>(); }
float URPGSkillComponent::GetCooldownRemaining(ERPGSkill Skill) const
{
	const int32 Index = static_cast<int32>(Skill);
	return GetWorld() && CooldownEnds.IsValidIndex(Index) ? FMath::Max(0.f, float(CooldownEnds[Index] - GetWorld()->GetTimeSeconds())) : 0.f;
}
float URPGSkillComponent::GetNoticeRemaining() const { return GetWorld() ? FMath::Max(0.f, float(NoticeEnds - GetWorld()->GetTimeSeconds())) : 0.f; }
bool URPGSkillComponent::Reject(const FString& Reason)
{
	LastNotice = Reason;
	NoticeEnds = GetWorld() ? GetWorld()->GetTimeSeconds() + 1.5 : 0;
	return false;
}

bool URPGSkillComponent::TryActivateSlot(int32 Slot)
{
	ATPSCharacter* Player = Cast<ATPSCharacter>(GetOwner());
	if (!Player || !Player->HasAuthority() || !GetWorld() || UGameplayStatics::IsGamePaused(this)) return false;
	if (Slot < 0 || Slot >= 2) return Reject(TEXT("비어 있는 스킬 슬롯입니다."));
	const ERPGSkill Skill = static_cast<ERPGSkill>(Slot);
	URPGProgressionComponent* Growth = Player->GetProgression();
	const int32 Rank = Growth ? Growth->GetSkillRank(Skill) : 0;
	if (Rank == 0) return Reject(TEXT("K 스킬 메뉴에서 먼저 습득하세요."));
	if (!Player->CanStartSkill()) return Reject(TEXT("지금은 스킬을 사용할 수 없습니다."));
	if (GetCooldownRemaining(Skill) > 0) return Reject(TEXT("스킬 재사용 대기 중입니다."));
	const FRPGSkillDefinition* Definition = GetSkillData()->Find(Skill);
	if (!Definition) return false;
	Growth->MarkCombat();
	Player->CancelMelee();
	Player->StopSprint();
	Player->StopFire();
	ActiveSkill = Skill;
	Range = FMath::Max(1.f, Definition->Range);
	Duration = FMath::Max(0.1f, Definition->CastDuration);
	Damage = Growth->GetStat(ERPGStat::Melee) * Definition->GetDamageMultiplier(Rank);
	Elapsed = 0;
	bCasting = true;
	bNovaReleased = false;
	HitActors.Reset();
	CooldownEnds[Slot] = GetWorld()->GetTimeSeconds() + Definition->GetCooldown(Rank);
	LastNotice.Empty();
	DashDirection = Player->GetActorForwardVector();
	if (Player->GetController()) DashDirection = FRotator(0, Player->GetController()->GetControlRotation().Yaw, 0).Vector();
	Player->SetActorRotation(DashDirection.Rotation());
	Player->GetCharacterMovement()->StopMovementImmediately();
	Player->ConsumeMovementInputVector();
	// Movement is swept explicitly during the cast; do not also integrate walking this frame.
	Player->GetCharacterMovement()->DisableMovement();
	UAnimSequenceBase* Animation = Skill == ERPGSkill::IceDash ? DashAnimation.Get() : NovaAnimation.Get();
	if (Animation) Player->PlayCharacterAnimation(Animation, false, FMath::Clamp(Animation->GetPlayLength() / Duration, 1.f, 3.f));
	if (Skill == ERPGSkill::IceDash && DashEffect)
		ActiveEffect = UGameplayStatics::SpawnEmitterAttached(DashEffect, Player->GetMesh(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
	return true;
}

void URPGSkillComponent::UpdateSkill(float DeltaTime)
{
	if (!bCasting || DeltaTime <= 0) return;
	ATPSCharacter* Player = Cast<ATPSCharacter>(GetOwner());
	if (!Player || Player->IsDead() || !Player->bCombatActive) { CancelSkill(); return; }
	const float StepTime = FMath::Min(DeltaTime, Duration - Elapsed);
	Elapsed += StepTime;
	if (ActiveSkill == ERPGSkill::IceDash)
	{
		const FVector Start = Player->GetActorLocation();
		FHitResult Block;
		Player->GetCharacterMovement()->SafeMoveUpdatedComponent(DashDirection * Range * StepTime / Duration, Player->GetActorQuat(), true, Block);
		HitEnemies(Start, Player->GetActorLocation(), 110.f);
		if (!bCasting) return; // Lethal damage can synchronously finish the combat round.
		if (Block.bBlockingHit) { CancelSkill(); return; }
	}
	else if (!bNovaReleased && Elapsed >= Duration * 0.35f)
	{
		bNovaReleased = true;
		const FVector Center = Player->GetActorLocation();
		if (NovaEffect) UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), NovaEffect, Center - FVector(0, 0, 85), FRotator::ZeroRotator, FVector(Range / 300.f));
		HitEnemies(Center, Center, Range);
	}
	if (bCasting && Elapsed >= Duration - KINDA_SMALL_NUMBER) CancelSkill();
}

void URPGSkillComponent::HitEnemies(const FVector& Start, const FVector& End, float Radius)
{
	ATPSCharacter* Player = CastChecked<ATPSCharacter>(GetOwner());
	TArray<FHitResult> Hits;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RPGSkillHit), false, Player);
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Query);
	for (const FHitResult& Hit : Hits)
	{
		AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Hit.GetActor());
		if (!Enemy || Enemy->HealthComponent->IsDead() || HitActors.Contains(Enemy)) continue;
		if (ActiveSkill == ERPGSkill::FrostNova && FVector::DistSquared(Start, Enemy->GetActorLocation()) > FMath::Square(Radius)) continue;
		FHitResult Obstruction;
		FCollisionQueryParams SightQuery(SCENE_QUERY_STAT(RPGSkillSight), false, Player);
		SightQuery.AddIgnoredActor(Enemy);
		if (GetWorld()->LineTraceSingleByChannel(Obstruction, Start, Enemy->GetActorLocation(), ECC_Visibility, SightQuery)) continue;
		HitActors.Add(Enemy);
		// Status first: death cleanup must always win over a status applied by a lethal skill.
		if (ActiveSkill == ERPGSkill::IceDash) Enemy->ApplySlow(GetSkillData()->SlowFraction, GetSkillData()->SlowDuration);
		else Enemy->ApplyFreeze(GetSkillData()->FreezeDuration);
		UGameplayStatics::ApplyDamage(Enemy, Damage, Player->GetController(), Player, nullptr);
		if (Player->IsDead()) break;
	}
}

void URPGSkillComponent::CancelSkill()
{
	if (!bCasting) return;
	bCasting = false;
	if (ActiveEffect) { ActiveEffect->DestroyComponent(); ActiveEffect = nullptr; }
	if (ATPSCharacter* Player = Cast<ATPSCharacter>(GetOwner()))
	{
		Player->GetCharacterMovement()->StopMovementImmediately();
		if (!Player->IsDead() && Player->bCombatActive)
		{
			Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			Player->RestoreLocomotionAnimation();
			Player->UpdateMeleeMovement();
		}
	}
}
void URPGSkillComponent::EndPlay(const EEndPlayReason::Type Reason) { CancelSkill(); Super::EndPlay(Reason); }
