#include "TPSLayeredAnimInstance.h"
#include "TPSCharacter.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequenceBase.h"
#include "AnimNodes/AnimNode_SequenceEvaluator.h"
#include "AnimNodes/AnimNode_LayeredBoneBlend.h"
#include "AnimNodes/AnimNode_TwoWayBlend.h"
#include "AnimNodes/AnimNode_ApplyAdditive.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

struct FTPSLayeredAnimProxy : FAnimInstanceProxy
{
	FAnimNode_SequenceEvaluator_Standalone Action;
	FAnimNode_SequenceEvaluator_Standalone Hit;
	FAnimNode_ApplyAdditive Overlay;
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
	FVector Offsets=FVector::ZeroVector;
	FName Anchor=NAME_None;

	void PoseDuel(FPoseContext& Output)
	{
		if (Offsets.IsNearlyZero()) return;
		const FBoneContainer& Bones=Output.Pose.GetBoneContainer();
		auto Rotate=[&](FName Bone, FRotator Delta)
		{
			const auto Index=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Bone)));
			if (!Index.IsValid()) return;
			auto& Local=Output.Pose[Index];
			Local.SetRotation((Local.GetRotation()*Delta.Quaternion()).GetNormalized());
		};
		const float Guard=Offsets.X, Twist=Offsets.Y, Bend=Offsets.Z;
		Rotate(TEXT("spine_01"),FRotator(0, Twist*6, Bend*6));
		Rotate(TEXT("spine_02"),FRotator(0, Twist*9, Bend*9));
		Rotate(TEXT("spine_03"),FRotator(0, Twist*7, Bend*7));
		if (bUseLayers)
		{
			Rotate(TEXT("clavicle_r"),FRotator(Guard*8,Guard*7,0));
			Rotate(TEXT("upperarm_r"),FRotator(-Guard*14,Guard*17,Guard*8));
			Rotate(TEXT("lowerarm_r"),FRotator(0,Guard*24,0));
			Rotate(TEXT("upperarm_l"),FRotator(Guard*10,-Guard*12,0));
			Rotate(TEXT("lowerarm_l"),FRotator(0,-Guard*18,0));
		}
		else
		{
			Rotate(TEXT("head"),FRotator(0,0,Bend*9));
			Rotate(TEXT("thigh_r"),FRotator(0,Bend*8,0));
			Rotate(TEXT("calf_r"),FRotator(0,-Bend*14,0));
		}
	}
	FAnimNode_LayeredBoneBlend Layers;
	explicit FTPSLayeredAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance), bUseLayers(Instance->GetTypedOuter<ATPSCharacter>() != nullptr)
	{
		Action.SetTeleportToExplicitTime(true);
		if (!bUseLayers)
		{
			Hit.SetTeleportToExplicitTime(true);
			Overlay.Base.SetLinkNode(&Action);
			Overlay.Additive.SetLinkNode(&Hit);
			Overlay.Alpha=0;
			return;
		}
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
		return &Overlay;
	}
	virtual void GetCustomNodes(TArray<FAnimNode_Base*>& Nodes) override
	{
		Nodes = { &Action };
		if (bUseLayers) Nodes.Append({ &Walk, &Strafe, &Direction, &Layers });
		else Nodes.Append({ &Hit, &Overlay });
	}
	virtual bool Evaluate(FPoseContext& Output) override
	{
		EvaluateAnimationNode(Output);
		PoseDuel(Output);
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
		if (!Anchor.IsNone())
		{
			// Remove the accumulated translation after blending, preserving rotation and wing motion.
			const FBoneContainer& Bones=Output.Pose.GetBoneContainer();
			auto Index=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Anchor)));
			FVector Pivot=FVector::ZeroVector;
			while (Index.IsValid())
			{
				Pivot=Output.Pose[Index].TransformPosition(Pivot);
				Index=Bones.GetParentBoneIndex(Index);
			}
			Output.Pose[FCompactPoseBoneIndex(0)].AddToTranslation(-Pivot);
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
	DuelPose=FVector::ZeroVector;
	ReactionWeight=0;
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

void UTPSLayeredAnimInstance::SetJogClips(UAnimSequenceBase* Forward, UAnimSequenceBase* Back, UAnimSequenceBase* Left, UAnimSequenceBase* Right)
{
	WalkForward = Forward;
	WalkBackward = Back;
	WalkLeft = Left;
	WalkRight = Right;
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

void UTPSLayeredAnimInstance::OverlayReaction(UAnimSequenceBase* Clip, float Fraction, float Weight)
{
	if (!Clip || !Clip->IsValidAdditive()) return;
	Reaction=Clip;
	ReactionTime=Clip->GetPlayLength()*FMath::Clamp(Fraction,0.f,1.f);
	ReactionWeight=FMath::Clamp(Weight,0.f,1.f);
}

void UTPSLayeredAnimInstance::SetDuelPose(float Guard, float Twist, float Crouch)
{
	DuelPose=FVector(Guard,Twist,Crouch);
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
	Proxy.Anchor=Anchor;
	Proxy.Offsets=DuelPose;
	Proxy.Action.SetSequence(CurrentSequence);
	Proxy.Action.SetShouldLoop(bLooping);
	Proxy.Action.SetExplicitTime(ActionTime);
	BlendElapsed += DeltaSeconds;
	Proxy.BlendAlpha = BlendDuration > 0.f ? FMath::SmoothStep(0.f, BlendDuration, BlendElapsed) : 1.f;
	Proxy.bCapturePose |= bCapturePose;
	bCapturePose = false;
	if (!Proxy.bUseLayers)
	{
		Proxy.Overlay.Alpha=ReactionWeight;
		Proxy.Hit.SetSequence(Reaction);
		Proxy.Hit.SetShouldLoop(false);
		Proxy.Hit.SetExplicitTime(ReactionTime);
		return;
	}

	const ATPSCharacter* Player = Cast<ATPSCharacter>(TryGetPawnOwner());
	const FVector LocalVelocity = Player ? Player->GetActorTransform().InverseTransformVectorNoScale(Player->GetVelocity()) : FVector::ZeroVector;
	const float Speed = LocalVelocity.Size2D();
	const bool bMobileAttack = Player && !Player->IsDead() && (Player->IsChargingHeavy() || Player->IsHeavyAttacking()
		|| (Player->IsArcher() && Player->GetComboStep() > 0));
	const bool bLayer = bMobileAttack && Player->GetCharacterMovement()->IsMovingOnGround() && Speed > 5.f;
	LowerBodyWeight = bMobileAttack ? FMath::FInterpConstantTo(LowerBodyWeight, bLayer ? 1.f : 0.f, DeltaSeconds, 10.f) : 0.f;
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
