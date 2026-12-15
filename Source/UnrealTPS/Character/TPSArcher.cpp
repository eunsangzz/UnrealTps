#include "TPSCharacter.h"
#include "SparrowArrow.h"
#include "TPSLayeredAnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Materials/MaterialInterface.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "../Components/HealthComponent.h"
#include "../Components/RPGSkillComponent.h"
#include "../Components/DuelComponents.h"
#include "../Enemy/DuelBoss.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../World/RPGSecretPassage.h"
#include "../World/RPGWorldGameMode.h"

void ATPSCharacter::LoadSparrow()
{
	Sparrow.Mesh = ConstructorHelpers::FObjectFinder<USkeletalMesh>(
		TEXT("/Game/ParagonSparrow/Characters/Heroes/Sparrow/Skins/Rogue/Meshes/Sparrow_Rogue")).Object;
	for (const TCHAR* Part : {TEXT("Legs"), TEXT("Tunic"), TEXT("Bow"), TEXT("Cloak"), TEXT("Belt"), TEXT("String")})
	{
		const FString Path = FString(TEXT("/Game/RPG/Archer/MI_Rogue_")) + Part;
		Sparrow.Outfit.Add(ConstructorHelpers::FObjectFinder<UMaterialInterface>(*Path).Object);
	}
	auto Clip = [](const TCHAR* Name) -> UAnimSequenceBase*
	{
		const FString Path = FString(TEXT("/Game/ParagonSparrow/Characters/Heroes/Sparrow/Animations/")) + Name;
		return ConstructorHelpers::FObjectFinder<UAnimSequenceBase>(*Path).Object;
	};
	Sparrow.Idle = Clip(TEXT("Travel_Mode_Idle_BowDown"));
	Sparrow.Jog = Clip(TEXT("Jog_Fwd"));
	Sparrow.Back = Clip(TEXT("Jog_Bwd"));
	Sparrow.Left = Clip(TEXT("Jog_Left"));
	Sparrow.Right = Clip(TEXT("Jog_Right"));
	Sparrow.Dodge = Clip(TEXT("Sprint_Fwd"));
	Sparrow.Death = Clip(TEXT("Death_Bwd"));
	Sparrow.Draw = Clip(TEXT("RMB_Drawback"));
	Sparrow.Release = Clip(TEXT("RMB_Fire"));
	Sparrow.Volley = Clip(TEXT("Q_Ability"));
	Sparrow.Spark = ConstructorHelpers::FObjectFinder<UParticleSystem>(
		TEXT("/Game/ParagonSparrow/FX/Particles/Sparrow/Skins/Rogue/P_Sparrow_Primary_Ballistic_HitPlayer")).Object;
	Sparrow.Burst = ConstructorHelpers::FObjectFinder<UParticleSystem>(
		TEXT("/Game/ParagonSparrow/FX/Particles/Sparrow/Skins/Rogue/P_Sparrow_UltHit")).Object;
	Sparrow.Shots = {Clip(TEXT("Primary_Fire_Med")), Clip(TEXT("Primary_Fire_Fast")), Clip(TEXT("Primary_Fire_Slow"))};
}

void FSparrowLoadout::ApplyOutfit(USkeletalMeshComponent* Body) const
{
	// The Rogue mesh shares bow and cloth materials between several sections.
	for (int32 Index = 0; Index < Outfit.Num(); ++Index)
		Body->SetMaterial(Index, Outfit[Index]);
	if (Outfit.IsValidIndex(3))
	{
		Body->SetMaterial(6, Outfit[2]);
		for (int32 Index : {7, 13}) Body->SetMaterial(Index, Outfit[3]);
	}
}

