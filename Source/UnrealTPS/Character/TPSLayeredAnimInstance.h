#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "TPSLayeredAnimInstance.generated.h"

// Native animation graph: preserve the action above spine_01 while blending
// directional locomotion into the root, pelvis and legs during heavy attacks.
UCLASS(Transient)
class UNREALTPS_API UTPSLayeredAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	UTPSLayeredAnimInstance();
	void PlaySequence(UAnimSequenceBase* Sequence, bool bLoop, float Rate = 1.f, bool bRestart = true);
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
	float GetLowerBodyWeight() const { return LowerBodyWeight; }
	float GetActionTime() const { return ActionTime; }
	UAnimSequenceBase* GetCurrentSequence() const { return CurrentSequence; }
private:
	UPROPERTY(Transient) TObjectPtr<UAnimSequenceBase> CurrentSequence;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> WalkForward;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> WalkBackward;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> WalkLeft;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> WalkRight;
	float ActionTime = 0.f;
	float WalkPhase = 0.f;
	float PlayRate = 1.f;
	float LowerBodyWeight = 0.f;
	bool bLooping = true;
};
