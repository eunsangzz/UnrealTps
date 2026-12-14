#include "TPSLayeredAnimInstance.h"
#include "TPSCharacter.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequenceBase.h"
#include "AnimNodes/AnimNode_SequenceEvaluator.h"
#include "AnimNodes/AnimNode_LayeredBoneBlend.h"
#include "AnimNodes/AnimNode_TwoWayBlend.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

struct FTPSLayeredAnimProxy : FAnimInstanceProxy
{
	FAnimNode_SequenceEvaluator_Standalone Action;
	FAnimNode_SequenceEvaluator_Standalone Walk;
	FAnimNode_SequenceEvaluator_Standalone Strafe;
	FAnimNode_TwoWayBlend Direction;
	// Capture the last evaluated pose, including interrupted blends, on the animation thread.
	TArray<FTransform> LastPose;
	TArray<FTransform> BlendFrom;
	uint16 BoneSerial = 0;
	float BlendAlpha = 1.f;
	bool bCapturePose = false;
	bool bUseLayers;
	FAnimNode_LayeredBoneBlend Layers;
	explicit FTPSLayeredAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance), bUseLayers(Instance->GetTypedOuter<ATPSCharacter>() != nullptr)
	{
		Action.SetTeleportToExplicitTime(true);
		if (!bUseLayers) return;
		Direction.A.SetLinkNode(&Walk);
		Direction.B.SetLinkNode(&Strafe);
		Layers.BasePose.SetLinkNode(&Action);
		Layers.AddPose();
		Layers.BlendPoses[0].SetLinkNode(&Direction);
		FBranchFilter Root;
		Root.BoneName = TEXT("root");
		Root.BlendDepth = 1;
		FBranchFilter UpperBody;
		UpperBody.BoneName = TEXT("spine_01");
		UpperBody.BlendDepth = -1;
		Layers.LayerSetup[0].BranchFilters = { Root, UpperBody };
		Layers.bMeshSpaceRotationBlend = true;
		Layers.BlendWeights[0] = 0.f;
		Strafe.SetTeleportToExplicitTime(true);
		Walk.SetTeleportToExplicitTime(true);
	}
	virtual FAnimNode_Base* GetCustomRootNode() override
	{
		if (bUseLayers) return &Layers;
		return &Action;
	}
	virtual void GetCustomNodes(TArray<FAnimNode_Base*>& Nodes) override
	{
		Nodes = { &Action };
		if (bUseLayers) Nodes.Append({ &Walk, &Strafe, &Direction, &Layers });
	}
	virtual bool Evaluate(FPoseContext& Output) override
	{
		EvaluateAnimationNode(Output);
		const uint16 Serial = Output.Pose.GetBoneContainer().GetSerialNumber();
		if (Serial != BoneSerial)
		{
			LastPose.Reset();
			BlendFrom.Reset();
			BoneSerial = Serial;
		}
		if (bCapturePose)
		{
			Swap(BlendFrom, LastPose);
			bCapturePose = false;
		}
		if (BlendAlpha < 1.f && BlendFrom.Num() == Output.Pose.GetNumBones())
		{
			for (FCompactPoseBoneIndex Index : Output.Pose.ForEachBoneIndex())
			{
				const FTransform Target = Output.Pose[Index];
				Output.Pose[Index].Blend(BlendFrom[Index.GetInt()], Target, BlendAlpha);
			}
		}
		LastPose = Output.Pose.GetBones();
		return true;
	}
};

