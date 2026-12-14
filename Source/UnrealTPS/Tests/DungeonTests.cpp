#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Engine/Engine.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "../Enemy/DungeonSentinel.h"
#include "../Character/TPSCharacter.h"
#include "../World/RPGDungeon.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../Components/HealthComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDungeonPatterns,"UnrealTPS.Dungeons.Shapes",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDungeonPatterns::RunTest(const FString&)
{
	auto Within=[](EDungeonCast Type,float X,float Y,bool Elite=false)
	{
		return ADungeonSentinel::InPattern(Type,FVector(X,Y,0),FVector::ForwardVector,Elite);
	};
	TestTrue(TEXT("Fault front"),Within(EDungeonCast::Fault,990,120));
	TestFalse(TEXT("Fault sidestep"),Within(EDungeonCast::Fault,700,155));
	TestFalse(TEXT("Fault behind"),Within(EDungeonCast::Fault,-50,0));
	TestTrue(TEXT("Elite wider"),Within(EDungeonCast::Fault,990,155,true));
	TestTrue(TEXT("Quake surrounds"),Within(EDungeonCast::Quake,-300,0));
	TestFalse(TEXT("Quake distance"),Within(EDungeonCast::Quake,400,0));
	TestTrue(TEXT("Starfall center"),Within(EDungeonCast::Starfall,65,115));
	TestFalse(TEXT("Starfall escape"),Within(EDungeonCast::Starfall,220,0));
	TestTrue(TEXT("Fan side lane"),Within(EDungeonCast::Fan,900,540));
	TestFalse(TEXT("Fan gap"),Within(EDungeonCast::Fan,900,260));
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FDungeonJourneyStep, FAutomationTestBase*, Test, int32, Index, int32, Stage);
bool FDungeonJourneyStep::Update()
{
	UWorld* World=GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
	auto* PC=World ? Cast<ARPGPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* P=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Test->TestNotNull(TEXT("Dungeon player"),P)) return true;
	auto* Mode=World->GetAuthGameMode<ARPGDungeonMode>();
	const bool Stars=Index==1;
	const auto& Bag=P->GetProgression()->GetProfileView();
	const auto Shot=[&](FString S)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation")/((Stars?TEXT("Star"):TEXT("Ember"))+S+TEXT(".png")),false,false);
	};
	auto Move=[&](FVector Position)
	{
		P->SetActorLocationAndRotation(Position,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
		PC->SetControlRotation(FRotator(-13,0,0));
	};
	auto Gate=[&](EDungeonRoute Route)->ADungeonPortal*
	{
		for (TActorIterator<ADungeonPortal> It(World);It;++It) if (It->Route==Route) return *It;
		return nullptr;
	};
	auto Kill=[&](bool One)
	{
		TArray<ADungeonSentinel*> Living;
		for (TActorIterator<ADungeonSentinel> It(World);It;++It)
			if (!It->HealthComponent->IsDead()) Living.Add(*It);
		for (auto* Mob:Living)
		{
			const int32 Before=Stars ? Bag.StarCrystals : Bag.Embers;
			Mob->HealthComponent->TakeDamage(9999,PC,P);
			Mob->GrantDeathRewards(PC);
			Test->TestEqual(TEXT("Exactly one payout"),(Stars ? Bag.StarCrystals : Bag.Embers)-Before,Mob->IsElite()?3:1);
			if (One) break;
		}
	};
	if (Stage==0)
	{
		Test->TestTrue(TEXT("Start in village"), World->GetMapName().EndsWith(TEXT("RPG_Adventure")));
		if (!Stars) P->GetProgression()->RestoreProfile(FRPGProfile());
		auto* Entry=Gate(Stars ? EDungeonRoute::Sanctum : EDungeonRoute::Mine);
		if (!Test->TestNotNull(TEXT("Entry portal placed"),Entry)) return true;
		Move(Entry->GetActorLocation()+FVector(-180,0,14));
		return true;
	}
	if (Stage==1)
	{
		Test->TestTrue(TEXT("F targets dungeon"), PC->GetInteractionTarget()==Gate(Stars? EDungeonRoute::Sanctum : EDungeonRoute::Mine));
		PC->Interact();
		return true;
	}
	if (Stage==15)
	{
		Test->TestTrue(TEXT("Village return"),World->GetMapName().EndsWith(TEXT("RPG_Adventure")));
		Test->TestEqual(TEXT("Embers kept"),Bag.Embers,6);
		Test->TestEqual(TEXT("Stars kept"),Bag.StarCrystals,Stars ? 6 : 0);
		Test->TestEqual(TEXT("Elite payouts"),Bag.Equipment.Num(),Index+1);
		Test->TestEqual(TEXT("Stones"),Bag.Materials[1],Stars ? 28 : 12);
		if (Stars) Shot(TEXT("Village"));
		return true;
	}
	if (!Test->TestNotNull(TEXT("Correct dungeon game mode"),Mode)) return true;
	Test->TestEqual(TEXT("Route"),Mode->IsSanctum(),Stars);
	switch(Stage)
	{
	case 2:
		Test->TestTrue(TEXT("Entrance safe"),P->IsInSafeArea());
		Test->TestEqual(TEXT("Starting level"),Mode->Level(),Stars?10:7);
		Shot(TEXT("Entry")); break;
	case 3: Move(FVector(955,0,110)); break;
	case 4:
		Test->TestTrue(TEXT("Encounter triggered"),Mode->InCombat());
		for (TActorIterator<ADungeonSentinel> It(World); It; ++It)
		{
			Test->TestTrue(TEXT("Enemy on screen during telegraph"),World->GetTimeSeconds()-It->GetMesh()->GetLastRenderTimeOnScreen()<.45f);
			if (Stars)
			{
				const double Height=It->GetMesh()->GetBoneLocation(TEXT("body")).Z;
				Test->TestTrue(TEXT("Flying enemy visible inside combat height"),Height>30 && Height<240);
			}
		}
		Shot(TEXT("Warning")); break;
	case 5:
		Test->TestTrue(TEXT("Stationary target hit"),P->GetHealthComponent()->GetHealthPercent()<1);
		P->GetHealthComponent()->Heal(P->GetHealthComponent()->GetMaxHealth());
		break;
	case 16:
		for (TActorIterator<ADungeonSentinel> It(World); It; ++It)
		{
			if (It->IsCasting() && It->CurrentPattern()==(Stars ? EDungeonCast::Fan : EDungeonCast::Quake))
			{
				Shot(TEXT("SecondAttack"));
				return true;
			}
		}
		if (World->GetTimeSeconds()<16.f) return false;
		Test->AddError(TEXT("Second pattern did not start"));
		break;
	case 17:
		Move(FVector(955,Stars ? 255 : 520,110));
		break;
	case 18:
		Test->TestEqual(TEXT("Escaped second pattern"),P->GetHealthComponent()->GetHealthPercent(),1.f);
		Kill(false);
		Test->TestEqual(TEXT("Second room"),Mode->RoomIndex(),1);
		break;
	case 6: Move(FVector(4270,Stars?600:-600,110)); break;
	case 7:
		Test->TestEqual(TEXT("Two hostiles"),Mode->Remaining(),2);
		Shot(TEXT("Pair")); break;
	case 8:
		Kill(true);
		P->GetHealthComponent()->Die();
		Mode->RespawnInTown(PC);
		break;
	case 9:
		Test->TestTrue(TEXT("Checkpoint"),!P->IsDead() && P->GetActorLocation().X>2800 && !Mode->InCombat());
		Test->TestEqual(TEXT("No duplicating killed enemies"),Mode->Remaining(),1);
		Move(FVector(4300,Stars?600:-600,110)); break;
	case 10:
		Kill(false);
		Test->TestEqual(TEXT("Final room"),Mode->RoomIndex(),2);
		Move(FVector(7530,0,110)); break;
	case 11: Shot(TEXT("Elite")); break;
	case 12:
		Kill(false);
		Test->TestTrue(TEXT("Complete"),Mode->IsComplete() && !Mode->InCombat());
		break;
	case 13: Move(FVector(8700,0,110)); break;
	case 14:
		Test->TestTrue(TEXT("Return portal reachable"),PC->GetInteractionTarget()==Gate(EDungeonRoute::Finish));
		PC->Interact(); break;
	}
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDungeonJourney,"UnrealTPS.Dungeons.Journey",EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FDungeonJourney::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_")))
	{ AddError(TEXT("Isolated test profile required")); return false; }
	const float Delays[]={2,.55f,3,.5f,1.31f,1.47f,.45f,1.04f,.55f,.5f,.7f,.92f,.5f,.5f,.55f,3};
	for (int32 I=0;I<2;++I)
		for (int32 Step=0;Step<16;++Step)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Delays[Step]));
			ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,I,Step));
			if (Step==5)
			{
				ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,I,16));
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.32f));
				ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,I,17));
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.16f));
				ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,I,18));
			}
		}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
	return true;
}
#endif
