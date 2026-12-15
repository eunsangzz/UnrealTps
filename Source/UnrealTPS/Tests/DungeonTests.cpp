#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "../Enemy/DungeonSentinel.h"
#include "../Enemy/DungeonBoss.h"
#include "../Components/DuelComponents.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "../Character/TPSCharacter.h"
#include "../World/RPGDungeon.h"
#include "../World/RPGTownNPC.h"
#include "../World/RPGFieldSpawn.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDungeonBossTest,"UnrealTPS.Dungeons.BossPatterns",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDungeonBossTest::RunTest(const FString&)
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
	auto* P=W->SpawnActor<ATPSCharacter>(FVector(300,0,96),FRotator(0,180,0),Params);
	P->GetHealthComponent()->SetMaxHealth(3000.f);
	P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	for (bool Stars : {false,true})
	{
		using M=EDungeonMove;
		auto* B=W->SpawnActor<ADungeonBoss>(Stars ? AStarJudge::StaticClass() : AEmberLord::StaticClass(),
			FVector(0,0,162),FRotator::ZeroRotator,Params);
		TestTrue(TEXT("Starts immune"),B->HealthComponent->IsInvulnerable());
		TestTrue(TEXT("Correct cast layer"),B->AttackAnimation && B->AttackAnimation->IsValidAdditive()==Stars);
		TestTrue(TEXT("Full body break"),B->Stun && !B->Stun->IsValidAdditive());
		B->Engage(P);
		const auto Advance=[&](){ B->Tick(B->PhaseTime+.002f); };
		const auto At=[&](float X,float Y){P->SetActorLocation(FVector(X,Y,96));};
		const auto HP=[&](){return P->GetHealthComponent()->GetCurrentHealth();};
		const float Total=B->HealthComponent->GetMaxHealth();
		Advance();
		TestTrue(TEXT("Opener is parryable"),B->CanParry());
		B->HealthComponent->TakeDamage(.3f*Total,nullptr,P);
		TestEqual(TEXT("Threshold keeps existing cast"),B->Stage(),1);
		const float Before=HP();
		At(300,250);
		Advance();
		TestEqual(TEXT("Sidestep avoids locked attack"),HP(),Before);
		At(300,0);
		Advance();
		B->Tick(.05f);
		TestEqual(TEXT("70 percent"),B->Stage(),2);
		Advance();
		TestTrue(TEXT("New move cannot be parried"),!B->CanParry() && B->Move==(Stars ? M::Cross : M::Eruption));
		TestTrue(TEXT("Parry can be attempted"),P->Parry->Start(B));
		Advance();
		TestTrue(TEXT("Unblockable damage"),HP()<Before && !P->Parry->CanCounter());
		P->Parry->Update(.7f);
		if (Stars)
		{
			const float After=HP();
			TestEqual(TEXT("Second cross"),B->Pulse,1);
			Advance();
			TestEqual(TEXT("First lane becomes gap"),HP(),After);
		}
		else
		{
			At(300,430);
			Advance();
			TestTrue(TEXT("Third eruption retargeted"),B->Pulse==2 && B->Zones.Num()==1 && B->Zones[0].Contains(P->GetActorLocation()));
			At(300,0);
			Advance();
		}
		TestTrue(TEXT("Chain ends once"),B->GetPhase()==EGuardianPhase::Recovery);
		B->HealthComponent->TakeDamage(.4f*Total,nullptr,P);
		Advance(); B->Tick(.05f); Advance();
		TestTrue(TEXT("30 percent special"),B->Stage()==3 && B->Move==(Stars ? M::Eclipse : M::Caldera));
		const float Life=HP();
		At(200,0);
		Advance();
		if (Stars)
		{
			TestEqual(TEXT("Eclipse center initially safe"),HP(),Life);
			Advance();
			TestEqual(TEXT("Eclipse center then bursts"),HP(),Life-40);
		}
		else TestEqual(TEXT("Overlapping rays and disc hit once"),HP(),Life-36);
		B->CastMove(Stars ? M::Meteors : M::Rift);
		TestTrue(TEXT("First phase area attack shape"),!B->CanParry() && B->Zones.Num()==(Stars ? 5 : 3));
		B->ResetFight();
		TestTrue(TEXT("Reset clears zones and health"),B->Zones.IsEmpty() && B->Stage()==1 && B->HealthComponent->GetCurrentHealth()==Total);
		B->Destroy();
		At(300,0);
	}
	W->EndPlay(EEndPlayReason::Quit);
	GEngine->DestroyWorldContext(W);
	W->DestroyWorld(false);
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
		if (!FApp::CanEverRender()) return;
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
	auto* Growth=P->GetProgression();
	auto Visit=[&](ERPGTownRole Role)
	{
		for (TActorIterator<ARPGTownNPC> It(World); It; ++It)
			if (It->Service==Role)
			{
				const FVector Look=-It->GetActorForwardVector();
				Move(It->GetActorLocation()-Look*180+FVector(0,0,20));
				PC->SetControlRotation(Look.Rotation());
				It->Interact_Implementation(P);
				Test->TestTrue(TEXT("Can open service"),PC->GetTownService()==*It);
				return *It;
			}
		Test->AddError(TEXT("Missing town service"));
		return static_cast<ARPGTownNPC*>(nullptr);
	};
	auto Approach=[&](EDungeonRoute Route)
	{
		if (auto* Portal=Gate(Route)) Move(Portal->GetActorLocation()+FVector(-180,0,14));
		else Test->AddError(TEXT("Missing portal"));
	};
	auto Enter=[&](EDungeonRoute Route)
	{
		if (Test->TestTrue(TEXT("F selects intended portal"),Gate(Route) && PC->GetInteractionTarget()==Gate(Route))) PC->Interact();
	};
	const auto Region=Stars ? EDungeonRoute::Grove : EDungeonRoute::Canyon;
	const auto Side=Stars ? EDungeonRoute::Vault : EDungeonRoute::Pit;
	const auto Main=Stars ? EDungeonRoute::Sanctum : EDungeonRoute::Mine;
	static int32 StonesBefore=0, GearBefore=0;
	static double FinisherDeadline=0;
	if (Stage==0)
	{
		Test->TestTrue(TEXT("Start in village"), World->GetMapName().EndsWith(TEXT("RPG_Adventure")));
		if (!Stars)
		{
			auto Initial = Growth->GetProfile();
			Initial.Gold=50;
			Growth->RestoreProfile(Initial);
			auto* Kyle=Visit(ERPGTownRole::Ranger);
			Test->TestTrue(TEXT("Story accepted"),Growth->ManageTrail(Kyle));
			Test->TestFalse(TEXT("Cannot report early"),Growth->ManageTrail(Kyle));
			for (int32 I=0;I<4;++I)
			{
				Test->TestTrue(TEXT("Accept order"),Growth->ManageOrder(Kyle,ERPGExpedition(I)));
				Test->TestFalse(TEXT("Cannot claim early"),Growth->ManageOrder(Kyle,ERPGExpedition(I)));
			}
			PC->CloseMenus();
		}
		auto* Entry=Gate(Region);
		if (!Test->TestNotNull(TEXT("Entry portal placed"),Entry)) return true;
		Move(Entry->GetActorLocation()+FVector(-180,0,14));
		return true;
	}
	if (Stage==1)
	{
		Enter(Region);
		return true;
	}
	if (Stage>=40)
	{
		const FString FieldName=Stars ? TEXT("RPG_StarGrove") : TEXT("RPG_EmberCanyon");
		switch (Stage)
		{
		case 40:
		{
			Test->TestTrue(TEXT("Regional safe start"),World->GetMapName().EndsWith(FieldName) && P->IsInSafeArea());
			int32 Count=0;
			for (TActorIterator<ARPGTownNPC> It(World);It;++It) ++Count;
			Test->TestEqual(TEXT("One local vendor"),Count,1);
			for (const auto Route : {Side,Main,EDungeonRoute::Home})
			{
				if (!Gate(Route)) { Test->AddError(TEXT("Missing regional gate")); continue; }
				auto* Path=UNavigationSystemV1::FindPathToLocationSynchronously(World,P->GetActorLocation(),
					Gate(Route)->GetActorLocation()-FVector(180,0,15));
				Test->TestTrue(TEXT("Continuous road from hamlet to each gate"),Path && Path->IsValid() && !Path->IsPartial());
			}
			Shot(TEXT("Outpost"));
			break;
		}
		case 41: PC->ToggleAtlas(); break;
		case 42:
			Test->TestTrue(TEXT("Atlas pauses"),PC->IsAtlasOpen() && UGameplayStatics::IsGamePaused(PC));
			Shot(TEXT("Atlas"));
			break;
		case 43:
		{
			PC->CloseMenus();
			auto* Seller=Visit(ERPGTownRole::Apothecary);
			const int64 Gold=Bag.Gold;
			Test->TestTrue(TEXT("Potion without herbs"), Growth->BuyPotion(Seller) && Bag.Potions==Index+1 && Bag.Gold==Gold-25);
			PC->CloseMenus();
			Test->TestFalse(TEXT("Remote purchase rejected"), Growth->BuyPotion(Seller));
			Move(FVector(2090,0,110));
			break;
		}
		case 44: Shot(TEXT("Road")); break;
		case 45:
		{
			int32 Count=0;
			for (TActorIterator<ARPGFieldSpawn> It(World);It;++It)
			{
				if (!It->CurrentEnemy) continue;
				if (++Count<=3)
				{
					It->CurrentEnemy->HealthComponent->Die(PC,P);
					It->CurrentEnemy->GrantDeathRewards(PC);
				}
			}
			Test->TestEqual(TEXT("Field populated"),Count,8);
			Test->TestEqual(TEXT("Three kills per area"),int32(Stars ? Bag.GroveKills : Bag.CanyonKills),3);
			Approach(Side);
			break;
		}
		case 46: Enter(Side); break;
		case 47:
			Test->TestTrue(TEXT("Small dungeon"),Mode && Mode->IsSmall() && Mode->IsSanctum()==Stars && Mode->RoomCount()==2);
			Move(FVector(975,0,110));
			break;
		case 48:
			Test->TestTrue(TEXT("Pair guarding entry"),Mode && Mode->InCombat() && Mode->Remaining()==2);
			Shot(TEXT("SidePair")); break;
		case 49: Kill(false); Move(FVector(4180,Stars?600:-600,110)); break;
		case 50:
			Test->TestTrue(TEXT("Elite room"),Mode && Mode->RoomIndex()==1 && Mode->Remaining()==1 && !Mode->GetDuelBoss());
			Shot(TEXT("SideElite")); break;
		case 51:
			Kill(false);
			Test->TestTrue(TEXT("Side order credited"),Mode && Mode->IsComplete() && (Bag.OrdersReady & (Stars?4:1)));
			Test->TestTrue(TEXT("Elite cannot drop boss option"),!Bag.Equipment.IsEmpty() && Bag.Equipment.Last().Special==ERPGSpecialOption::None);
			Approach(EDungeonRoute::Finish); break;
		case 52: Enter(EDungeonRoute::Finish); break;
		case 53:
			Test->TestTrue(TEXT("Local return after small dungeon"),World->GetMapName().EndsWith(FieldName) && P->IsInSafeArea());
			StonesBefore=Bag.Materials[1];
			GearBefore=Bag.Equipment.Num();
			Approach(Main); break;
		case 54: Enter(Main); break;
		case 55:
			Test->TestTrue(TEXT("Local return after main dungeon"),World->GetMapName().EndsWith(FieldName) && P->IsInSafeArea());
			Approach(EDungeonRoute::Home); break;
		case 56: Enter(EDungeonRoute::Home); break;
		case 57:
		{
			auto* Kyle=Visit(ERPGTownRole::Ranger);
			const int64 Gold=Bag.Gold;
			Test->TestTrue(TEXT("All branches restored"),Bag.TrailReady() && Bag.OrdersReady==15);
			Test->TestTrue(TEXT("Report story"),Growth->ManageTrail(Kyle));
			Test->TestFalse(TEXT("Story only once"),Growth->ManageTrail(Kyle));
			for (int32 I=0;I<4;++I) Test->TestTrue(TEXT("Claim completed order"),Growth->ManageOrder(Kyle,ERPGExpedition(I)));
			Test->TestTrue(TEXT("Cleared orders and exact gold"),Bag.Gold==Gold+950 && !Bag.OrdersReady && !Bag.Orders);
			Test->TestTrue(TEXT("Repeat needs fresh clear"),Growth->ManageOrder(Kyle,ERPGExpedition::CinderPit)
				&& !Growth->ManageOrder(Kyle,ERPGExpedition::CinderPit));
			PC->CloseMenus();
			break;
		}
		}
		return true;
	}
	if (Stage==30)
	{
		for (const auto& Item : Bag.Equipment)
			if (Item.Special!=ERPGSpecialOption::None) Test->TestTrue(TEXT("Boss gear equips after return"), P->GetProgression()->SetEquipment(Item.Id,true));
		PC->ToggleEquipment();
		PC->ToggleInventory();
		return true;
	}
	if (Stage==31)
	{
		if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Automation/DungeonOptions.png"),true,false);
		return true;
	}
	if (Stage==15)
	{
		Test->TestTrue(TEXT("Village return"),World->GetMapName().EndsWith(TEXT("RPG_Adventure")));
		Test->TestEqual(TEXT("Embers kept"),Bag.Embers,11);
		Test->TestEqual(TEXT("Stars kept"),Bag.StarCrystals,Stars ? 11 : 0);
		Test->TestEqual(TEXT("Boss payouts"),Bag.Equipment.Num(),GearBefore+1);
		if (!Bag.Equipment.IsEmpty())
			Test->TestTrue(TEXT("Guaranteed dungeon option"),Bag.Equipment.Last().Special==
				(Stars ? ERPGSpecialOption::StarReflux : ERPGSpecialOption::EmberBurst));
		Test->TestEqual(TEXT("Stones"),Bag.Materials[1]-StonesBefore,Stars ? 16 : 12);
		if (Stars) Shot(TEXT("Village"));
		return true;
	}
	if (!Test->TestNotNull(TEXT("Correct dungeon game mode"),Mode)) return true;
	Test->TestEqual(TEXT("Route"),Mode->IsSanctum(),Stars);
	if (FApp::CanEverRender() && Stars && (Stage==19 || Stage==22 || Stage==25 || Stage==27))
	{
		if (auto* Judge=Mode->GetDuelBoss())
		{
			const FVector Body=Judge->GetMesh()->GetBoneLocation(TEXT("body"));
			Test->TestTrue(TEXT("Flying boss stays over its collision capsule"),
				FVector::Dist2D(Body,Judge->GetActorLocation())<70 && Body.Z>60 && Body.Z<295);
			FVector2D Pixel;
			Test->TestTrue(TEXT("Judge is within shot"),PC->ProjectWorldLocationToScreen(Body,Pixel) &&
				Pixel.Y>0 && Pixel.Y<GEngine->GameViewport->Viewport->GetSizeXY().Y);
		}
	}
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
			if (!FApp::CanEverRender()) continue;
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
	case 11:
	{
		auto* Boss=Cast<ADungeonBoss>(Mode->GetDuelBoss());
		if (!Test->TestNotNull(TEXT("Boss spawned"),Boss)) return true;
		Test->TestTrue(TEXT("Correct boss type"),Stars ? Boss->IsA<AStarJudge>() : Boss->IsA<AEmberLord>());
		Test->TestEqual(TEXT("One boss"),Mode->Remaining(),1);
		Boss->SetActorTickEnabled(false);
		Move(FVector(7760,0,100));
		Boss->SetActorLocationAndRotation(FVector(8300,0,164),FRotator(0,180,0));
		Boss->CastMove(Stars ? EDungeonMove::StarLance : EDungeonMove::MoltenFist);
		Boss->Tick(.46f);
		break;
	}
	case 19: Shot(TEXT("Boss")); break;
	case 20:
	{
		auto* Boss=Cast<ADungeonBoss>(Mode->GetDuelBoss());
		if (!Boss) return true;
		Boss->HealthComponent->TakeDamage(Boss->HealthComponent->GetMaxHealth()*.35f,PC,P);
		Test->TestTrue(TEXT("Started telegraph keeps phase"),Boss->Stage()==1 && Boss->CanParry());
		P->StartParry();
		Boss->Tick(Boss->PhaseTime+.01f);
		Test->TestTrue(TEXT("Player E interrupts dungeon attack"),P->Parry->CanCounter());
		P->StartFire();
		break;
	}
	case 21:
	{
		auto* Boss=Cast<ADungeonBoss>(Mode->GetDuelBoss());
		if (!Boss) return true;
		Test->TestEqual(TEXT("Parry counter on dungeon boss"),Boss->Stagger->GetFraction(),.5f);
		Boss->Tick(1.3f); Boss->Tick(.02f); Boss->Tick(1.16f); Boss->Tick(.5f);
		Test->TestTrue(TEXT("Second phase signature"),Boss->Stage()==2 &&
			Boss->Move==(Stars ? EDungeonMove::Cross : EDungeonMove::Eruption));
		break;
	}
	case 22: Shot(TEXT("Phase2")); break;
	case 23:
	{
		auto* Boss=Cast<ADungeonBoss>(Mode->GetDuelBoss());
		if (!Boss) return true;
		Boss->CastMove(Stars ? EDungeonMove::StarLance : EDungeonMove::MoltenFist);
		P->StartParry();
		Boss->Tick(Boss->PhaseTime+.01f);
		P->StartFire();
		break;
	}
	case 24:
	{
		auto* Boss=Cast<ADungeonBoss>(Mode->GetDuelBoss());
		if (!Boss) return true;
		Boss->Tick(.66f);
		Test->TestTrue(TEXT("Dungeon finisher prompt"),P->Finisher->CanStart(Boss));
		FinisherDeadline=World->GetTimeSeconds()+3.0;
		P->StartFire();
		break;
	}
	case 25:
		Test->TestTrue(TEXT("Dungeon cinematic"),P->Parry->GetAction()==EDuelAction::Finisher);
		Shot(TEXT("Finisher")); break;
	case 26:
	{
		auto* Boss=Cast<ADungeonBoss>(Mode->GetDuelBoss());
		if (!Boss) return true;
		// Screenshot readback can stall wall time while the montage advances in game time.
		if (P->DuelLocked() && World->GetTimeSeconds()<FinisherDeadline) return false;
		Test->TestTrue(TEXT("Special releases input"),!P->DuelLocked() && Boss->GetPhase()==EGuardianPhase::StaggerRecover);
		Boss->HealthComponent->TakeDamage(Boss->HealthComponent->GetMaxHealth()*.38f,PC,P);
		Boss->Tick(.75f); Boss->Tick(.02f); Boss->Tick(1.16f); Boss->Tick(.72f);
		Test->TestTrue(TEXT("Final phase signature"),Boss->Stage()==3 &&
			Boss->Move==(Stars ? EDungeonMove::Eclipse : EDungeonMove::Caldera));
		break;
	}
	case 27: Shot(TEXT("Phase3")); break;
	case 28:
	{
		auto* Boss=Cast<ADungeonBoss>(Mode->GetDuelBoss());
		if (!Boss) return true;
		P->GetHealthComponent()->Die();
		Mode->RespawnInTown(PC);
		Boss->SetActorTickEnabled(true);
		Test->TestTrue(TEXT("Boss retry clears old phase and zones"),
			!Mode->InCombat() && Boss->Stage()==1 && Boss->Zones.IsEmpty() && Boss->Stagger->GetFraction()==0 &&
			Boss->HealthComponent->GetHealthPercent()==1 && Boss->HealthComponent->IsInvulnerable());
		break;
	}
	case 29:
		Test->TestTrue(TEXT("Boss checkpoint"),P->GetActorLocation().X>5900 && !P->IsDead());
		Move(FVector(7530,0,110));
		break;
	case 12:
	{
		auto* Boss=Cast<ADungeonBoss>(Mode->GetDuelBoss());
		if (!Test->TestNotNull(TEXT("Retriggered boss"),Boss)) return true;
		const int32 Before=Stars ? Bag.StarCrystals : Bag.Embers;
		Boss->HealthComponent->TakeDamage(9999,PC,P);
		Boss->GrantDeathRewards(PC);
		Test->TestEqual(TEXT("Boss pays crystals once"),(Stars ? Bag.StarCrystals : Bag.Embers)-Before,3);
		Test->TestTrue(TEXT("Death clears boss and marks"),!Mode->GetDuelBoss() && Boss->Zones.IsEmpty());
		Test->TestTrue(TEXT("Complete"),Mode->IsComplete() && !Mode->InCombat());
		break;
	}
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
			if (Step==1 || Step==14)
			{
				for (int32 S=Step==1 ? 40 : 55;S<=(Step==1 ? 54 : 56);++S)
				{
					ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(S==40 || S==47 || S==53 || S==55 ? 2.6f : .53f));
					ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,I,S));
				}
			}
			if (Step==11)
			{
				const float BossDelays[]={.35f,.35f,1.25f,.35f,.35f,1.25f,.78f,1.58f,.35f,.35f,.55f};
				for (int32 S=19;S<=29;S++)
				{
					ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(BossDelays[S-19]));
					ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,I,S));
				}
			}
			if (Step==5)
			{
				ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,I,16));
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.32f));
				ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,I,17));
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.16f));
				ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,I,18));
			}
		}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,1,57));
	ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,1,30));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.7f));
	ADD_LATENT_AUTOMATION_COMMAND(FDungeonJourneyStep(this,1,31));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	return true;
}
#endif
