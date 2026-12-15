#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "../Enemy/RuinsGuardian.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Components/DuelComponents.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianLeapTest,"UnrealTPS.Boss.LeapSlam",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGuardianLeapTest::RunTest(const FString&)
{
	const auto Values=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* W=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Values);
	FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(W);
	UGameInstance* GI=NewObject<UGameInstance>(GEngine); Context.OwningGameInstance=GI; W->SetGameInstance(GI);
	FURL URL; URL.AddOption(TEXT("game=/Script/Engine.GameModeBase")); W->SetGameMode(URL); W->InitializeActorsForPlay(URL); W->BeginPlay();
	auto Box=[&](FVector Position,FVector Extent)
	{
		AActor* A=W->SpawnActor<AActor>(); UBoxComponent* C=NewObject<UBoxComponent>(A);
		A->SetRootComponent(C); C->SetBoxExtent(Extent); C->SetCollisionProfileName(TEXT("BlockAll")); C->RegisterComponent(); A->SetActorLocation(Position); return A;
	};
	AActor* Floor=Box(FVector(0,0,-50),FVector(2000,2000,50));
	FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATPSCharacter* P=W->SpawnActor<ATPSCharacter>(FVector(1000,0,100),FRotator::ZeroRotator,Params);
	ARuinsGuardian* B=W->SpawnActor<ARuinsGuardian>(FVector(0,0,157),FRotator::ZeroRotator,Params);
	P->GetCharacterMovement()->DisableMovement(); B->GetCharacterMovement()->DisableMovement(); B->Activate(P);
	auto Reset=[&]() { B->AbortEncounter(); B->SetActorLocation(FVector(0,0,157)); P->SetActorLocation(FVector(1000,0,100)); P->GetHealthComponent()->SetInvulnerable(false); P->GetHealthComponent()->Heal(1000); B->Activate(P); };
	const float Full=P->GetHealthComponent()->GetCurrentHealth();
	B->PatternCount=1;
	TestTrue(TEXT("Medium range occasionally selects leap"),B->SelectAttack(1000)==EGuardianAttack::LeapSlam);
	TestTrue(TEXT("Near player never triggers leap"),B->SelectAttack(300)!=EGuardianAttack::LeapSlam);
	B->BeginAttack(EGuardianAttack::LeapSlam);
	TestEqual(TEXT("Preview starts on the ground before takeoff"),B->Telegraph->GetInstanceCount(),1);
	TestFalse(TEXT("Preview is still tracking"),B->IsAimLocked());
	FTransform Preview;
	B->Telegraph->GetInstanceTransform(0,Preview,true);
	TestTrue(TEXT("Preview covers the intended landing"),FMath::IsNearlyEqual(Preview.GetLocation().X,1000.,.1));
	B->Tick(.79f);
	TestTrue(TEXT("Preparation lasts .8 seconds"),B->Phase==EGuardianPhase::Windup);
	TestEqual(TEXT("Preparation deals no damage"),P->GetHealthComponent()->GetCurrentHealth(),Full);
	P->SetActorLocation(FVector(900,0,100)); B->Tick(.01f);
	TestTrue(TEXT("Takeoff begins flight"),B->Phase==EGuardianPhase::Leap);
	TestTrue(TEXT("Landing is now locked"),B->IsAimLocked());
	TestTrue(TEXT("Fill spans preparation and flight"),FMath::IsNearlyEqual(B->GetWarningProgress(),.8f/1.5f,.001f));
	TestEqual(TEXT("Target sampled at takeoff"),B->LeapLanding.X,900.);
	TestTrue(TEXT("Landing warning is visible"),B->Telegraph->GetInstanceCount()>0);
	FTransform WarningBefore,WarningAfter; B->Telegraph->GetInstanceTransform(0,WarningBefore,true);
	P->SetActorLocation(FVector(900,600,100)); B->Tick(.35f);
	B->Telegraph->GetInstanceTransform(0,WarningAfter,true);
	TestTrue(TEXT("World warning stays on ground during arc"),WarningBefore.Equals(WarningAfter,.01f));
	TestTrue(TEXT("Arc rises five metres"),B->GetActorLocation().Z>650.f);
	TestEqual(TEXT("Moving player cannot redirect landing"),B->LeapLanding.Y,0.);
	B->Tick(.35f);
	TestTrue(TEXT("Landing at .7 seconds enters recovery"),B->Phase==EGuardianPhase::Recovery);
	TestEqual(TEXT("Leaving circle avoids landing"),P->GetHealthComponent()->GetCurrentHealth(),Full);
	TestEqual(TEXT("Landing clears warning"),B->Telegraph->GetInstanceCount(),0);
	B->Tick(1.49f); TestTrue(TEXT("Full attack opening lasts 1.5 seconds"),B->Phase==EGuardianPhase::Recovery);
	B->Tick(.02f); TestTrue(TEXT("Recovery resumes observation"),B->Phase==EGuardianPhase::Approach);
	B->PatternCount=1; TestTrue(TEXT("Cooldown prevents repeat leap"),B->SelectAttack(1000)!=EGuardianAttack::LeapSlam);
	B->Tick(14.f); B->PatternCount=1; TestTrue(TEXT("Leap available after cooldown"),B->SelectAttack(1000)==EGuardianAttack::LeapSlam);
	Reset(); B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(1.5f);
	TestEqual(TEXT("Large frame lands one 35 damage hit"),P->GetHealthComponent()->GetCurrentHealth(),Full-35.f);
	B->TryHit(B->AttackOrigin,B->AttackOrigin); B->Tick(1.f);
	TestEqual(TEXT("No duplicate hit or extra shockwave"),P->GetHealthComponent()->GetCurrentHealth(),Full-35.f);
	Reset(); P->GetHealthComponent()->SetInvulnerable(true); B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(1.5f);
	P->GetHealthComponent()->SetInvulnerable(false); B->TryHit(B->AttackOrigin,B->AttackOrigin);
	TestEqual(TEXT("Dodge consumes landing hit"),P->GetHealthComponent()->GetCurrentHealth(),Full);
	Reset(); B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(.8f);
	P->SetActorLocation(FVector(1000,390,100)); B->Tick(.7f);
	TestEqual(TEXT("Normal circle misses outside capsule edge"),P->GetHealthComponent()->GetCurrentHealth(),Full);
	Reset(); B->HealthComponent->TakeDamage(1250); B->BeginAttack(EGuardianAttack::LeapSlam);
	TestEqual(TEXT("Enrage preserves preparation time"),B->PhaseTime,.8f);
	TestEqual(TEXT("Enrage radius is 3.6 metres"),B->AttackRangeScale*300.f,360.f);
	B->Tick(.8f); P->SetActorLocation(FVector(1000,390,100)); B->Tick(.7f);
	TestEqual(TEXT("Expanded edge hits player capsule"),P->GetHealthComponent()->GetCurrentHealth(),Full-35.f);
	TestEqual(TEXT("Enrage preserves recovery opening"),B->PhaseTime,1.5f);
	Reset(); B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(1.f); const FVector Start=B->LeapStart;
	B->AbortEncounter(); B->Tick(3.f);
	TestTrue(TEXT("Abort grounds the boss and clears flight"),B->GetActorLocation().Equals(Start,.1f) && !B->bLeapInFlight);
	TestEqual(TEXT("Abort clears landing warning"),B->Telegraph->GetInstanceCount(),0);
	TestEqual(TEXT("Abort deals no pending damage"),P->GetHealthComponent()->GetCurrentHealth(),Full);
	Reset(); AActor* Wall=Box(FVector(500,0,500),FVector(30,400,500));
	B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(.8f);
	TestTrue(TEXT("Wall blocks planned arc"),!B->bLeapInFlight && B->Phase==EGuardianPhase::Recovery); Wall->Destroy();
	Reset(); B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(.9f);
	Wall=Box(FVector(500,0,500),FVector(30,400,500)); B->Tick(.25f);
	TestTrue(TEXT("New obstacle cancels flight safely"),!B->bLeapInFlight && B->GetActorLocation().Equals(FVector(0,0,157),.1f)); Wall->Destroy();
	Reset(); P->SetActorLocation(FVector(1800,0,100)); B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(.8f);
	TestFalse(TEXT("Cannot leap outside inner arena"),B->bLeapInFlight);
	Reset(); Floor->SetActorEnableCollision(false); B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(.8f);
	TestFalse(TEXT("Cannot leap without landing floor"),B->bLeapInFlight); Floor->SetActorEnableCollision(true);
	Reset(); B->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(1.5f);
	TestTrue(TEXT("Landing restores walking movement"),B->GetCharacterMovement()->MovementMode==MOVE_Walking);
	Reset(); B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(1.f); B->AbortEncounter();
	TestTrue(TEXT("Aborting also restores walking movement"),B->GetCharacterMovement()->MovementMode==MOVE_Walking);
	B->GetCharacterMovement()->DisableMovement();
	Reset(); B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(1.f);
	for (int32 I=0;I<9;I++) B->RegisterHit(EStaggerHit::Heavy);
	TestTrue(TEXT("Airborne break waits for landing"),B->bLeapInFlight && !B->Stagger->IsBroken());
	B->Tick(.52f);
	TestTrue(TEXT("Landing restores mesh and triggers break"),!B->bLeapInFlight && B->Phase==EGuardianPhase::StaggerEnter);
	Reset(); B->BeginAttack(EGuardianAttack::LeapSlam); B->Tick(1.f); B->HealthComponent->Die();
	TestTrue(TEXT("Death clears flight and grounds corpse"),!B->bLeapInFlight && B->GetActorLocation().Equals(FVector(0,0,157),.1f));
	TestEqual(TEXT("Death clears warning"),B->Telegraph->GetInstanceCount(),0);
	W->EndPlay(EEndPlayReason::Quit); GEngine->DestroyWorldContext(W); W->DestroyWorld(false);
	return true;
}
#endif