void ATPSCharacter::ApplyClass(bool bUseArcher)
{
	if (bArcher == bUseArcher) return;
	const auto* Swordsman = GetClass()->GetDefaultObject<ATPSCharacter>();
	SkillComponent->OnClassChanged();
	bArcher = bUseArcher;
	IdleAnimation = bArcher ? Sparrow.Idle : Swordsman->IdleAnimation;
	MoveAnimation = bArcher ? Sparrow.Jog : Swordsman->MoveAnimation;
	DeathAnimation = bArcher ? Sparrow.Death : Swordsman->DeathAnimation;
	DodgeAnimation = bArcher ? Sparrow.Dodge : Swordsman->DodgeAnimation;
	ChargeAnimation = bArcher ? Sparrow.Draw : Swordsman->ChargeAnimation;
	HeavyAttackAnimation = bArcher ? Sparrow.Release : Swordsman->HeavyAttackAnimation;
	ComboAnimations = bArcher ? Sparrow.Shots : Swordsman->ComboAnimations;

	// Anim graph pose caches and damage material slots are specific to the previous skeleton.
	auto* Body = GetMesh();
	Body->SetAnimInstanceClass(nullptr);
	DamageMaterials.Reset();
	Body->EmptyOverrideMaterials();
	Body->SetSkeletalMeshAsset(bArcher ? Sparrow.Mesh.Get() : Swordsman->GetMesh()->GetSkeletalMeshAsset());
	if (bArcher) Sparrow.ApplyOutfit(Body);
	Body->SetAnimInstanceClass(UTPSLayeredAnimInstance::StaticClass());
	if (auto* Motion = Cast<UTPSLayeredAnimInstance>(Body->GetAnimInstance()))
	{
		if (bArcher) Motion->SetJogClips(Sparrow.Jog, Sparrow.Back, Sparrow.Left, Sparrow.Right);
		Motion->PlaySequence(IdleAnimation, true);
	}
}

namespace
{
	// Both camera targeting and flight stop at cover. Pawn capsules may ignore Visibility.
	bool TraceArrow(UWorld* World, const AActor* Hero, FVector From, FVector To, FHitResult& Hit,
		const TArray<TWeakObjectPtr<AActor>>& Ignore = {})
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(SparrowFlight), false, Hero);
		for (const auto& Actor : Ignore) if (Actor.IsValid()) Query.AddIgnoredActor(Actor.Get());
		const bool bBlocked = World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Query);
		FHitResult Pawn;
		if (World->LineTraceSingleByObjectType(Pawn, From, To, FCollisionObjectQueryParams(ECC_Pawn), Query)
			&& (!bBlocked || Pawn.Time < Hit.Time))
		{
			Hit = Pawn;
			return true;
		}
		return bBlocked;
	}
}

FVector ASparrowArrow::AimPoint(ATPSCharacter* Hero, FVector Start, float Range)
{
	FVector View;
	FRotator Look;
	Hero->GetController()->GetPlayerViewPoint(View, Look);
	FVector Target = View + Look.Vector() * (Range + FVector::Dist(Start,View));
	FHitResult Sight;
	if (TraceArrow(Hero->GetWorld(), Hero, View, Target, Sight)) Target = Sight.ImpactPoint;
	if (FVector::DotProduct(Target - Start, Look.Vector()) <= 0) return Start;
	Target = Start + (Target - Start).GetClampedToMaxSize(Range);
	// A shoulder camera can see around cover when the character cannot.
	if (TraceArrow(Hero->GetWorld(), Hero, Start, Target, Sight))
		Target = Sight.ImpactPoint + Sight.ImpactNormal * 2;
	return Target;
}

void ATPSCharacter::ShootArrow()
{
	if (!Controller || !HasAuthority() || !GetProgression() || IsInSafeArea()) return;
	const FVector Start = GetActorLocation() + FVector(0,0,40);
	const FVector Target = ASparrowArrow::AimPoint(this, Start, 3200.f);
	// The secret seal keeps the same close-range positioning requirement for both classes.
	if (bHeavyAttack)
		if (auto* Mode = GetWorld()->GetAuthGameMode<ARPGWorldGameMode>(); Mode && Mode->Passage())
			Mode->Passage()->OnHeavyContact(this, GetActorLocation() + GetActorForwardVector() * (MeleeReach - MeleeRadius), MeleeRadius);

	if (Target.Equals(Start)) return;
	FActorSpawnParameters Spawn;
	Spawn.Owner = this;
	Spawn.Instigator = this;
	if (auto* Arrow = GetWorld()->SpawnActor<ASparrowArrow>(Start, (Target-Start).Rotation(), Spawn))
		Arrow->Launch(bHeavyAttack, ComboIndex == 2, GetProgression()->AttackPower());
}