UTPSLayeredAnimInstance::UTPSLayeredAnimInstance()
{
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Forward(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Jog_Fwd.Jog_Fwd"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Backward(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Jog_Bwd.Jog_Bwd"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Left(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Jog_Left.Jog_Left"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Right(TEXT("/Game/ParagonAurora/Characters/Heroes/Aurora/Animations/Jog_Right.Jog_Right"));
	WalkForward = Forward.Object;
	WalkBackward = Backward.Object;
	WalkLeft = Left.Object;
	WalkRight = Right.Object;
}

FAnimInstanceProxy* UTPSLayeredAnimInstance::CreateAnimInstanceProxy() { return new FTPSLayeredAnimProxy(this); }
void UTPSLayeredAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }

void UTPSLayeredAnimInstance::PlaySequence(UAnimSequenceBase* Sequence, bool bLoop, float Rate, bool bRestart, float BlendSeconds)
{
	if (!Sequence) return;
	if (bRestart || CurrentSequence != Sequence)
	{
		BlendDuration = CurrentSequence ? BlendSeconds : 0.f;
		BlendElapsed = 0.f;
		bCapturePose = true;
		ActionTime = 0.f;
		ContactHold = 0.f;
	}
	CurrentSequence = Sequence;
	bLooping = bLoop;
	PlayRate = Rate;
}

void UTPSLayeredAnimInstance::PlayJog(UAnimSequenceBase* Forward, const FVector& Velocity, float Rate)
{
	// The capsule can still face sideways or backwards while turning toward new input.
	UAnimSequenceBase* Jog = FMath::Abs(Velocity.X) >= FMath::Abs(Velocity.Y)
		? (Velocity.X >= 0 ? Forward : WalkBackward.Get())
		: (Velocity.Y >= 0 ? WalkRight.Get() : WalkLeft.Get());
	if (!Jog) Jog = Forward;
	const bool bChangingStep = CurrentSequence == Forward || CurrentSequence == WalkBackward
		|| CurrentSequence == WalkRight || CurrentSequence == WalkLeft;
	if (CurrentSequence == Jog)
	{
		PlayRate = Rate;
		return;
	}
	const float Phase = bChangingStep && CurrentSequence ? ActionTime / FMath::Max(.001f, CurrentSequence->GetPlayLength()) : 0.f;
	PlaySequence(Jog, true, Rate, false, .1f);
	if (bChangingStep && Jog) ActionTime = Phase * Jog->GetPlayLength();
}

void UTPSLayeredAnimInstance::SampleSequence(UAnimSequenceBase* Sequence, float Fraction, float BlendSeconds)
{
	if (!Sequence) return;
	PlaySequence(Sequence, false, 0.f, false, BlendSeconds);
	ActionTime = Sequence->GetPlayLength() * FMath::Clamp(Fraction, 0.f, 1.f);
}

void UTPSLayeredAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (!CurrentSequence) return;
	const float Length = FMath::Max(CurrentSequence->GetPlayLength(), KINDA_SMALL_NUMBER);
	const float Hold = FMath::Min(DeltaSeconds, ContactHold);
	ContactHold -= Hold;
	ActionTime += (DeltaSeconds - Hold) * PlayRate;
	ActionTime = bLooping ? FMath::Fmod(ActionTime, Length) : FMath::Min(ActionTime, Length);
	FTPSLayeredAnimProxy& Proxy = GetProxyOnGameThread<FTPSLayeredAnimProxy>();
	Proxy.Action.SetSequence(CurrentSequence);
	Proxy.Action.SetShouldLoop(bLooping);
	Proxy.Action.SetExplicitTime(ActionTime);
	BlendElapsed += DeltaSeconds;
	Proxy.BlendAlpha = BlendDuration > 0.f ? FMath::SmoothStep(0.f, BlendDuration, BlendElapsed) : 1.f;
	Proxy.bCapturePose |= bCapturePose;
	bCapturePose = false;
	if (!Proxy.bUseLayers) return;

	const ATPSCharacter* Player = Cast<ATPSCharacter>(TryGetPawnOwner());
	const FVector LocalVelocity = Player ? Player->GetActorTransform().InverseTransformVectorNoScale(Player->GetVelocity()) : FVector::ZeroVector;
	const float Speed = LocalVelocity.Size2D();
	const bool bLayer = Player && !Player->IsDead() && Player->GetCharacterMovement()->IsMovingOnGround()
		&& (Player->IsChargingHeavy() || Player->IsHeavyAttacking()) && Speed > 5.f;
	// Death, dodge and other actions must immediately regain their full-body pose.
	const bool bHeavy = Player && !Player->IsDead() && (Player->IsChargingHeavy() || Player->IsHeavyAttacking());
	LowerBodyWeight = bHeavy ? FMath::FInterpConstantTo(LowerBodyWeight, bLayer ? 1.f : 0.f, DeltaSeconds, 10.f) : 0.f;
	UAnimSequenceBase* Walking = LocalVelocity.X >= 0.f ? WalkForward.Get() : WalkBackward.Get();
	UAnimSequenceBase* Strafing = LocalVelocity.Y >= 0.f ? WalkRight.Get() : WalkLeft.Get();
	if (!Walking || !Strafing) { Proxy.Layers.BlendWeights[0] = 0.f; return; }
	const float WalkLength = FMath::Max(Walking->GetPlayLength(), KINDA_SMALL_NUMBER);
	if (Speed > 5.f)
	{
		WalkPhase = FMath::Fmod(WalkPhase + DeltaSeconds * FMath::Clamp(Speed / 350.f, .25f, 1.8f) / WalkLength, 1.f);
		Proxy.Direction.Alpha = FMath::Square(LocalVelocity.Y / Speed);
	}
	Proxy.Walk.SetSequence(Walking);
	Proxy.Walk.SetExplicitTime(WalkPhase * WalkLength);
	Proxy.Strafe.SetSequence(Strafing);
	Proxy.Strafe.SetExplicitTime(WalkPhase * Strafing->GetPlayLength());
	Proxy.Layers.BlendWeights[0] = LowerBodyWeight;
}
