#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "../Character/TPSCharacter.h"
#include "../World/RPGSecretPassage.h"
#include "../World/RPGTreasure.h"
#include "../World/RPGDungeon.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGSaveSubsystem.h"

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FSecretCaveStep,FAutomationTestBase*,Test,int32,Index,int32,Stage);
bool FSecretCaveStep::Update()
{
	UWorld* W=GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
	auto* PC=W ? Cast<ARPGPlayerController>(W->GetFirstPlayerController()) : nullptr;
	auto* Hero=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Test->TestNotNull(TEXT("Player"),Hero)) return true;
	auto* Progress=Hero->GetProgression();
	const auto& Bag=Progress->GetProfileView();
	const auto& Cave=FSecretCave::All()[Index];
	auto* Mode=W->GetAuthGameMode<ARPGWorldGameMode>();
	auto* Gate=Mode ? Mode->Passage() : nullptr;
	const bool Blue=Index==1;
	const FRotator Facing(0,Cave.Yaw,0);
	auto Shot=[&](FString Name)
	{
		if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
			TEXT("Automation")/((Blue ? TEXT("Mirror") : TEXT("Ash"))+Name+TEXT(".png")),false,false);
	};
	auto Move=[&](FVector Pos,FRotator Rot)
	{
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Hero->SetActorLocationAndRotation(Pos,Rot,false,nullptr,ETeleportType::TeleportPhysics);
		Rot.Pitch=-12;
		PC->SetControlRotation(Rot);
	};
	auto FindChest=[&]()->ARPGTreasure*
	{
		for (TActorIterator<ARPGTreasure> It(W);It;++It) if (It->GetKey()==Cave.Chest) return *It;
		return nullptr;
	};
	auto Walkable=[&](FVector From,FVector To)
	{
		auto* Path=UNavigationSystemV1::FindPathToLocationSynchronously(W,From,To);
		Test->TestTrue(TEXT("Unbroken approach path"),Path && Path->IsValid() && !Path->IsPartial());
	};
	const FVector Near=Cave.Entrance-Facing.Vector()*(Blue ? 260 : 139)+FVector(0,0,98);
	if (Stage<=5 && !Test->TestNotNull(TEXT("Secret field entrance"),Gate)) return true;
	if (Stage>=7 && Stage<=14 && !Test->TestTrue(TEXT("Secret level reached"),FSecretCave::Inside(W)==&Cave)) return true;
	switch (Stage)
	{
	case 0:
		Test->TestTrue(TEXT("Field treasure total unchanged"),ARPGTreasure::Progress(W,Bag)==FIntPoint(0,2));
		Walkable(Hero->GetActorLocation(),Near);
		Move(Near,Facing);
		break;
	case 1:
		Shot(TEXT("Seal"));
		Test->TestFalse(TEXT("No automatic opening"),Gate->IsOpen());
		if (Blue)
		{
			Hero->CachedMoveDirection=-Facing.Vector();
			Hero->Dodge();
		}
		else { Hero->StartFire(); Hero->StopFire(); }
		break;
	case 2:
		Test->TestFalse(TEXT("Wrong action rejected"),Gate->IsOpen());
		Move(Near,Facing);
		break;
	case 3:
		if (Blue)
		{
			Hero->CachedMoveDirection=Facing.Vector();
			Hero->Dodge();
			Test->TestTrue(TEXT("Roll opens veil"),Gate->IsOpen());
		}
		else Hero->StartHeavyCharge();
		break;
	case 4:
		Test->TestTrue(TEXT("Charged contact opens seal"),Gate->IsOpen());
		Hero->StopHeavyCharge();
		Shot(TEXT("Open"));
		break;
	case 19:
		Move(Cave.Entrance-Facing.Vector()*33+FVector(0,0,96),Facing);
		break;
	case 20:
		Test->TestTrue(TEXT("Timeout safely restores seal"),Gate && !Gate->IsOpen() &&
			FVector::Dist2D(Hero->GetActorLocation(),Cave.Entrance)>80);
		Move(Near,Facing);
		break;
	case 5:
		if (!Blue)
		{
			// Cross the threshold with character movement, never warp into the cave.
			Hero->CachedMoveDirection=Facing.Vector();
			Hero->Dodge();
		}
		break;
	case 7:
	{
		Test->TestTrue(TEXT("Cave counter starts empty"),ARPGTreasure::Progress(W,Bag)==FIntPoint(0,1));
		Test->TestTrue(TEXT("No village travel"),Mode->CurrentTown()==INDEX_NONE);
		Shot(TEXT("Interior"));
		if (auto* Chest=FindChest())
		{
			Walkable(Hero->GetActorLocation(),Cave.Cache+Chest->GetActorForwardVector()*160+FVector(0,0,42));
			FHitResult Hit;
			FCollisionQueryParams Sight(SCENE_QUERY_STAT(HiddenCaveChest),false,Hero);
			Test->TestTrue(TEXT("Chest not visible from entry"),W->LineTraceSingleByChannel(Hit,Hero->GetActorLocation(),Cave.Cache,ECC_Visibility,Sight));
		}
		else Test->AddError(TEXT("Missing chest"));
		break;
	}
	case 8:
		Move(FVector(770,Blue ? -884 : 884,107),FRotator(0,Blue ? 16 : -16,0));
		break;
	case 9:
		Shot(TEXT("Bend"));
		break;
	case 10:
		if (auto* Chest=FindChest())
			Move(Cave.Cache+Chest->GetActorForwardVector()*160+FVector(0,0,57),(-Chest->GetActorForwardVector()).Rotation());
		break;
	case 11:
	{
		auto* Chest=FindChest();
		if (!Test->TestNotNull(TEXT("Chest behind spur"),Chest)) break;
		const FRPGProfile Before=Bag;
		Test->TestTrue(TEXT("F targets chest"),PC->GetInteractionTarget()==Chest);
		PC->Interact();
		Chest->Interact_Implementation(Hero);
		Test->TestTrue(TEXT("Achievement only, exactly once"),Bag.OpenedTreasures.Num()==Index+1 &&
			Bag.OpenedTreasures.Contains(Cave.Chest) && Bag.Gold==Before.Gold && Bag.Materials==Before.Materials &&
			Bag.Equipment.Num()==Before.Equipment.Num() && Bag.Level==Before.Level && Bag.Experience==Before.Experience &&
			!Chest->GetActorEnableCollision() && ARPGTreasure::Progress(W,Bag)==FIntPoint(1,1));
		break;
	}
	case 12:
		Shot(TEXT("Achievement"));
		break;
	case 13:
		Move(FVector(-534,0,102),FRotator(0,180,0));
		break;
	case 14:
		Test->TestTrue(TEXT("Cave return portal"),Cast<ADungeonPortal>(PC->GetInteractionTarget())!=nullptr);
		PC->Interact();
		break;
	case 15:
		Test->TestTrue(TEXT("Returns outside correct cave"),Gate && Mode->CurrentTown()==Cave.Region &&
			FVector::Dist2D(Hero->GetActorLocation(),Cave.Entrance-Facing.Vector()*550)<120);
		Test->TestTrue(TEXT("Saved achievement after travel"),Bag.OpenedTreasures.Contains(Cave.Chest));
		PC->ToggleAtlas();
		break;
	case 16:
		Shot(TEXT("Record"));
		break;
	case 18:
		PC->CloseMenus();
		UGameplayStatics::OpenLevel(W,Cave.Level);
		break;
	case 17:
	{
		auto* Chest=FindChest();
		Test->TestTrue(TEXT("Open on revisit"),Chest && !Chest->GetActorEnableCollision() && Bag.OpenedTreasures.Num()==Index+1);
		FString Slot;
		FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot);
		const auto* Saved=Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
		Test->TestTrue(TEXT("Achievement on disk"),Saved && Saved->Profile.OpenedTreasures==Bag.OpenedTreasures);
		if (!Blue) UGameplayStatics::OpenLevel(W,ARPGWorldGameMode::TownLevel(2));
		break;
	}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSecretCaveRun,"UnrealTPS.Exploration.Secrets",EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSecretCaveRun::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_")) ||
		UGameplayStatics::DoesSaveGameExist(Slot,0))
	{
		// Starting in the canyon can create a discovery-only save on startup.
		const auto* Save=Slot.StartsWith(TEXT("RPGTest_")) ? Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0)) : nullptr;
		if (!Save || !Save->Profile.OpenedTreasures.IsEmpty()) { AddError(TEXT("Use a fresh isolated save.")); return false; }
	}
	const float Delays[]={2.1f,.65f,1.2f,.46f,1.83f,.64f,0,2.2f,.36f,.62f,.36f,.65f,.48f,.42f,.5f,2.3f,.65f,2.1f};
	for (int32 I=0;I<2;++I)
		for (int32 S=0;S<UE_ARRAY_COUNT(Delays);++S)
		{
			if (S==6 || (I==1 && (S==4 || S==5))) continue;
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Delays[S]));
			ADD_LATENT_AUTOMATION_COMMAND(FSecretCaveStep(this,I,S));
			if (!I && S==4)
			{
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.45f));
				ADD_LATENT_AUTOMATION_COMMAND(FSecretCaveStep(this,I,19));
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(8.3f));
				ADD_LATENT_AUTOMATION_COMMAND(FSecretCaveStep(this,I,20));
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
				ADD_LATENT_AUTOMATION_COMMAND(FSecretCaveStep(this,I,3));
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.83f));
				ADD_LATENT_AUTOMATION_COMMAND(FSecretCaveStep(this,I,4));
			}
			if (S==16)
			{
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.55f));
				ADD_LATENT_AUTOMATION_COMMAND(FSecretCaveStep(this,I,18));
			}
		}
	return true;
}
#endif
