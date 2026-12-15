#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SViewport.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "NavigationSystem.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "../UI/RPGAtlasWidget.h"
#include "../World/RPGTreasure.h"
#include "../World/RPGDungeon.h"
#include "../Character/TPSCharacter.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGProgressionComponent.h"

namespace ExplorationTest
{
	struct FStop { const TCHAR* Map; int32 Count; int32 Town; };
	const FStop Stops[]={
		{TEXT("RPG_Adventure"),2,0},
		{TEXT("RPG_EmberCanyon"),2,1},
		{TEXT("RPG_Adventure"),2,0},
		{TEXT("RPG_StarGrove"),2,2},
		{TEXT("RPG_EmberCanyon"),2,1},
		{TEXT("RPG_StarGrove"),2,2},
		{TEXT("RPG_CinderPit"),1,-1},
		{TEXT("RPG_MoonVault"),1,-1},
		{TEXT("RPG_EmberMine"),2,-1},
		{TEXT("RPG_StarSanctum"),2,-1},
		{TEXT("RPG_BossRuins"),1,-1},
		{TEXT("RPG_Adventure"),2,0}
	};
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FExploreStep,FAutomationTestBase*,Test,int32,Index,int32,Phase);
bool FExploreStep::Update()
{
	using namespace ExplorationTest;
	UWorld* W=GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
	auto* PC=W ? Cast<ARPGPlayerController>(W->GetFirstPlayerController()) : nullptr;
	auto* Hero=PC ? Cast<ATPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Test->TestNotNull(TEXT("Player"),Hero)) return true;
	auto* Growth=Hero->GetProgression();
	const auto& Profile=Growth->GetProfileView();
	const auto& Stop=Stops[Index];
	if (!Test->TestEqual(TEXT("Correct destination"),UGameplayStatics::GetCurrentLevelName(W,true),FString(Stop.Map))) return true;
	const bool Repeat=Index==2 || Index==4 || Index==5 || Index==11;
	auto Shot=[&](const TCHAR* Name)
	{
		if (FApp::CanEverRender())
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation")/(FString(Name)+TEXT(".png")),true,false);
	};
	auto Move=[&](FVector Pos,FVector Direction)
	{
		auto Rot=Direction.Rotation();
		Hero->SetActorLocationAndRotation(Pos,Rot,false,nullptr,ETeleportType::TeleportPhysics);
		Rot.Pitch=-18;
		PC->SetControlRotation(Rot);
	};
	auto Portal=[&](EDungeonRoute Route)->ADungeonPortal*
	{
		for (TActorIterator<ADungeonPortal> It(W);It;++It) if (It->Route==Route) return *It;
		return nullptr;
	};
	TArray<ARPGTreasure*> Chests;
	for (TActorIterator<ARPGTreasure> It(W);It;++It) Chests.Add(*It);
	if (!Test->TestEqual(TEXT("Spawned chest count"),Chests.Num(),Stop.Count)) return true;
	Chests.Sort([](const auto& A,const auto& B){return A.GetKey().LexicalLess(B.GetKey());});
	if (Phase==0)
	{
		Test->TestEqual(TEXT("Correct local counts"),ARPGTreasure::Progress(W,Profile),FIntPoint(Repeat ? Stop.Count : 0,Stop.Count));
		Test->TestTrue(TEXT("Out of range"),!Chests[0]->CanInteract_Implementation(Hero));
		if (Stop.Town>=0)
		{
			Test->TestTrue(TEXT("Arrival at village"),Hero->IsInSafeArea() && (Profile.TownsVisited & (1<<Stop.Town)));
			Test->TestFalse(TEXT("Map required"),PC->TravelTo((Stop.Town+1)%3));
		}
		PC->ToggleAtlas();
		Test->TestTrue(TEXT("Open atlas"),PC->IsAtlasOpen());
		if (Index<=1) Test->TestFalse(TEXT("Unknown target"),PC->TravelTo(2));
		Test->TestFalse(TEXT("No self travel"),PC->TravelTo(Stop.Town));
		Test->TestFalse(TEXT("No invalid target"),PC->TravelTo(255));
		if (Stop.Town<0) Test->TestFalse(TEXT("No dungeon escape"),PC->TravelTo(0));
		if (Index==3) Shot(TEXT("TravelAtlas"));
		if (Index==6) Shot(TEXT("TreasureDungeon"));
		return true;
	}
	if (Phase==1)
	{
		PC->CloseMenus();
		if (Repeat)
		{
			for (auto* Chest : Chests) Test->TestFalse(TEXT("Opened after load"),Chest->GetActorEnableCollision());
			return true;
		}
	}
	if (Phase==1 || Phase==3)
	{
		const int32 N=Phase/2;
		if (!Chests.IsValidIndex(N)) return true;
		auto* Chest=Chests[N];
		const FVector Approach=Chest->GetActorLocation()+Chest->GetActorForwardVector()*155+FVector(0,0,62);
		FNavLocation Projected;
		auto* Nav=UNavigationSystemV1::GetCurrent(W);
		Test->TestTrue(*FString::Printf(TEXT("Walkable approach to %s"),*Chest->GetKey().ToString()),
			Nav && Nav->ProjectPointToNavigation(Approach,Projected,FVector(60,60,160)));
		Move(Approach,-Chest->GetActorForwardVector());
		if (Index==1)
		{
			PC->ToggleAtlas();
			Test->TestFalse(TEXT("No fast travel from field"),PC->TravelTo(0));
			PC->CloseMenus();
		}
		return true;
	}
	if (Phase==2 || Phase==4)
	{
		const int32 N=Phase/2-1;
		auto* Chest=Chests[N];
		const auto Gold=Profile.Gold;
		const auto Stones=Profile.Materials[1];
		Test->TestTrue(*FString::Printf(TEXT("F selects %s"),*Chest->GetKey().ToString()),PC->GetInteractionTarget()==Chest);
		PC->Interact();
		Test->TestTrue(TEXT("First claim"),Profile.Gold==Gold+80 && Profile.Materials[1]==Stones+2);
		Chest->Interact_Implementation(Hero);
		Test->TestTrue(TEXT("No double claim"),!Chest->GetActorEnableCollision() && Profile.Gold==Gold+80);
		Test->TestEqual(TEXT("Local counter advanced"),ARPGTreasure::Progress(W,Profile),FIntPoint(N+1,Stop.Count));
		return true;
	}
	if (Phase==7)
	{
		Shot(TEXT("TreasureClose"));
		return true;
	}
	if (Phase==8)
	{
		PC->ToggleAtlas();
		Shot(TEXT("TreasurePartial"));
		return true;
	}
	if (Phase==9) { PC->CloseMenus(); return true; }
	if (Phase==5)
	{
		if (Index==11)
		{
			Test->TestEqual(TEXT("Every unique key"),Profile.OpenedTreasures.Num(),13);
			Test->TestTrue(TEXT("All rewards preserved"),Profile.Gold==1040 && Profile.Materials[1]==26);
			PC->ToggleAtlas();
			Shot(TEXT("TravelComplete"));
			return true;
		}
		if (Index==0 || Index==2)
		{
			auto* Gate=Portal(Index==0 ? EDungeonRoute::Canyon : EDungeonRoute::Grove);
			if (Gate) Move(Gate->GetActorLocation()+FVector(-180,0,10),FVector::ForwardVector);
		}
		else if (Index==1 || Index==3 || Index==4)
		{
			auto* Gate=Portal(EDungeonRoute::Home);
			if (Gate) Move(Gate->GetActorLocation()+FVector(210,0,10),-FVector::ForwardVector);
			if (!Repeat)
			{
				// A nearby field monster may have hit us. Exercise the lock and let game time pass.
				Growth->MarkCombat();
				PC->ToggleAtlas();
				Test->TestFalse(TEXT("No travel until combat lock expires"),PC->TravelTo(Stops[Index+1].Town));
				PC->CloseMenus();
			}
		}
		return true;
	}
	if (Phase==10)
	{
		PC->ToggleAtlas();
		return true;
	}
	if (Phase==6)
	{
		if (Index==0 || Index==2) PC->Interact();
		else if (Index==1 || Index==3 || Index==4)
		{
			const int32 Town=Stops[Index+1].Town;
			Test->TestTrue(TEXT("Visited village selectable"),PC->CanTravelTo(Town));
			if (!FApp::CanEverRender()) PC->TravelTo(Town);
			else
			{
				TArray<UUserWidget*> Widgets;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(W,Widgets,URPGAtlasWidget::StaticClass());
				if (!Test->TestEqual(TEXT("One atlas"),Widgets.Num(),1)) return true;
				const auto Widget=Widgets[0]->TakeWidget();
				const auto Geo=Widget->GetCachedGeometry();
				if (Index==3)
				{
					const auto View=W->GetGameViewport()->GetGameViewportWidget();
					const auto& ViewGeo=View->GetCachedGeometry();
					const auto Size=ViewGeo.GetLocalSize();
					const auto Pos=ViewGeo.LocalToAbsolute(Size*.5+FVector2D(0,-214)*FMath::Min(Size.X/1280.,Size.Y/720.));
					Test->TestTrue(TEXT("Atlas fills the viewport"),Geo.IsUnderLocation(Pos));
					const TSet<FKey> Buttons{EKeys::LeftMouseButton};
					FPointerEvent Click(0,Pos,Pos,Buttons,EKeys::LeftMouseButton,0,FModifierKeysState());
					Widget->OnMouseButtonDown(Geo,Click);
				}
				else
				{
					FKeyEvent Key(Town==0 ? EKeys::One : EKeys::Three,FModifierKeysState(),0,false,0,0);
					Widget->OnPreviewKeyDown(Geo,Key);
				}
			}
			Test->TestFalse(TEXT("Travel closes the map"),PC->IsAtlasOpen());
		}
		else UGameplayStatics::OpenLevel(W,FName(Stops[Index+1].Map));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExploreRun,"UnrealTPS.Exploration.Route",EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FExploreRun::RunTest(const FString&)
{
	FString Slot;
	if (!FParse::Value(FCommandLine::Get(),TEXT("RPGTestSaveSlot="),Slot) || !Slot.StartsWith(TEXT("RPGTest_")) ||
		UGameplayStatics::DoesSaveGameExist(Slot,0))
	{ AddError(TEXT("A fresh isolated RPGTest_ slot is required.")); return false; }
	for (int32 I=0;I<UE_ARRAY_COUNT(ExplorationTest::Stops);++I)
	{
		const bool Repeat=I==2 || I==4 || I==5 || I==11;
		auto Step=[&](int32 Phase,float Delay)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Delay));
			ADD_LATENT_AUTOMATION_COMMAND(FExploreStep(this,I,Phase));
		};
		Step(0,2.1f);
		Step(1,.4f);
		if (!Repeat)
		{
			if (I==1) Step(7,.5f);
			Step(2,.4f);
			if (I==1) { Step(8,.25f); Step(9,.5f); }
			if (ExplorationTest::Stops[I].Count>1) { Step(3,.25f); Step(4,.4f); }
		}
		Step(5,.2f);
		if (I==1 || I==3 || I==4) Step(10,Repeat ? .25f : 5.45f);
		if (I!=11) Step(6,.45f);
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.7f));
	return true;
}
#endif
