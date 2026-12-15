#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/AutomationCommon.h"
#include "Editor.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "PlayInEditorDataTypes.h"
#include "Engine/GameInstance.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"
#include "ImageUtils.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "../Enemy/RuinsGuardian.h"
#include "../World/RPGBossGameMode.h"
#include "../Character/TPSCharacter.h"
#include "../Components/DuelComponents.h"
#include "../Components/StaminaComponent.h"
#include "Camera/CameraTypes.h"
#include "Sound/SoundBase.h"
#include "../Components/RPGSkillComponent.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../Components/HealthComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianDuelTest,"UnrealTPS.Boss.Duel",
	EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGuardianDuelTest::RunTest(const FString&)
{
	const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	auto* W=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
	auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(W);
	auto* GI=NewObject<UGameInstance>(GEngine);
	Context.OwningGameInstance=GI;
	W->SetGameInstance(GI);
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	W->SetGameMode(URL);
	W->InitializeActorsForPlay(URL);
	W->BeginPlay();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* P=W->SpawnActor<ATPSCharacter>(FVector(200,0,96),FRotator(0,180,0),Params);
	auto* B=W->SpawnActor<ARuinsGuardian>(FVector(0,0,155),FRotator::ZeroRotator,Params);
	auto* Q=P->Parry.Get();
	auto* S=B->Stagger.Get();
	for (auto* Clip : {Q->Ready.Get(),Q->Deflection.Get(),Q->Dash.Get(),Q->Riposte.Get(),P->Finisher->Strike.Get()})
		if (TestNotNull(TEXT("Player duel clip"),Clip)) TestEqual(TEXT("Player skeleton"),Clip->GetSkeleton(),P->GetMesh()->GetSkeletalMeshAsset()->GetSkeleton());
	for (auto* Clip : {B->Recoil.Get(),B->BraceHit.Get(),B->Collapse.Get(),B->Kneel.Get(),B->Rise.Get()})
		if (TestNotNull(TEXT("Guardian duel clip"),Clip)) TestEqual(TEXT("Boss skeleton"),Clip->GetSkeleton(),B->GetMesh()->GetSkeletalMeshAsset()->GetSkeleton());
	TestTrue(TEXT("Recoil has a base pose"), B->Recoil && B->Recoil->IsValidAdditive() && B->Kneel && !B->Kneel->IsValidAdditive());
	for (auto* Sound : {Q->ParrySound.Get(),Q->RushSound.Get(),Q->ShatterSound.Get()})
		TestTrue(TEXT("Duel effect audio loaded"), Sound && Sound->GetDuration()>.1f);
	auto Setup=[&](int32 Index=0,float Range=200.f)
	{
		B->AbortEncounter();
		B->SetActorLocationAndRotation(FVector(0,0,155),FRotator::ZeroRotator);
		P->SetActorLocationAndRotation(FVector(Range,0,96),FRotator(0,180,0));
		P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		P->GetHealthComponent()->Heal(500);
		P->GetStamina()->Update(10.f,false,false,false);
		P->GetStamina()->Update(10.f,false,false,false);
		B->Activate(P);
		B->BeginAttack(EGuardianAttack::Slam);
		B->ComboStrike=Index;
		B->BeginComboStrike();
	};
	auto Hit=[&](){ B->TryHit(B->AttackOrigin,B->AttackOrigin); };
	Setup();
	const float HP=P->GetHealthComponent()->GetCurrentHealth();
	TestTrue(TEXT("E starts parry"),Q->Start(B));
	TestFalse(TEXT("No spam"),Q->Start(B));
	TestEqual(TEXT("Stamina cost"),P->GetStamina()->GetCurrent(),85.f);
	P->Dodge();
	TestFalse(TEXT("Cannot roll into parry"),P->bIsDodging);
	Q->Update(.2f);
	Hit();
	TestEqual(TEXT("Window expires at 200ms"),P->GetHealthComponent()->GetCurrentHealth(),HP-25);
	Q->Update(.35f);
	TestFalse(TEXT("Failed parry releases movement"),Q->Busy());
	Setup();
	P->GetStamina()->Spend(90);
	TestFalse(TEXT("Insufficient stamina"),Q->Start(B));
	Setup();
	P->SetActorRotation(FRotator::ZeroRotator);
	Q->Start(B); Hit();
	TestEqual(TEXT("Rear hit bypasses parry"),P->GetHealthComponent()->GetCurrentHealth(),HP-25);
	for (auto Type : {EGuardianAttack::Shockwave,EGuardianAttack::LeapSlam})
	{
		Setup();
		B->BeginAttack(Type);
		Q->Start(B); Hit();
		TestEqual(TEXT("Area attack bypasses parry"),P->GetHealthComponent()->GetCurrentHealth(),HP-35);
	}
	for (int32 Index=0;Index<3;Index++)
	{
		Setup(Index);
		Q->Start(B); Q->Update(.199f); B->Tick(B->PhaseTime+.02f);
		TestTrue(TEXT("Deflection keeps encounter active"),B->Phase==EGuardianPhase::Parried && !B->bComboActive && B->Fighting(P));
		TestEqual(TEXT("Telegraph removed"),B->Telegraph->GetInstanceCount(),0);
		TestEqual(TEXT("Deflected without damage"),P->GetHealthComponent()->GetCurrentHealth(),HP);
		TestEqual(TEXT("Deflection grants 30"),S->GetFraction(),.30f);
	}
	Setup();
	B->BeginAttack(EGuardianAttack::Charge);
	B->Tick(1.01f);
	Q->Start(B); B->Tick(.1f);
	TestTrue(TEXT("Blocked charge does not enter recovery"),B->Phase==EGuardianPhase::Parried && B->ChargeRemaining==0);
	Q->Update(.91f);
	TestFalse(TEXT("Late click cannot counter"),Q->CanCounter());
	Setup();
	P->Dodge();
	TestFalse(TEXT("No double dodge and parry"),Q->Start(B));
	Hit();
	TestTrue(TEXT("Perfect dodge still triggers"),P->ShowPerfectDodge());
	TestEqual(TEXT("Dodge grants no stagger"),S->GetFraction(),0.f);
	P->EndDodge(); P->EndPerfectDodge();
	Setup(2,600);
	Q->Start(B); Hit(); Q->HandleClick();
	auto* Wall=W->SpawnActor<AActor>();
	auto* Box=NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(20,350,250)); Box->SetCollisionProfileName(TEXT("BlockAll")); Box->RegisterComponent();
	Wall->SetActorLocation(FVector(360,0,155));
	Q->Update(.3f); Q->Update(.8f);
	TestTrue(TEXT("Wall prevents counter teleport and damage"),P->GetActorLocation().X>380 && S->GetFraction()==.3f);
	Wall->Destroy();
	for (int32 FPS : {30,60,120})
	{
		const float Dt=1.f/FPS;
		Setup(2,700);
		const float Before=B->HealthComponent->GetCurrentHealth();
		for (int32 Round=0;Round<2;Round++)
		{
			if (Round) B->BeginAttack(EGuardianAttack::Slam);
			TestTrue(TEXT("Parry armed"),Q->Start(B));
			Hit(); P->StartFire();
			for (int32 I=0;I<FPS+2;++I) { Q->Update(Dt); B->Tick(Dt); }
			TestFalse(TEXT("Counter completed"),Q->Busy());
			TestTrue(TEXT("Dash ends at contact"),FMath::IsNearlyEqual(P->GetActorLocation().X,180.,1.));
			TestEqual(TEXT("Counter lands once per click"),B->HealthComponent->GetCurrentHealth(),Before-(Round+1)*62.5f);
			TestEqual(TEXT("Counter and parry points"),S->GetFraction(),(Round+1)*.5f);
		}
		B->Tick(.55f);
		B->ApplyFreeze(.3f);
		TestTrue(TEXT("Stagger prevents freeze"),!B->IsFrozen() && B->Phase==EGuardianPhase::Staggered);
		TestEqual(TEXT("Ordinary hit amplified"),B->HealthComponent->TakeDamage(10,nullptr,P),13.f);
		TestTrue(TEXT("Finisher accepted"),P->Finisher->Start(B));
		TestFalse(TEXT("No second finisher"),P->Finisher->Start(B));
		const float HPBefore=B->HealthComponent->GetCurrentHealth();
		for (int32 I=0;I<2*FPS+1;++I)
		{
			Q->Update(Dt); B->Tick(Dt);
			if (I==FPS-1) TestEqual(TEXT("No early hit"),B->HealthComponent->GetCurrentHealth(),HPBefore);
		}
		TestEqual(TEXT("Single unamplified special hit"),B->HealthComponent->GetCurrentHealth(),HPBefore-150.f);
		TestTrue(TEXT("Released into recovery"),!Q->Busy() && B->Phase==EGuardianPhase::StaggerRecover);
		B->RegisterHit(EStaggerHit::Heavy);
		TestEqual(TEXT("Immune during recovery"),S->GetFraction(),0.f);
		B->Tick(.75f);
		TestTrue(TEXT("Resumes observation"),B->Phase==EGuardianPhase::Approach);
	}
	Setup();
	P->BeginMeleeAttack(true);
	P->TraceMeleeHit();
	P->TraceMeleeHit();
	P->CancelMelee();
	P->BeginMeleeAttack(false,2);
	P->TraceMeleeHit();
	P->CancelMelee();
	TestEqual(TEXT("Heavy plus combo end"),S->GetFraction(),.17f);
	for (int32 I=0;I<3;I++) B->RegisterHit(EStaggerHit::Parry);
	B->Tick(5.1f);
	TestTrue(TEXT("Unused break expires"),!S->IsBroken() && S->GetImmunity()>0);
	Setup();
	for (int32 I=0;I<4;I++) B->RegisterHit(EStaggerHit::Parry);
	B->Tick(.55f);
	P->Finisher->Start(B);
	Q->Update(.7f);
	FMinimalViewInfo View;
	View.Location=FVector(560,0,160);
	const FVector Normal=View.Location;
	P->Finisher->FrameCamera(View);
	TestTrue(TEXT("Cinematic side view"),FMath::Abs(View.Location.Y)>400);
	const float OriginalSide=View.Location.Y;
	auto AddCameraWall=[&](float Y)
	{
		auto* Obstacle=W->SpawnActor<AActor>();
		auto* Shape=NewObject<UBoxComponent>(Obstacle);
		Obstacle->SetRootComponent(Shape);
		Shape->SetBoxExtent(FVector(250,20,250));
		Shape->SetCollisionProfileName(TEXT("BlockAll"));
		Shape->RegisterComponent();
		Obstacle->SetActorLocation(FVector(100,Y,155));
		return Obstacle;
	};
	auto RetryShot=[&]()
	{
		Setup();
		for (int32 I=0;I<4;I++) B->RegisterHit(EStaggerHit::Parry);
		B->Tick(.55f);
		TestTrue(TEXT("Camera obstruction does not block attack"),P->Finisher->Start(B));
		Q->Update(.7f);
		View.Location=Normal;
		P->Finisher->FrameCamera(View);
	};
	auto* First=AddCameraWall(OriginalSide*.5f);
	RetryShot();
	TestTrue(TEXT("Camera chooses clear side"),OriginalSide*View.Location.Y<0);
	auto* Second=AddCameraWall(-OriginalSide*.5f);
	RetryShot();
	TestTrue(TEXT("Both sides obstructed, normal camera"),View.Location.Equals(Normal));
	First->Destroy();
	Second->Destroy();
	B->AbortEncounter();
	View.Location=Normal;
	P->Finisher->FrameCamera(View);
	TestTrue(TEXT("Camera override released"),View.Location.Equals(Normal));
	TestTrue(TEXT("Reset clears camera and action"),!Q->Busy() && !S->IsBroken() && !P->Finisher->GetTime());
	Setup();
	for (int32 I=0;I<4;I++) B->RegisterHit(EStaggerHit::Parry);
	B->Tick(.55f);
	B->HealthComponent->TakeDamage(B->HealthComponent->GetCurrentHealth()-10);
	P->Finisher->Start(B);
	Q->Update(1.35f); Q->Update(1.f);
	TestTrue(TEXT("Killing blow skips recovery"),B->HealthComponent->IsDead() && B->Phase==EGuardianPhase::Dead && !Q->Busy());
	W->EndPlay(EEndPlayReason::Quit);
	GEngine->DestroyWorldContext(W);
	W->DestroyWorld(false);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FGuardianDuelView,FAutomationTestBase*,Test,int32,Stage);