ASparrowArrow::ASparrowArrow()
{
	PrimaryActorTick.bCanEverTick = true;
	Trail = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("ArrowTrail"));
	SetRootComponent(Trail);
	Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Trail->SetCanEverAffectNavigation(false);
	Trail->SetTemplate(ConstructorHelpers::FObjectFinder<UParticleSystem>(
		TEXT("/Game/ParagonSparrow/FX/Particles/Sparrow/Skins/Rogue/P_Sparrow_PrimaryRogue")).Object);
	Impact = ConstructorHelpers::FObjectFinder<UParticleSystem>(
		TEXT("/Game/ParagonSparrow/FX/Particles/Sparrow/Skins/Rogue/P_Sparrow_Primary_Ballistic_HitPlayer")).Object;
	Release = ConstructorHelpers::FObjectFinder<UParticleSystem>(
		TEXT("/Game/ParagonSparrow/FX/Particles/Sparrow/Skins/Rogue/P_SparrowPrimaryMuzzleFlashRogue")).Object;
}

void ASparrowArrow::Launch(bool bHeavy, bool bComboEnd, float Power)
{
	bCharged = bHeavy;
	bThird = bComboEnd;
	Attack = Power;
	const FVector Scale(bCharged ? 1.25f : .75f);
	Trail->SetWorldScale3D(Scale);
	UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), Release, GetActorLocation()+GetActorForwardVector()*60, GetActorRotation(), Scale);
}

void ASparrowArrow::LaunchSkill(ERPGSkill Skill, float Damage, float Range)
{
	Source = Skill;
	Remaining = Range;
	Launch(false, false, Damage);
	if (Skill != ERPGSkill::MultiShot) Trail->SetWorldScale3D(FVector(1.3f));
}

void ASparrowArrow::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	auto* Hero = Cast<ATPSCharacter>(GetOwner());
	if (!IsValid(Hero) || !Hero->IsArcher() || Hero->IsDead() || !Hero->bCombatActive || Hero->IsInSafeArea())
	{
		Destroy();
		return;
	}
	const float Step = FMath::Min(Remaining, DeltaSeconds * 4600.f);
	const FVector Start = GetActorLocation(), End = Start + GetActorForwardVector() * Step;
	FHitResult Hit;
	Remaining -= Step;
	// Repeat within the same frame so a long step cannot skip a second target.
	while (TraceArrow(GetWorld(), Hero, Start, End, Hit, Pierced))
	{
		if (Source == ERPGSkill::ExplosiveArrow)
		{
			Hero->GetSkills()->ArrowBlast(Hit.ImpactPoint + Hit.ImpactNormal * 4, Attack);
			Destroy();
			return;
		}
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), Impact, Hit.ImpactPoint, Hit.ImpactNormal.Rotation(), FVector(bCharged ? 1.f : .6f));
		auto* Enemy = Cast<AEnemyCharacter>(Hit.GetActor());
		if (!Enemy || Pierced.Contains(Enemy)) { Destroy(); return; }
		const float Before = Enemy->HealthComponent->GetCurrentHealth();
		const float Damage = Attack * (bCharged ? 3.4f : bThird ? 1.4f : 1.f);
		UGameplayStatics::ApplyDamage(Enemy, Damage, Hero->GetController(), Hero, UDamageType::StaticClass());
		if (IsValid(Enemy) && Enemy->HealthComponent->GetCurrentHealth() < Before)
		{
			if (auto* Boss = Cast<ADuelBoss>(Enemy); Boss && (bCharged || bThird))
				Boss->RegisterHit(bCharged ? EStaggerHit::Heavy : EStaggerHit::ComboEnd);
			if (bCharged) Hero->TryEmberBurst(Hit.ImpactPoint, Enemy, Attack);
		}
		if (Source != ERPGSkill::PiercingShot || !Hero->bCombatActive || Hero->IsDead()) { Destroy(); return; }
		Pierced.Add(Enemy);
	}
	SetActorLocation(End);
	if (Remaining <= 0)
	{
		if (Source == ERPGSkill::ExplosiveArrow) Hero->GetSkills()->ArrowBlast(End, Attack);
		Destroy();
	}
}
