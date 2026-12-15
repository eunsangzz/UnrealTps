#include "RPGSkillComponent.h"
#include "../Character/TPSCharacter.h"
#include "../Enemy/EnemyCharacter.h"
#include "../RPG/RPGProgressionComponent.h"
#include "HealthComponent.h"
#include "../Character/SparrowArrow.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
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
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Guard(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Ability_Q"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Blizzard(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Ability_R_InPlace_V2"));
	BarrierAnimation = Guard.Object;
	WinterAnimation = Blizzard.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ice(TEXT("/Game/RPG/Skills/M_IceMagic"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
	IceMaterial = Ice.Object;
	ShellMesh = Sphere.Object;
	FloorMesh = Plane.Object;
	RainEffect = ConstructorHelpers::FObjectFinder<UParticleSystem>(
		TEXT("/Game/ParagonSparrow/FX/Particles/Sparrow/Skins/Rogue/P_RainofArrows")).Object;
	BlastEffect = ConstructorHelpers::FObjectFinder<UParticleSystem>(
		TEXT("/Game/ParagonSparrow/FX/Particles/Sparrow/Skins/Rogue/P_Sparrow_UltHitWorld")).Object;
}

const URPGSkillData* URPGSkillComponent::GetSkillData() const { return SkillData ? SkillData.Get() : GetDefault<URPGSkillData>(); }
float URPGSkillComponent::GetCooldownRemaining(ERPGSkill Skill) const
{
	const auto* Hero = Cast<ATPSCharacter>(GetOwner());
	const int32 Index = RPGSkills::SlotOf(Hero && Hero->IsArcher(), Skill);
	return GetWorld() && CooldownEnds.IsValidIndex(Index) ? FMath::Max(0.f, float(CooldownEnds[Index] - GetWorld()->GetTimeSeconds())) : 0.f;
}
bool URPGSkillComponent::ReduceActiveCooldowns(double Seconds)
{
	if (!GetWorld() || !GetOwner()->HasAuthority() || Seconds <= 0) return false;
	const double Now = GetWorld()->GetTimeSeconds();
	bool bReduced = false;
	for (double& End : CooldownEnds)
	{
		if (End <= Now) continue;
		End = FMath::Max(Now, End - Seconds);
		bReduced = true;
	}
	return bReduced;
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
	const ERPGSkill Skill = RPGSkills::ForSlot(Player->IsArcher(), Slot);
	if (Skill == ERPGSkill::Count) return Reject(TEXT("비어 있는 스킬 슬롯입니다."));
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
	Damage = Growth->AttackPower() * Definition->GetDamageMultiplier(Rank);
	Elapsed = 0;
	bCasting = true;
	bReleased = false;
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
	if (Skill == ERPGSkill::IceBarrier) Animation = BarrierAnimation;
	if (Skill == ERPGSkill::EternalWinter) Animation = WinterAnimation;
	if (Player->IsArcher())
	{
		const auto& Clips = Player->ArcherClips();
		Animation = Skill == ERPGSkill::ArrowRain ? Clips.Volley.Get()
			: Skill == ERPGSkill::PiercingShot ? Clips.Release.Get()
			: Clips.Shots[Skill == ERPGSkill::MultiShot ? 1 : 0].Get();
	}
	if (Animation) Player->PlayCharacterAnimation(Animation, false, FMath::Clamp(Animation->GetPlayLength() / Duration, 1.f, 3.f));
	if (Skill == ERPGSkill::IceDash && DashEffect)
		ActiveEffect = UGameplayStatics::SpawnEmitterAttached(DashEffect, Player->GetMesh(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
	return true;
}

void URPGSkillComponent::UpdateSkill(float DeltaTime)
{
	if (DeltaTime <= 0 || (!bCasting && Shield <= 0 && !IsWinterActive() && !RainLeft)) return;
	ATPSCharacter* Player = Cast<ATPSCharacter>(GetOwner());
	if (!Player || Player->IsDead() || !Player->bCombatActive || Player->IsInSafeArea())
	{
		ClearPersistentEffects();
		CancelSkill();
		return;
	}
	if (Shield > 0 && (ShieldRemaining -= DeltaTime) <= 0) EndBarrier();
	if (ShieldMaterial)
	{
		const FVector Pos = Player->GetActorLocation();
		ShieldMaterial->SetVectorParameterValue(TEXT("Origin"),FLinearColor(Pos.X,Pos.Y,Pos.Z));
	}
	if (IsWinterActive()) UpdateWinter(DeltaTime);
	if (RainLeft) UpdateRain(DeltaTime);
	if (!bCasting) return;
	const float StepTime = FMath::Min(DeltaTime, Duration - Elapsed);
	Elapsed += StepTime;
	if (ActiveSkill == ERPGSkill::IceDash)
	{
		const FVector Start = Player->GetActorLocation();
		FHitResult Block;
		Player->GetCharacterMovement()->SafeMoveUpdatedComponent(DashDirection * Range * StepTime / Duration, Player->GetActorQuat(), true, Block);
		HitEnemies(Start, Player->GetActorLocation(), 110.f, ActiveSkill, Damage);
		if (!bCasting) return; // Lethal damage can synchronously finish the combat round.
		if (Block.bBlockingHit) { CancelSkill(); return; }
	}
	else if (!bReleased && Elapsed >= Duration * 0.35f)
	{
		bReleased = true;
		const FVector Center = Player->GetActorLocation();
		const FVector Ground = Center - FVector(0,0,85);
		if (Player->IsArcher())
		{
			ReleaseArcherSkill(Player);
		}
		else if (ActiveSkill == ERPGSkill::IceBarrier)
		{
			EndBarrier();
			const int32 Rank = Player->GetProgression()->GetSkillRank(ActiveSkill);
			Shield = Player->GetHealthComponent()->GetMaxHealth() * GetSkillData()->ShieldFraction(Rank);
			ShieldRemaining = GetSkillData()->BarrierSeconds;
			ShieldAura = MakeLayer(Center,107.f,0);
			HitEnemies(Center, Center, Range, ActiveSkill, 0.f);
		}
		else if (ActiveSkill == ERPGSkill::EternalWinter)
		{
			// Snapshot the origin and power. Movement and later casts do not move this storm.
			WinterCenter = Center;
			WinterDamage = Damage;
			WinterLeft = URPGSkillData::WinterPulses;
			NextPulse = 0;
			SnowLayers.Add(MakeLayer(Ground,Range,1));
			SnowLayers.Add(MakeLayer(Ground,Range,2));
			SnowLayers.Add(MakeLayer(Ground,Range*.67f,3));
			UpdateWinter(Elapsed - Duration * .35f);
		}
		else
		{
			if (NovaEffect) UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), NovaEffect, Ground, FRotator::ZeroRotator, FVector(Range / 300.f));
			HitEnemies(Center, Center, Range, ActiveSkill, Damage);
		}
	}
	if (bCasting && Elapsed >= Duration - KINDA_SMALL_NUMBER) CancelSkill();
}

UStaticMeshComponent* URPGSkillComponent::MakeLayer(FVector Center, float Radius, int32 Layer)
{
	if (!IceMaterial || GetNetMode()==NM_DedicatedServer) return nullptr;
	auto* Visual = NewObject<UStaticMeshComponent>(GetOwner());
	Visual->SetStaticMesh(Layer==1 ? FloorMesh : ShellMesh);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetGenerateOverlapEvents(false);
	Visual->SetCanEverAffectNavigation(false);
	Visual->SetCastShadow(false);
	Visual->SetTranslucentSortPriority(-2);
	if (Layer==0) Visual->SetupAttachment(GetOwner()->GetRootComponent());
	else Visual->SetWorldLocation(Center);
	Visual->SetWorldScale3D(FVector(Radius/50.f));
	auto* Mat = UMaterialInstanceDynamic::Create(IceMaterial, Visual);
	Mat->SetVectorParameterValue(TEXT("Origin"),FLinearColor(Center.X,Center.Y,Center.Z));
	Mat->SetVectorParameterValue(TEXT("Shape"),FLinearColor(Radius,Layer,0));
	if (Layer==0) ShieldMaterial = Mat;
	Visual->SetMaterial(0,Mat);
	Visual->RegisterComponent();
	return Visual;
}

void URPGSkillComponent::EndStorm()
{
	WinterLeft = 0;
	for (UStaticMeshComponent* Layer : SnowLayers) if (IsValid(Layer)) Layer->DestroyComponent();
	SnowLayers.Reset();
}

void URPGSkillComponent::EndBarrier()
{
	Shield = ShieldRemaining = 0.f;
	if (IsValid(ShieldAura)) ShieldAura->DestroyComponent();
	ShieldAura = nullptr;
	ShieldMaterial = nullptr;
}

float URPGSkillComponent::AbsorbDamage(float Amount)
{
	if (Shield <= 0 || Amount <= 0) return Amount;
	const float Absorbed = FMath::Min(Shield, Amount);
	Shield -= Absorbed;
	if (Shield <= KINDA_SMALL_NUMBER) EndBarrier();
	return Amount - Absorbed;
}

void URPGSkillComponent::ClearPersistentEffects()
{
	EndBarrier();
	EndStorm();
	EndRain();
}

void URPGSkillComponent::OnClassChanged()
{
	CancelSkill();
	ClearPersistentEffects();
	Swap(CooldownEnds, InactiveCooldowns);
	LastNotice.Reset();
	NoticeEnds = 0;
}

void URPGSkillComponent::ReleaseArcherSkill(ATPSCharacter* Player)
{
	if (!Player->GetController()) return;
	const FVector Start = Player->GetActorLocation() + FVector(0,0,40);
	const FVector Target = ASparrowArrow::AimPoint(Player, Start, Range);
	if (Target.Equals(Start)) return;
	if (ActiveSkill == ERPGSkill::ArrowRain)
	{
		EndRain();
		RainCenter = Target;
		FHitResult Floor;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(SparrowRain), false, Player);
		if (GetWorld()->LineTraceSingleByObjectType(Floor, Target + FVector(0,0,15), Target - FVector(0,0,800), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
			RainCenter.Z = Floor.ImpactPoint.Z + 80;
		RainDamage = Damage;
		RainLeft = URPGSkillData::RainPulses;
		RainDelay = 0;
		if (RainEffect && GetNetMode() != NM_DedicatedServer)
			RainVisual = UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), RainEffect, RainCenter-FVector(0,0,80),
				FRotator::ZeroRotator, FVector(1.f), false);
		UpdateRain(Elapsed - Duration * .35f);
		return;
	}

	const int32 Spread = ActiveSkill == ERPGSkill::MultiShot ? 2 : 0;
	for (int32 I = -Spread; I <= Spread; ++I)
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = Player;
		Spawn.Instigator = Player;
		FRotator Aim = (Target-Start).Rotation();
		Aim.Yaw += 8.f * I;
		if (auto* Arrow = GetWorld()->SpawnActor<ASparrowArrow>(Start, Aim, Spawn))
			Arrow->LaunchSkill(ActiveSkill, Damage, Range);
	}
}