bool FGuardianDuelView::Update()
{
	UWorld* W=GEditor->PlayWorld;
	auto* PC=W ? W->GetFirstPlayerController() : nullptr;
	auto* Mode=W ? W->GetAuthGameMode<ARPGBossGameMode>() : nullptr;
	auto* B=Mode ? Mode->GetBoss() : nullptr;
	auto* P=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!B || !P) { Test->AddError(TEXT("Arena duel actors missing")); return true; }
	if (Stage>=10)
	{
		const TCHAR* Names[]={TEXT("Warning"),TEXT("Guard"),TEXT("Parry"),TEXT("Dash"),TEXT("Counter"),
			TEXT("Break"),TEXT("Windup"),TEXT("Shatter"),TEXT("Return")};
		// Read only the PIE viewport. The global screenshot request can capture the editor instead.
		auto* View=W->GetGameViewport()->Viewport;
		const auto Size=View->GetSizeXY();
		TArray<FColor> Pixels;
		if (Test->TestTrue(TEXT("PIE viewport capture"),GetViewportScreenShot(View,Pixels)))
		{
			for (auto& Color:Pixels) Color.A=255;
			TArray64<uint8> PNG;
			FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,PNG);
			Test->TestTrue(TEXT("Saved duel frame"),FFileHelper::SaveArrayToFile(PNG,*(FPaths::ProjectSavedDir()/TEXT("Automation")/
				(FString(TEXT("Duel"))+Names[Stage-10]+TEXT(".png")))));
		}
		for (auto* Mesh : {P->GetMesh(),B->GetMesh()})
		{
			const auto Pelvis=Mesh->GetSocketTransform(TEXT("pelvis"));
			Test->TestTrue(TEXT("Full-body pose has nonzero scale"),Pelvis.GetScale3D().GetMin()>.5);
		}
		return true;
	}
	auto* Q=P->Parry.Get();
	auto Advance=[&](float Time)
	{
		while(Time>KINDA_SMALL_NUMBER)
		{
			const float Dt=FMath::Min(Time,1.f/60.f);
			Q->Update(Dt);
			B->Tick(Dt);
			Time-=Dt;
		}
	};
	switch(Stage)
	{
	case 0:
		PC->ConsoleCommand(TEXT("r.MotionBlurQuality 0"),true);
		P->SetActorLocationAndRotation(FVector(-600,0,100),FRotator::ZeroRotator);
		B->SetActorLocationAndRotation(FVector(0,0,157),FRotator(0,180,0));
		PC->SetControlRotation(FRotator(-15,0,0));
		Mode->Tick(.05f);
		B->SetActorTickEnabled(false);
		P->SetActorTickEnabled(false);
		B->BeginAttack(EGuardianAttack::Slam);
		B->ComboStrike=2;
		B->BeginComboStrike();
		B->Tick(B->PhaseTime-.14f);
		break;
	case 1:
		P->GetProgression()->GrantExperience(250);
		P->GetProgression()->LearnOrUpgradeSkill(ERPGSkill::IceBarrier);
		Test->TestTrue(TEXT("Shield before parry"),P->GetSkills()->TryActivateSlot(2));
		P->GetSkills()->UpdateSkill(.8f);
		P->StartParry();
		Advance(.10f);
		Test->TestTrue(TEXT("Guard in PIE"),Q->GetAction()==EDuelAction::ParryWindow);
		break;
	case 2:
		{
			const float Shield=P->GetSkills()->GetShield();
			Advance(.25f);
			Test->TestTrue(TEXT("Parry leaves barrier intact"),Shield>0 && P->GetSkills()->GetShield()==Shield);
			P->GetSkills()->ClearPersistentEffects();
		}
		Test->TestTrue(TEXT("Counter available in PIE"),Q->CanCounter());
		break;
	case 3:
		P->StartFire();
		Advance(.14f);
		Test->TestTrue(TEXT("Dashing in PIE"),Q->IsCountering());
		break;
	case 4:
		Advance(.29f);
		Test->TestEqual(TEXT("Real counter hit"),B->Stagger->GetFraction(),.5f);
		break;
	case 5:
		Advance(.55f);
		B->BeginAttack(EGuardianAttack::Slam);
		Advance(.91f);
		P->StartParry();
		Advance(.13f);
		P->StartFire();
		Advance(1.15f);
		Test->TestTrue(TEXT("Second counter unlocks special"),P->Finisher->CanStart(B));
		break;
	case 6:
		P->StartFire();
		Advance(.77f);
		Test->TestTrue(TEXT("Paired animation in PIE"),B->GetPhase()==EGuardianPhase::FinisherVictim);
		break;
	case 7:
		Advance(.36f);
		break;
	case 8:
		Advance(1.8f);
		Test->TestTrue(TEXT("Both resume play"),!Q->Busy() && B->GetPhase()==EGuardianPhase::Approach);
		break;
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FReleaseDuelPlaySettings,ULevelEditorPlaySettings*,Settings);
bool FReleaseDuelPlaySettings::Update()
{
	Settings->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianDuelVisualTest,"UnrealTPS.Boss.PairedMotion",
	EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGuardianDuelVisualTest::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_")))
	{ AddError(TEXT("Isolated save required")); return false; }
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/RPG_BossRuins")));
	FRequestPlaySessionParams Params;
	Params.bAllowOnlineSubsystem=false;
	Params.EditorPlaySettings=NewObject<ULevelEditorPlaySettings>();
	Params.EditorPlaySettings->AddToRoot();
	Params.EditorPlaySettings->NewWindowWidth=1280;
	Params.EditorPlaySettings->NewWindowHeight=720;
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIEForAutomationCommand(Params));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.f));
	for (int32 Stage=0;Stage<9;Stage++)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FGuardianDuelView(this,Stage));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.19f));
		ADD_LATENT_AUTOMATION_COMMAND(FGuardianDuelView(this,Stage+10));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.6f));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FReleaseDuelPlaySettings(Params.EditorPlaySettings));
	return true;
}
#endif
