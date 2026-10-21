#include "TPSLayeredAnimInstance.h"
#include "TPSCharacter.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequenceBase.h"
#include "AnimNodes/AnimNode_SequenceEvaluator.h"
#include "AnimNodes/AnimNode_LayeredBoneBlend.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

struct FTPSLayeredAnimProxy : FAnimInstanceProxy
{
	FAnimNode_SequenceEvaluator_Standalone Action;
	FAnimNode_SequenceEvaluator_Standalone Walk;
	FAnimNode_LayeredBoneBlend Layers;
	explicit FTPSLayeredAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance)
	{
		Layers.BasePose.SetLinkNode(&Action);
		Layers.AddPose();
		Layers.BlendPoses[0].SetLinkNode(&Walk);
		FBranchFilter Root;
		Root.BoneName = TEXT("root");
		Root.BlendDepth = 1;
		FBranchFilter UpperBody;
		UpperBody.BoneName = TEXT("spine_01");
		UpperBody.BlendDepth = -1;
		Layers.LayerSetup[0].BranchFilters = { Root, UpperBody };
		Layers.bMeshSpaceRotationBlend = true;
		Layers.BlendWeights[0] = 0.f;
		Action.SetTeleportToExplicitTime(true);
		Walk.SetTeleportToExplicitTime(true);
	}
	virtual FAnimNode_Base* GetCustomRootNode() override { return &Layers; }
	virtual void GetCustomNodes(TArray<FAnimNode_Base*>& Nodes) override { Nodes = { &Action, &Walk, &Layers }; }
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

void UTPSLayeredAnimInstance::PlaySequence(UAnimSequenceBase* Sequence, bool bLoop, float Rate, bool bRestart)
{
	if (!Sequence) return;
	if (bRestart || CurrentSequence != Sequence) ActionTime = 0.f;
	CurrentSequence = Sequence;
	bLooping = bLoop;
	PlayRate = Rate;
}

void UTPSLayeredAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (!CurrentSequence) return;
	const float Length = FMath::Max(CurrentSequence->GetPlayLength(), KINDA_SMALL_NUMBER);
	ActionTime += DeltaSeconds * PlayRate;
	ActionTime = bLooping ? FMath::Fmod(ActionTime, Length) : FMath::Min(ActionTime, Length);
	const ATPSCharacter* Player = Cast<ATPSCharacter>(TryGetPawnOwner());
	const FVector LocalVelocity = Player ? Player->GetActorTransform().InverseTransformVectorNoScale(Player->GetVelocity()) : FVector::ZeroVector;
	const float Speed = LocalVelocity.Size2D();
	const bool bLayer = Player && !Player->IsDead() && Player->GetCharacterMovement()->IsMovingOnGround()
		&& (Player->IsChargingHeavy() || Player->IsHeavyAttacking()) && Speed > 5.f;
	// Death, dodge and other actions must immediately regain their full-body pose.
	const bool bHeavy = Player && !Player->IsDead() && (Player->IsChargingHeavy() || Player->IsHeavyAttacking());
	LowerBodyWeight = bHeavy ? FMath::FInterpConstantTo(LowerBodyWeight, bLayer ? 1.f : 0.f, DeltaSeconds, 10.f) : 0.f;
	UAnimSequenceBase* Walking = FMath::Abs(LocalVelocity.X) >= FMath::Abs(LocalVelocity.Y)
		? (LocalVelocity.X >= 0.f ? WalkForward.Get() : WalkBackward.Get())
		: (LocalVelocity.Y >= 0.f ? WalkRight.Get() : WalkLeft.Get());
	if (!Walking) { Walking = CurrentSequence; LowerBodyWeight = 0.f; }
	const float WalkLength = FMath::Max(Walking->GetPlayLength(), KINDA_SMALL_NUMBER);
	if (Speed > 5.f) WalkPhase = FMath::Fmod(WalkPhase + DeltaSeconds * FMath::Clamp(Speed / 350.f, 0.25f, 1.8f) / WalkLength, 1.f);
	FTPSLayeredAnimProxy& Proxy = GetProxyOnGameThread<FTPSLayeredAnimProxy>();
	Proxy.Action.SetSequence(CurrentSequence);
	Proxy.Action.SetExplicitTime(ActionTime);
	Proxy.Walk.SetSequence(Walking);
	Proxy.Walk.SetExplicitTime(WalkPhase * WalkLength);
	Proxy.Layers.BlendWeights[0] = LowerBodyWeight;
}
