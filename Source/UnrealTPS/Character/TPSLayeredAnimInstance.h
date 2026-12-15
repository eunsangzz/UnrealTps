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
	void PlaySequence(UAnimSequenceBase* Sequence, bool bLoop, float Rate = 1.f, bool bRestart = true, float BlendSeconds = .12f);
	// Authored offsets for the current sampled pose, applied before cross-fading.
	void SetDuelPose(float Guard, float Twist, float Crouch);
	void OverlayReaction(UAnimSequenceBase* Clip, float Fraction, float Weight);
	// Keep a flying rig's body at its component pivot despite offsets in individual clips.
	void AnchorBody(FName Bone) { Anchor=Bone; }
	void SetJogClips(UAnimSequenceBase* Forward, UAnimSequenceBase* Back, UAnimSequenceBase* Left, UAnimSequenceBase* Right);
	void PlayJog(UAnimSequenceBase* Forward, const FVector& LocalVelocity, float Rate);
	// Sample a non-looping clip using the combat clock, including pauses and skipped frames.
	void SampleSequence(UAnimSequenceBase* Sequence, float Fraction, float BlendSeconds = .12f);
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
	float GetLowerBodyWeight() const { return LowerBodyWeight; }
	void HoldContact(float Seconds) { ContactHold = Seconds; }
	float GetActionTime() const { return ActionTime; }
	UAnimSequenceBase* GetCurrentSequence() const { return CurrentSequence; }
private:
	UPROPERTY(Transient) TObjectPtr<UAnimSequenceBase> CurrentSequence;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> WalkForward;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> WalkBackward;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> WalkLeft;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> WalkRight;
	float BlendDuration = 0.f;
	float BlendElapsed = 0.f;
	bool bCapturePose = false;
	float ContactHold = 0.f;
	FVector DuelPose=FVector::ZeroVector;
	FName Anchor=NAME_None;
	UPROPERTY(Transient) TObjectPtr<UAnimSequenceBase> Reaction;
	float ReactionTime=0, ReactionWeight=0;
	float ActionTime = 0.f;
	float WalkPhase = 0.f;
	float PlayRate = 1.f;
	float LowerBodyWeight = 0.f;
	bool bLooping = true;
};
