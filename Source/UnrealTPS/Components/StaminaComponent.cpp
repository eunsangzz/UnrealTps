#include "StaminaComponent.h"

bool UStaminaComponent::CanSpend(float Amount) const { return FMath::IsFinite(Amount) && Amount >= 0 && Current >= Amount; }
bool UStaminaComponent::Spend(float Amount)
{
	if (!CanSpend(Amount)) return false;
	Current -= Amount;
	if (Amount > 0) TimeSinceSpend = 0;
	return true;
}
void UStaminaComponent::SetMaximum(float Value, bool bDead)
{
	if (!FMath::IsFinite(Value)) return;
	Value = FMath::Max(1.f, Value);
	Current = FMath::Clamp(Current + (bDead ? 0.f : Value - Maximum), 0.f, Value);
	Maximum = Value;
}
void UStaminaComponent::Update(float DeltaTime, bool bSprinting, bool bRecoveryBlocked, bool bDead)
{
	if (bDead || DeltaTime <= 0) return;
	if (bSprinting) { Spend(FMath::Min(Current, SprintCost * DeltaTime)); return; }
	const float Previous = TimeSinceSpend;
	TimeSinceSpend += DeltaTime;
	if (!bRecoveryBlocked)
	{
		const float RecoveryTime = FMath::Max(0.f, TimeSinceSpend - FMath::Max(Previous, RecoveryDelay));
		Current = FMath::Min(Maximum, Current + RecoveryTime * RecoveryRate);
	}
}