void URPGSkillComponent::EndRain()
{
	RainLeft = 0;
	if (IsValid(RainVisual)) RainVisual->DestroyComponent();
	RainVisual = nullptr;
}

void URPGSkillComponent::UpdateRain(float Step)
{
	RainDelay -= Step;
	while (RainLeft && RainDelay <= KINDA_SMALL_NUMBER)
	{
		--RainLeft;
		RainDelay += URPGSkillData::RainInterval;
		HitEnemies(RainCenter, RainCenter, URPGSkillData::RainRadius, ERPGSkill::ArrowRain, RainDamage);
	}
	if (!RainLeft) EndRain();
}

void URPGSkillComponent::ArrowBlast(FVector Center, float Amount)
{
	if (BlastEffect && GetNetMode() != NM_DedicatedServer)
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), BlastEffect, Center, FRotator::ZeroRotator, FVector(1.3f));
	HitEnemies(Center, Center, URPGSkillData::BlastRadius, ERPGSkill::ExplosiveArrow, Amount);
}

void URPGSkillComponent::UpdateWinter(float Step)
{
	NextPulse -= Step;
	while (WinterLeft > 0 && NextPulse <= KINDA_SMALL_NUMBER)
	{
		--WinterLeft;
		NextPulse += FMath::Max(.1f, GetSkillData()->WinterInterval);
		const float Radius = GetSkillData()->EternalWinter.Range;
		if (NovaEffect && (WinterLeft == 0 || WinterLeft == URPGSkillData::WinterPulses - 1))
			UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), NovaEffect, WinterCenter - FVector(0,0,85), FRotator::ZeroRotator, FVector(Radius / 300.f));
		HitEnemies(WinterCenter, WinterCenter, Radius, ERPGSkill::EternalWinter, WinterDamage);
	}
	if (!WinterLeft) EndStorm();
}

