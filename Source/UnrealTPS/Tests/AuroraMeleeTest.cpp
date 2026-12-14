#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../Character/TPSCharacter.h"
#include "../Character/TPSLayeredAnimInstance.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "../Enemy/EnemyCharacter.h"

#include "Animation/BlendSpace.h"
#include "TimerManager.h"
#include "../Components/HealthComponent.h"
#include "../Components/WeaponComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAuroraMeleeTest, "UnrealTPS.Aurora.MeleeControls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAuroraMeleeTest::RunTest(const FString& Parameters)
{
	const UWorld::InitializationValues Values = UWorld::InitializationValues().AllowAudioPlayback(false)
		.CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	Context.OwningGameInstance = GameInstance;
	World->SetGameInstance(GameInstance);
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->BeginPlay();
	ATPSCharacter* Player = World->SpawnActor<ATPSCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
	Player->DispatchBeginPlay();
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	TestNull(TEXT("No firearm equipped"), Player->GetWeaponComponent()->CurrentWeapon.Get());
	TestTrue(TEXT("Aurora mesh"), Player->GetMesh()->GetSkeletalMeshAsset()->GetPathName().Contains(TEXT("ParagonAurora")));
	TestEqual(TEXT("Three combo animations"), Player->ComboAnimations.Num(), 3);
	TArray<UAnimSequenceBase*> Animations = {Player->IdleAnimation, Player->MoveAnimation,
		Player->DodgeAnimation, Player->HeavyAttackAnimation, Player->ChargeAnimation, Player->DeathAnimation};
	for (UAnimSequenceBase* Animation : Player->ComboAnimations) Animations.Add(Animation);
	for (UAnimSequenceBase* Animation : Animations)
	{
		if (TestNotNull(TEXT("Animation exists"), Animation))
		{
			TestEqual(TEXT("Animation uses Aurora skeleton"), Animation->GetSkeleton(), Player->GetMesh()->GetSkeletalMeshAsset()->GetSkeleton());
			AddInfo(FString::Printf(TEXT("%s: %.3fs"), *Animation->GetName(), Animation->GetPlayLength()));
		}
	}
	TestEqual(TEXT("Dodge supports eight directions"),Player->DirectionalDodges.Num(),8);
	for (int32 Index=1;Index<Player->DirectionalDodges.Num();++Index)
	{
		UAnimSequenceBase* Clip=Player->DirectionalDodges[Index];
		if (TestNotNull(TEXT("Directional roll exists"),Clip))
			TestEqual(TEXT("Directional roll skeleton"),Clip->GetSkeleton(),Player->DodgeAnimation->GetSkeleton());
	}
	Player->StartFire();
	TestEqual(TEXT("First click starts first attack"), Player->GetComboStep(), 1);
	Player->UpdateMelee(Player->AttackDuration + 0.01f);
	TestEqual(TEXT("Hold chains second attack"), Player->GetComboStep(), 2);
	Player->UpdateMelee(Player->AttackDuration + 0.01f);
	TestEqual(TEXT("Hold chains third attack"), Player->GetComboStep(), 3);
	Player->UpdateMelee(Player->AttackDuration + 0.01f);
	TestEqual(TEXT("Held combo loops back to first"), Player->GetComboStep(), 1);
	Player->StopFire();
	Player->UpdateMelee(Player->AttackDuration + 0.01f);
	TestFalse(TEXT("Release finishes current swing then stops"), Player->bMeleeAttacking);
	Player->StartHeavyCharge();
	if (auto* Layered = Cast<UTPSLayeredAnimInstance>(Player->GetMesh()->GetAnimInstance()))
	{
		USkeletalMeshComponent* Mesh = Player->GetMesh();
		TestTrue(TEXT("Aurora lower body root exists"),Mesh->GetBoneIndex(TEXT("root")) != INDEX_NONE);
		TestTrue(TEXT("Aurora upper body boundary exists"),Mesh->GetBoneIndex(TEXT("spine_01")) != INDEX_NONE);
		Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Player->GetCharacterMovement()->Velocity = FVector(150,0,0);
		Mesh->TickAnimation(0.2f,false);
		Mesh->RefreshBoneTransforms();
		TestTrue(TEXT("Moving charge enables leg animation"),Layered->GetLowerBodyWeight() > 0.99f);
		TestEqual(TEXT("Upper body keeps charge sequence"),Layered->GetCurrentSequence(),Player->ChargeAnimation.Get());
		AActor* ReferenceActor = World->SpawnActor<AActor>();
		USkeletalMeshComponent* Reference = NewObject<USkeletalMeshComponent>(ReferenceActor);
		ReferenceActor->SetRootComponent(Reference);
		Reference->SetSkeletalMeshAsset(Mesh->GetSkeletalMeshAsset());
		Reference->RegisterComponent();
		Reference->PlayAnimation(Player->ChargeAnimation,true);
		Reference->GetSingleNodeInstance()->SetPosition(Layered->GetActionTime(),false);
		Reference->TickAnimation(0.f,false);
		Reference->RefreshBoneTransforms();
		TestTrue(TEXT("Layering preserves upper body action rotation"),Mesh->GetBoneQuaternion(TEXT("spine_03"),EBoneSpaces::ComponentSpace).Equals(Reference->GetBoneQuaternion(TEXT("spine_03"),EBoneSpaces::ComponentSpace),0.001f));
		TestFalse(TEXT("Leg pose differs from stationary charge"),Mesh->GetBoneQuaternion(TEXT("calf_l"),EBoneSpaces::ComponentSpace).Equals(Reference->GetBoneQuaternion(TEXT("calf_l"),EBoneSpaces::ComponentSpace),0.001f));
		ReferenceActor->Destroy();
		Player->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		Mesh->TickAnimation(0.2f,false);
		Mesh->RefreshBoneTransforms();
		TestEqual(TEXT("Stopping disables walking legs"),Layered->GetLowerBodyWeight(),0.f);
	}
	else AddError(TEXT("Missing layered player animation instance"));
	Player->UpdateMelee(0.3f);
	TestTrue(TEXT("Charge progress visible"), Player->GetChargePercent() > 0.0f);
	Player->StopHeavyCharge();
	TestFalse(TEXT("Early release cancels"), Player->bChargingHeavy);
	TestFalse(TEXT("Early release does not attack"), Player->bMeleeAttacking);
	Player->StartHeavyCharge();
	Player->UpdateMelee(Player->HeavyChargeTime);
	TestTrue(TEXT("Holding threshold fires heavy attack"), Player->IsHeavyAttacking());
	TestTrue(TEXT("Heavy swing permits slow movement"),Player->GetCharacterMovement()->MaxWalkSpeed > 0.f);
	if (auto* Layered = Cast<UTPSLayeredAnimInstance>(Player->GetMesh()->GetAnimInstance()))
	{
		Player->GetCharacterMovement()->Velocity = FVector(0,150,0);
		Player->GetMesh()->TickAnimation(0.2f,false);
		Player->GetMesh()->RefreshBoneTransforms();
		TestTrue(TEXT("Heavy swing enables moving legs"),Layered->GetLowerBodyWeight() > 0.99f);
		TestEqual(TEXT("Heavy swing keeps upper body attack"),Layered->GetCurrentSequence(),Player->HeavyAttackAnimation.Get());
	}
	Player->UpdateMelee(Player->AttackDuration + 0.01f);
	Player->UpdateMelee(2.0f);
	TestFalse(TEXT("Heavy attack fires once per press"), Player->bMeleeAttacking);
	Player->StopHeavyCharge();
	Player->StartSprint();
	TestEqual(TEXT("Shift enables sprint"), Player->GetCharacterMovement()->MaxWalkSpeed, Player->SprintSpeed);
	Player->StopSprint();
	TestEqual(TEXT("Release returns to walk"), Player->GetCharacterMovement()->MaxWalkSpeed, Player->WalkSpeed);
	Player->StartHeavyCharge();
	Player->Dodge();
	TestTrue(TEXT("Space starts dodge"), Player->bIsDodging);
	TestFalse(TEXT("Dodge cancels charge"), Player->bChargingHeavy);
	Player->StartFire();
	TestFalse(TEXT("Cannot attack during dodge"), Player->bMeleeAttacking);
	Player->EndDodge();
	TestTrue(TEXT("Dodge ends at rest"), Player->GetVelocity().IsNearlyZero());
	Player->ResetDodgeCooldown();
	Player->CachedMoveDirection = FVector::RightVector;
	Player->Dodge();
	TestTrue(TEXT("Side dodge preserves facing"), Player->GetActorForwardVector().Equals(FVector::ForwardVector));
	auto* Roll = CastChecked<UTPSLayeredAnimInstance>(Player->GetMesh()->GetAnimInstance());
	TestTrue(TEXT("Side dodge uses matching clip"), Roll->GetCurrentSequence()->GetName().EndsWith(TEXT("_Right")));
	Player->CachedMoveDirection = FVector::RightVector;
	Player->EndDodge();
	TestTrue(TEXT("Held direction carries into walking speed"), Player->GetVelocity().Equals(FVector::RightVector * Player->WalkSpeed, .1));
	Player->CachedMoveDirection = FVector::ZeroVector;
	Player->GetCharacterMovement()->StopMovementImmediately();

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform EnemyTransform(FRotator::ZeroRotator, FVector(140, 0, 100));
	AEnemyCharacter* Enemy = World->SpawnActorDeferred<AEnemyCharacter>(AEnemyCharacter::StaticClass(), EnemyTransform,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Enemy->AIControllerClass = nullptr;
	Enemy->AutoPossessAI = EAutoPossessAI::Disabled;
	Enemy->FinishSpawning(EnemyTransform);
	Enemy->DispatchBeginPlay();
	TestTrue(TEXT("Enemy health initialized"), Enemy->HealthComponent->HasBegunPlay());
	TestTrue(TEXT("Enemy damage event bound"), Enemy->OnTakeAnyDamage.IsBound());
	Player->BeginMeleeAttack(false);
	const float Before = Enemy->HealthComponent->GetCurrentHealth();
	Player->TraceMeleeHit();
	TestTrue(TEXT("First contact holds the swing"), Player->HitStop > 0.f);
	TestEqual(TEXT("One damage label"), Player->GetHitNumbers().Num(), 1);
	TestTrue(TEXT("Collision sweep finds enemy"), Player->HitActors.Contains(Enemy));
	TestEqual(TEXT("Nearby enemy takes melee damage"), Enemy->HealthComponent->GetCurrentHealth(), Before - Player->LightAttackDamage);
	Player->TraceMeleeHit();
	TestEqual(TEXT("Repeated traces have no feedback"), Player->GetHitNumbers().Num(), 1);
	TestEqual(TEXT("Each swing hits an enemy only once"), Enemy->HealthComponent->GetCurrentHealth(), Before - Player->LightAttackDamage);
	Enemy->SetActorLocation(FVector(500, 0, 100));
	Player->BeginMeleeAttack(false);
	Player->TraceMeleeHit();
	TestEqual(TEXT("Distant enemy cannot be hit"), Enemy->HealthComponent->GetCurrentHealth(), Before - Player->LightAttackDamage);
	Enemy->SetActorLocation(FVector(-100, 0, 100));
	Player->TraceMeleeHit();
	TestEqual(TEXT("Enemy behind player cannot be hit"), Enemy->HealthComponent->GetCurrentHealth(), Before - Player->LightAttackDamage);
	Enemy->SetActorLocation(FVector(140, 0, 100));
	AActor* Wall = World->SpawnActor<AActor>();
	UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(10, 100, 100));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->RegisterComponent();
	Wall->SetActorLocation(FVector(70, 0, 100));
	Player->TraceMeleeHit();
	TestEqual(TEXT("Wall blocks melee damage"), Enemy->HealthComponent->GetCurrentHealth(), Before - Player->LightAttackDamage);
	Player->HandleCombatEnded();
	TestFalse(TEXT("Combat end cancels attacks"), Player->bMeleeAttacking);
	TestFalse(TEXT("Combat end clears held input"), Player->bLightHeld);
	for (UClass* EnemyClass : { AMeleeEnemyCharacter::StaticClass(), ARangedEnemyCharacter::StaticClass() })
	{
		const FTransform TestTransform(FVector(2500,0,100));
		AEnemyCharacter* AnimatedEnemy = World->SpawnActorDeferred<AEnemyCharacter>(EnemyClass,TestTransform,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		AnimatedEnemy->AIControllerClass = nullptr;
		AnimatedEnemy->AutoPossessAI = EAutoPossessAI::Disabled;
		AnimatedEnemy->FinishSpawning(TestTransform);
		AnimatedEnemy->Tick(0.1f);
		UAnimSingleNodeInstance* Animation = AnimatedEnemy->GetMesh()->GetSingleNodeInstance();
		if (!TestNotNull(TEXT("Enemy animation initialized"),Animation)) continue;
		TestNotNull(TEXT("Enemy idle or blend space assigned"),Animation->GetAnimationAsset());
		AnimatedEnemy->GetCharacterMovement()->Velocity = FVector(400,0,0);
		AnimatedEnemy->Tick(0.1f);
		Animation = AnimatedEnemy->GetMesh()->GetSingleNodeInstance();
		if (EnemyClass == ARangedEnemyCharacter::StaticClass())
		{
			TestEqual(TEXT("Ranged enemy uses running animation"),Animation->GetAnimationAsset()->GetFName(),FName(TEXT("Jog_Fwd_Combat")));
			Animation->SetPosition(0.25f,false);
			AnimatedEnemy->Tick(0.1f);
			TestEqual(TEXT("Enemy movement does not restart clip each tick"),Animation->GetCurrentTime(),0.25f);
		}
		else
		{
			UBlendSpace* Blend=Cast<UBlendSpace>(Animation->GetAnimationAsset());
			if (TestNotNull(TEXT("Melee movement blend space exists"),Blend))
			{
				TestEqual(TEXT("Melee X axis is direction"),Blend->GetBlendParameter(0).DisplayName,FString(TEXT("Direction")));
				TestEqual(TEXT("Melee Y axis is speed"),Blend->GetBlendParameter(1).DisplayName,FString(TEXT("Speed")));
				FVector Input,Filtered;
				Animation->GetBlendSpaceState(Input,Filtered);
				TestTrue(TEXT("Forward chase feeds speed to Y"),Input.Equals(FVector(0,400,0),.01f));
				AnimatedEnemy->GetCharacterMovement()->Velocity=FVector(0,200,0);
				AnimatedEnemy->Tick(.1f); Animation->GetBlendSpaceState(Input,Filtered);
				TestTrue(TEXT("Sideways movement feeds direction and actual speed"),Input.Equals(FVector(90,200,0),.01f));
				AnimatedEnemy->GetCharacterMovement()->Velocity=FVector::ZeroVector;
				AnimatedEnemy->Tick(.1f); Animation->GetBlendSpaceState(Input,Filtered);
				TestTrue(TEXT("Stopping returns to idle input"),Input.IsNearlyZero());
				AnimatedEnemy->GetCharacterMovement()->Velocity=FVector(400,0,0);
				AnimatedEnemy->Tick(.1f);
				USkeletalMeshComponent* Mesh=AnimatedEnemy->GetMesh();
				Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
				for (int32 Frame=0;Frame<6;++Frame) { Mesh->TickAnimation(.1f,false); Mesh->RefreshBoneTransforms(); }
				TArray<FName> Bones; Mesh->GetBoneNames(Bones);
				TMap<FName,FQuat> LegPose;
				for (FName Bone : Bones)
				{
					const FString Name=Bone.ToString().ToLower();
					if (Name.Contains(TEXT("thigh")) || Name.Contains(TEXT("calf")) || Name.Contains(TEXT("foot")) || Name.Contains(TEXT("leg")))
						LegPose.Add(Bone,Mesh->GetBoneQuaternion(Bone,EBoneSpaces::ComponentSpace));
				}
				Mesh->TickAnimation(.2f,false); Mesh->RefreshBoneTransforms();
				bool bLegsMoved=false;
				for (const auto& Bone : LegPose) bLegsMoved |= !Bone.Value.Equals(Mesh->GetBoneQuaternion(Bone.Key,EBoneSpaces::ComponentSpace),.01f);
				TestTrue(TEXT("Running evaluates changing leg poses, not a sliding idle"),bLegsMoved);
			}
		}
		AnimatedEnemy->PlayAttackAnimation();
		TestTrue(TEXT("Enemy attack sequence assigned"),Cast<UAnimSequenceBase>(AnimatedEnemy->GetMesh()->GetSingleNodeInstance()->GetAnimationAsset()) != nullptr);
		const float ActionLength=CastChecked<UAnimSequenceBase>(AnimatedEnemy->GetMesh()->GetSingleNodeInstance()->GetAnimationAsset())->GetPlayLength();
		{
			// This synchronous world does not advance engine frames. Activate pending timers
			// on one simulated frame, then expire them on the next; restore the global frame afterwards.
			TGuardValue<uint64> SimulatedFrame(GFrameCounter,GFrameCounter+1);
			World->GetTimerManager().Tick(0.f);
			++GFrameCounter;
			World->GetTimerManager().Tick(ActionLength+.01f);
		}
		AnimatedEnemy->Tick(.01f);
		if (EnemyClass!=ARangedEnemyCharacter::StaticClass())
		{
			TestNotNull(TEXT("Melee restores locomotion asset after attack"),Cast<UBlendSpace>(AnimatedEnemy->GetMesh()->GetSingleNodeInstance()->GetAnimationAsset()));
			FVector Input,Filtered; AnimatedEnemy->GetMesh()->GetSingleNodeInstance()->GetBlendSpaceState(Input,Filtered);
			TestTrue(TEXT("Melee resumes running after attack"),Input.Y>0.f);
		}
		AnimatedEnemy->HealthComponent->Die();
		TestTrue(TEXT("Enemy death sequence assigned"),AnimatedEnemy->GetMesh()->GetSingleNodeInstance()->GetAnimationAsset()->GetName().Contains(TEXT("Death")));
		AnimatedEnemy->Destroy();
	}
	World->EndPlay(EEndPlayReason::Quit);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
