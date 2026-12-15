#include "TPSCharacter.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../Components/RPGSkillComponent.h"
#include "../Components/DuelComponents.h"
#include "TPSLayeredAnimInstance.h"
#include "../Enemy/EnemyCharacter.h"
#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

void ATPSCharacter::ConfirmImpact(AEnemyCharacter* Enemy, float AppliedDamage)
{
	if (!Enemy || AppliedDamage <= 0.f || GetNetMode() == NM_DedicatedServer) return;
	const bool bStrong = bMeleeContact && (bHeavyAttack || ComboIndex == 2 || DuelLocked());
	const FVector Center = Enemy->GetActorLocation();
	const float Height = Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Now = GetWorld()->GetTimeSeconds();
	HitNumbers.RemoveAll([Now](const FHitNumber& Hit) { return Now - Hit.Time > .8f; });
	if (HitNumbers.Num() >= 24) HitNumbers.RemoveAt(0);
	HitNumbers.Add({ Center + FVector(0,0,FMath::Max(140.f,Height + 18.f)), AppliedDamage, Now, bStrong, bMeleeContact });

	// Each target gets a number, but a cleave only kicks the camera and plays audio once.
	if (!bMeleeContact) return;
	const FVector Normal = (GetActorLocation() - Center).GetSafeNormal2D();
	const FVector Contact = Center + Normal * Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius();
	if (auto* Effect = IsArcher() ? Sparrow.Spark.Get() : ContactEffect.Get())
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), Effect, Contact, Normal.Rotation(), FVector(bStrong ? 1.1f : .75f));
	if (bImpactPlayed) return;
	bImpactPlayed = true;
	if (ContactSound) UGameplayStatics::PlaySoundAtLocation(this, ContactSound, Contact, bStrong ? .42f : .22f, bStrong ? 1.22f : 1.65f);
	HitStop = bHeavyAttack ? .065f : bStrong ? .046f : .028f;
	if (auto* Motion = Cast<UTPSLayeredAnimInstance>(GetMesh()->GetAnimInstance())) Motion->HoldContact(HitStop);
	CameraImpulse = bHeavyAttack ? 1.f : bStrong ? .65f : .34f;
	ImpactTime = Now;
}

void ATPSCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	Finisher->FrameCamera(OutResult);
	const float Age = (GetWorld()->GetTimeSeconds() - ImpactTime) / .16f;
	if (Age < 0 || Age >= 1 || IsDead()) return;
	const float Kick = CameraImpulse * ImpactCameraScale * FMath::Square(1.f - Age);
	OutResult.Rotation.Pitch += Kick * .94f * FMath::Sin(14.f * Age);
	OutResult.Rotation.Roll += Kick * .56f * FMath::Sin(20.f * Age);
	OutResult.FOV -= Kick * 1.3f;
}

void ATPSCharacter::TryPerfectDodge()
{
	if (!bIsDodging || GetNetMode() != NM_Standalone || GetWorld()->GetTimeSeconds() > PerfectWindowEnd) return;
	PerfectWindowEnd = -1.f;
	const double Now = GetWorld()->GetTimeSeconds();
	PerfectLabelEnd = Now + .6f;
	if (auto* Progression = GetProgression(); Progression && Now >= RefluxReady &&
		Progression->HasSpecial(ERPGSpecialOption::StarReflux) && SkillComponent->ReduceActiveCooldowns(1.5))
	{
		RefluxReady = Now + 4.0;
		Progression->Notify(TEXT("별빛 환류  ·  스킬 재사용 시간 -1.5초"), ERPGGrade::Epic);
	}
	// Never replace another system's playback rate.
	if (!FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(this), 1.f)) return;
	bOwnsSlowMotion = true;
	UGameplayStatics::SetGlobalTimeDilation(this, .4f);
	GetWorldTimerManager().SetTimer(PerfectTimer, this, &ATPSCharacter::EndPerfectDodge, .1f, false);
}

bool ATPSCharacter::ShowPerfectDodge() const
{
	return !IsDead() && GetWorld()->GetTimeSeconds() < PerfectLabelEnd;
}

void ATPSCharacter::EndPerfectDodge()
{
	if (!bOwnsSlowMotion) return;
	bOwnsSlowMotion = false;
	GetWorldTimerManager().ClearTimer(PerfectTimer);
	if (FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(this), .4f))
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
}

void ATPSCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	Parry->Reset();
	EndPerfectDodge();
	Super::EndPlay(Reason);
}
