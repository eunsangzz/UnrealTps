#include "DuelBoss.h"
#include "../Components/DuelComponents.h"
#include "../Components/HealthComponent.h"
#include "../Character/TPSCharacter.h"

ADuelBoss::ADuelBoss()
{
	Stagger=CreateDefaultSubobject<UStaggerComponent>(TEXT("Stagger"));
}

bool ADuelBoss::TryDeflect()
{
	if (!CanParry() || !Target.IsValid() || !Target->Parry->Deflect(this)) return false;
	InterruptPattern(EGuardianPhase::Parried);
	PhaseTime=ParryStun;
	RegisterHit(EStaggerHit::Parry);
	return true;
}

void ADuelBoss::ApplyFreeze(float Duration)
{
	if (Phase>=EGuardianPhase::Parried) return;
	if (!HasAuthority() || !FMath::IsFinite(Duration) || Duration <= 0 || Phase == EGuardianPhase::Dormant || HealthComponent->IsDead() || GetWorld()->GetTimeSeconds() < FreezeImmuneUntil) return;
	FreezeImmuneUntil = GetWorld()->GetTimeSeconds() + 5.f;
	Super::ApplyFreeze(FMath::Min(Duration,.3f));
}
void ADuelBoss::ApplySlow(float Fraction, float Duration)
{
	Super::ApplySlow(FMath::Clamp(Fraction,0.f,.15f),Duration);
}
bool ADuelBoss::Fighting(const ATPSCharacter* Hero) const
{
	return HasAuthority() && Hero && Target.Get()==Hero && !Hero->IsDead() && !HealthComponent->IsDead()
		&& Phase!=EGuardianPhase::Dormant && Phase!=EGuardianPhase::Dead;
}

void ADuelBoss::RegisterHit(EStaggerHit Hit)
{
	if (!Fighting(Target.Get())) return;
	if (Hit==EStaggerHit::Counter) RecoilTime=.32f;
	if (Stagger->Add(Hit) && !DeferStagger()) BeginStagger();
}

void ADuelBoss::BeginStagger()
{
	InterruptPattern(EGuardianPhase::StaggerEnter);
	RecoilTime=0;
	Stagger->Break();
	PhaseTime=.48f;
	Target->Parry->PlayIce(GetActorLocation()-FVector(0,0,122),.74f,.7f,true);
	DuelMotion();
}

bool ADuelBoss::StartFinisher()
{
	if (Phase!=EGuardianPhase::Staggered || !Fighting(Target.Get())) return false;
	Phase=EGuardianPhase::FinisherVictim;
	return true;
}

void ADuelBoss::EndFinisher()
{
	if (Phase!=EGuardianPhase::FinisherVictim && Phase!=EGuardianPhase::Staggered) return;
	Phase=EGuardianPhase::StaggerRecover;
	PhaseTime=.68f;
	Stagger->Recover();
}

void ADuelBoss::TickDuel(float Dt)
{
	PhaseTime-=Dt;
	RecoilTime=FMath::Max(0.f,RecoilTime-Dt);
	switch (Phase)
	{
	case EGuardianPhase::Parried:
		if (PhaseTime<=0 && !Target->Parry->IsCountering() && RecoilTime<=0) BeginObservation();
		break;
	case EGuardianPhase::StaggerEnter:
		if (PhaseTime>0) break;
		Phase=EGuardianPhase::Staggered;
		[[fallthrough]];
	case EGuardianPhase::Staggered:
		if (Stagger->GetRemaining()<=0) EndFinisher();
		break;
	case EGuardianPhase::StaggerRecover:
		if (PhaseTime<=0) BeginObservation();
		break;
	default: break;
	}
}