void URPGSkillComponent::HitEnemies(const FVector& Start, const FVector& End, float Radius, ERPGSkill Source, float Amount)
{
	ATPSCharacter* Player = CastChecked<ATPSCharacter>(GetOwner());
	TSet<TWeakObjectPtr<AActor>> PulseHits;
	auto& Targets = Source == ERPGSkill::IceDash ? HitActors : PulseHits;
	TArray<FHitResult> Hits;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RPGSkillHit), false, Player);
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Query);
	for (const FHitResult& Hit : Hits)
	{
		AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Hit.GetActor());
		if (!Enemy || Enemy->HealthComponent->IsDead() || Targets.Contains(Enemy) || Enemy->HealthComponent->IsInvulnerable() || Enemy->IsReturningHome()) continue;
		if (Source != ERPGSkill::IceDash && FVector::DistSquared(Start, Enemy->GetActorLocation()) > FMath::Square(Radius)) continue;
		FHitResult Obstruction;
		FCollisionQueryParams SightQuery(SCENE_QUERY_STAT(RPGSkillSight), false, Player);
		SightQuery.AddIgnoredActor(Enemy);
		if (GetWorld()->LineTraceSingleByChannel(Obstruction, Start, Enemy->GetActorLocation(), ECC_Visibility, SightQuery)) continue;
		Targets.Add(Enemy);
		// Status first: death cleanup must always win over a status applied by a lethal skill.
		if (Source == ERPGSkill::FrostNova || (Source == ERPGSkill::EternalWinter && !WinterLeft))
			Enemy->ApplyFreeze(GetSkillData()->FreezeDuration);
		else if (Source == ERPGSkill::IceBarrier || Source == ERPGSkill::IceDash || Source == ERPGSkill::EternalWinter)
			Enemy->ApplySlow(GetSkillData()->SlowFraction, GetSkillData()->SlowDuration);
		if (Amount > 0) UGameplayStatics::ApplyDamage(Enemy, Amount, Player->GetController(), Player, nullptr);
		if (Player->IsDead() || !Player->bCombatActive) break;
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
void URPGSkillComponent::EndPlay(const EEndPlayReason::Type Reason) { ClearPersistentEffects(); CancelSkill(); Super::EndPlay(Reason); }
