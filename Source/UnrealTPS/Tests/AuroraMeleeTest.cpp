#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../Character/TPSCharacter.h"
#include "../Enemy/EnemyCharacter.h"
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
	Player->UpdateMelee(0.3f);
	TestTrue(TEXT("Charge progress visible"), Player->GetChargePercent() > 0.0f);
	Player->StopHeavyCharge();
	TestFalse(TEXT("Early release cancels"), Player->bChargingHeavy);
	TestFalse(TEXT("Early release does not attack"), Player->bMeleeAttacking);
	Player->StartHeavyCharge();
	Player->UpdateMelee(Player->HeavyChargeTime);
	TestTrue(TEXT("Holding threshold fires heavy attack"), Player->IsHeavyAttacking());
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
	TestTrue(TEXT("Collision sweep finds enemy"), Player->HitActors.Contains(Enemy));
	TestEqual(TEXT("Nearby enemy takes melee damage"), Enemy->HealthComponent->GetCurrentHealth(), Before - Player->LightAttackDamage);
	Player->TraceMeleeHit();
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
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
