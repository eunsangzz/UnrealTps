#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/AutomationCommon.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Kismet/GameplayStatics.h"
#include "Components/BoxComponent.h"
#include "UnrealClient.h"
#include "../World/RPGQuestActor.h"
#include "../Character/TPSCharacter.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"
#include "RPGTestProfile.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../Components/HealthComponent.h"

static TWeakObjectPtr<ARPGQuestActor> QuestNPC;
static TArray<TWeakObjectPtr<ARPGQuestActor>> QuestHerbs;
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRPGQuestVerify,FAutomationTestBase*,Test,int32,Stage);
bool FRPGQuestVerify::Update()
{
	UWorld* World = GEditor->PlayWorld;
	if (!World || !World->HasBegunPlay()) return true;
	auto* PC = Cast<ARPGPlayerController>(World->GetFirstPlayerController());
	auto* Player = PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Test->TestNotNull(TEXT("Quest player"),Player)) return true;
	auto* Progression = Player->GetProgression();
	Player->GetHealthComponent()->SetInvulnerable(true);
	auto Approach = [&](AActor* Target)
	{
		Player->SetActorLocation(Target->GetActorLocation()+FVector(-160,0,105));
		PC->SetControlRotation(FRotator::ZeroRotator);
	};
	if (Stage == 0)
	{
		QuestNPC.Reset(); QuestHerbs.Reset();
		for (TActorIterator<ARPGQuestActor> It(World);It;++It)
			if (It->bQuestGiver) QuestNPC = *It; else QuestHerbs.Add(*It);
		Test->TestEqual(TEXT("Six harvest nodes placed"),QuestHerbs.Num(),6);
		if (!Test->TestTrue(TEXT("Quest NPC placed"),QuestNPC.IsValid()) || QuestHerbs.Num()!=6) return true;
		QuestHerbs.Sort([](const auto& A,const auto& B){ return A->GetActorLocation().X < B->GetActorLocation().X; });
		Progression->RestoreProfile(RPGTestFreshProfile(Progression->GetProfileView()));
		Approach(QuestNPC.Get());
		Test->TestTrue(TEXT("F targets nearby NPC"),PC->GetInteractionTarget()==QuestNPC.Get());
		PC->Interact();
		Test->TestEqual(TEXT("Quest accepted through interaction"),Progression->GetProfile().HerbQuestState,1);
		PC->Interact();
		Test->TestEqual(TEXT("Missing herbs do not award gold"),Progression->GetProfile().Gold,int64(0));
		auto* Herb = QuestHerbs[0].Get();
		Herb->RegrowSeconds = 1.f;
		Approach(Herb);
		AActor* Wall = World->SpawnActor<AActor>();
		auto* Box = NewObject<UBoxComponent>(Wall);
		Wall->SetRootComponent(Box);
		Box->SetBoxExtent(FVector(10,200,200));
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Block);
		Box->RegisterComponent();
		Wall->SetActorLocation(Herb->GetActorLocation()+FVector(-80,0,100));
		PC->Interact();
		Test->TestEqual(TEXT("Cannot harvest through wall"),Progression->GetProfile().Herbs,0);
		Wall->Destroy();
		Test->TestTrue(TEXT("F finds ground herb without precise aiming"),PC->GetInteractionTarget()==Herb);
		PC->Interact();
		Test->TestEqual(TEXT("Harvest adds one herb"),Progression->GetProfile().Herbs,1);
		PC->Interact();
		Test->TestEqual(TEXT("Depleted node cannot be harvested twice"),Progression->GetProfile().Herbs,1);
		Test->TestFalse(TEXT("Harvest hides plant"),Herb->IsAvailable());
		FString Slot; FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot);
		if (auto* Saved = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0)))
		{
			Test->TestEqual(TEXT("Partial herb inventory saved"),Saved->Profile.Herbs,1);
			Test->TestEqual(TEXT("Accepted quest saved"),Saved->Profile.HerbQuestState,1);
		}
		else Test->AddError(TEXT("Partial quest save missing"));
	}
	if (Stage == 1 && QuestNPC.IsValid() && QuestHerbs.Num()==6)
	{
		Test->TestTrue(TEXT("Plant regrows on timer"),QuestHerbs[0]->IsAvailable());
		for (int32 Index=1;Index<3;++Index) { Approach(QuestHerbs[Index].Get()); PC->Interact(); }
		Test->TestEqual(TEXT("Collected three herbs"),Progression->GetProfile().Herbs,3);
		Approach(QuestNPC.Get());
		PC->Interact();
		const FRPGProfile Completed = Progression->GetProfile();
		Test->TestEqual(TEXT("Quest completed"),Completed.HerbQuestState,2);
		Test->TestEqual(TEXT("Delivery consumes exactly three herbs"),Completed.Herbs,0);
		Test->TestEqual(TEXT("Gold reward"),Completed.Gold,int64(50));
		Test->TestEqual(TEXT("XP reward levels player"),Completed.Level,2);
		Test->TestEqual(TEXT("Remaining XP"),Completed.Experience,50);
		PC->Interact();
		Test->TestEqual(TEXT("Reward cannot be claimed twice"),Progression->GetProfile().Gold,Completed.Gold);
		FString Slot; FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot);
		auto* Saved = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
		if (Test->TestNotNull(TEXT("Quest autosaved"),Saved))
		{
			Progression->RestoreProfile(RPGTestFreshProfile(Progression->GetProfileView()));
			Test->TestTrue(TEXT("Restore saved quest"),Progression->RestoreProfile(Saved->Profile));
			Test->TestEqual(TEXT("Restored completed state"),Progression->GetProfile().HerbQuestState,2);
			Test->TestFalse(TEXT("Restored completion prevents repeated reward"),Progression->CompleteHerbQuest());
		}
		FRPGProfile Invalid = Completed; Invalid.Herbs = -1;
		Test->TestFalse(TEXT("Reject invalid inventory"),Progression->RestoreProfile(Invalid));
	}
	if (Stage == 2) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation/QuestVillage.png"),true,false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGQuestPIETest,"UnrealTPS.Quests.HarvestAndDelivery",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRPGQuestPIETest::RunTest(const FString& Parameters)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_")))
	{ AddError(TEXT("Quest test requires an isolated RPGTestSaveSlot")); return false; }
	UGameplayStatics::DeleteGameInSlot(Slot,0);
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/RPG_Adventure")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGQuestVerify(this,0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGQuestVerify(this,1));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.f));
	ADD_LATENT_AUTOMATION_COMMAND(FRPGQuestVerify(this,2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.f));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}
#endif
