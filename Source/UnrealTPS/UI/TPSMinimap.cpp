#include "TPSHUD.h"
#include "RPGAtlasWidget.h"
#include "../RPG/RPGPlayerController.h"
#include "../World/RPGTreasure.h"
#include "../World/RPGSecretPassage.h"
#include "RPGUIStyle.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Enemy/EnemyCharacter.h"
#include "../Enemy/DuelBoss.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../World/RPGBossPortal.h"
#include "../World/RPGBossGameMode.h"
#include "../World/RPGDungeon.h"
#include "../World/RPGEquipmentActor.h"
#include "../World/RPGQuestActor.h"
#include "../World/RPGTownNPC.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"

namespace RPGMap
{
	// +X is east, +Y is south. 25 cm per texel including the margins beyond the playable map.
	constexpr int32 Width = 1120, Height = 720, Pitch = 25;
	constexpr float Range = 3000.f;
	FVector2D UV(FVector2D P) { return FVector2D((P.X+6750)/(Width*Pitch), (P.Y+9000)/(Height*Pitch)); }

	// The same trail and lots as ApplyNaturePass and DesignElderboomVillage.
	float Trail(float X)
	{
		if (X > 9900) return 58*FMath::Sin((X-9900)*.0022f)*FMath::SmoothStep(9900.f,10600.f,X)*(1-FMath::SmoothStep(11500.f,12500.f,X));
		return 500*FMath::SmoothStep(2000.f,4500.f,X)*(1-FMath::SmoothStep(6800.f,8500.f,X))
			+ (46*FMath::Sin(X*.0025f)+21*FMath::Sin(X*.0056f))*FMath::SmoothStep(1700.f,3300.f,X)*(1-FMath::SmoothStep(7400.f,8450.f,X));
	}

	FColor Terrain(int32 X, int32 Y, float Road, bool bArena, int32 Dungeon)
	{
		const int32 D2 = X*X + Y*Y;
		const FColor Edge(22,33,43), Stone(115,111,97), Path(206,175,116);
		if (Dungeon==5 || Dungeon==6)
		{
			const int32 V= Dungeon==5 ? Y : -Y;
			if (X< -900 || X>4200 || FMath::Abs(V)>1470 || (X<500 && FMath::Abs(V)>400)) return Edge;
			if ((FMath::Abs(X-1250)<210 && V<550) || (FMath::Abs(X-2400)<230 && V> -550)
				|| (FMath::Abs(X-3370)<155 && V< -110)) return Edge;
			const int32 Shade=FMath::RoundToInt(34*FMath::PerlinNoise2D(FVector2D(X,V)/325.));
			return Dungeon==5 ? FColor(141+Shade,69+Shade,38) : FColor(34,87+Shade,121+Shade);
		}
		if (Dungeon<0)
		{
			if (X<-1900 || X>10400 || FMath::Abs(Y)>3500) return Edge;
			const bool Blue=Dungeon==-2;
			const float Noise=FMath::PerlinNoise2D(FVector2D(X,Y)/710.);
			const int32 N=FMath::RoundToInt(48*Noise);
			const float Rim=FMath::Min3(3500-FMath::Abs(Y),X+1900,10400-X)+Noise*680;
			if (Rim<105) return Edge;
			if (Rim<425) return Blue ? FColor(24,48+N/2,57) : FColor(70+N/2,41,38);
			if (D2<820*820) return D2>715*715 ? Path : Stone;
			if (FMath::Abs(Y-Road)<160 || (FMath::Abs(X-4700)<145 && (Blue ? Y>Road : Y<Road) && FMath::Abs(Y)<2700)) return Path;
			if (FMath::Abs(X)<1410 && FMath::Abs(Y)>795 && FMath::Abs(Y)<1370)
				return FMath::Abs(X)<100 || FMath::Abs(Y)<880 ? Stone : FColor(166,97,67);
			if (FMath::Abs(Y-Road)>675 && FMath::Abs(X-4700)>420)
			{
				const int32 Band=FMath::RoundToInt((FMath::Abs(Y)+Noise*640)/150);
				if (Band%5==0) return Blue ? FColor(34,87+N/2,70) : FColor(107+N/2,59,42);
			}
			return Blue ? FColor(38,95+N,82+N) : FColor(134+N,69+N,43);
		}
		if (Dungeon)
		{
			if (Dungeon>2)
			{
				if (X>6000) return Edge;
				Dungeon-=2;
			}
			const int32 DY=Dungeon==2 ? 600 : -600;
			if (X<-1000 || X>9200) return Edge;
			const int32 Room=FMath::Clamp(X/3200,0,2);
			if (X<400) return FMath::Abs(Y)<450 ? Stone : Edge;
			if (FMath::Abs(X-1600-3200*Room)>1200) return FMath::Abs(Y-DY/2)<330 ? Path : Edge;
			const int32 MaxY=Dungeon==2 ? (Room==0 ? 1080 : Room==1 ? 1440 : 1240) : (Room==0 ? 970 : Room==1 ? 1120 : 1160);
			const int32 OffsetY=FMath::Abs(Y-(Room==1 ? DY : 0));
			if (OffsetY>MaxY) return Edge;
			return OffsetY>MaxY-80 ? Path : Dungeon==2 ? FColor(52,103,143) : FColor(127,73,44);
		}
		if (bArena)
		{
			if (X >= -3000 && X < -1800 && FMath::Abs(Y) < 400) return Stone;
			if (D2 > 2050*2050) return Edge;
			if (D2 > 1910*1910 || FMath::Abs(D2 - 1750*1750) < 140000) return Path;
			return FColor(74,83,96);
		}
		if (X < -3000 || X > 17250 || FMath::Abs(Y)>5000) return Edge;
		if (X >= 8500 && X <= 9900) return FMath::Abs(Y)<310 ? Path : FColor(40,100,135);
		if (X < 2250)
		{
			if (D2 < 775*775) return D2 > 690*690 ? Path : Stone;
			const int32 DX = FMath::Abs(X - (X<0 ? -1250 : 850));
			const int32 DY = FMath::Abs(Y - (X<0 ? (Y>0 ? 1660 : -1750) : (Y>0 ? 1750 : -1700)));
			if (DX < 625 && DY < 300)
				return DX>555 || DY>235 ? FColor(45,35,33) : FColor(167,96,63);
			if (DX < 100 && FMath::Abs(Y) < 1500) return Path;
		}
		if (X>13450 && X<14450 && Y>1300 && Y<3300) return FColor(117,117,126);
		if (X>=-1500 && X<16150 && FMath::Abs(Y-Road)<165) return Path;
		if (X>12450 && X<15450 && Y>-500 && Y<1300) return Stone;
		const float Noise = FMath::PerlinNoise2D(FVector2D(X,Y)/420.);
		const int32 Green = (X<2250 ? 87 : X<8500 ? 105 : 74) + FMath::RoundToInt(38*Noise);
		return FColor(Green-29, Green, Green-15);
	}

	// Rasterize once per HUD. Only the fan's UVs and live markers move each frame.
	UTexture2D* MakeChart(bool bArena,int32 Dungeon)
	{
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(Width*Height);
		for (int32 I=0; I<Width; ++I)
		{
			const int32 X = I*Pitch - 6750;
			const float Road = Trail(X);
			for (int32 J=0; J<Height; ++J)
				Pixels[J*Width+I] = Terrain(X,J*Pitch-9000,Road,bArena,Dungeon);
		}
		auto* Tex = UTexture2D::CreateTransient(Width,Height,PF_B8G8R8A8,NAME_None,
			TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num()*sizeof(FColor)));
		if (Tex)
		{
			Tex->Filter = TF_Bilinear;
			Tex->AddressX = Tex->AddressY = TA_Clamp;
			Tex->UpdateResource();
		}
		return Tex;
	}

	int32 ChartId(UWorld* World)
	{
		if (const auto* D=World->GetAuthGameMode<ARPGDungeonMode>())
			return (D->IsSanctum() ? 2 : 1) + (D->IsSmall() ? 2 : 0);
		if (const auto* Cave=FSecretCave::Inside(World)) return 4+Cave->Region;
		const FString Map=World->GetMapName();
		return Map.EndsWith(TEXT("RPG_EmberCanyon")) ? -1 : Map.EndsWith(TEXT("RPG_StarGrove")) ? -2 : 0;
	}

	void Triangle(TArray<FCanvasUVTri>& Batch, FVector2D A, FVector2D B, FVector2D C, FLinearColor Color)
	{
		FCanvasUVTri& T = Batch.AddDefaulted_GetRef();
		T.V0_Pos=A; T.V1_Pos=B; T.V2_Pos=C;
		T.V0_Color=T.V1_Color=T.V2_Color=Color;
	}
}

void ATPSHUD::DrawMinimap(const ATPSCharacter* Player, float Scale, bool bArena)
{
	using namespace RPGMap;
	const auto* Dungeon=GetWorld()->GetAuthGameMode<ARPGDungeonMode>();
	if (!MapTerrain) MapTerrain = MakeChart(bArena,ChartId(GetWorld()));
	if (!MapTerrain || !MapTerrain->GetResource()) return;
	const FVector2D Origin(Player->GetActorLocation());
	const FVector2D Center(Canvas->ClipX-101*Scale,106*Scale);
	const float Radius = 80.f*Scale;
	const FLinearColor Dark(.014f,.018f,.027f), Gold(.94f,.68f,.3f), Cyan(.19f,.85f,1.f);
	TArray<FCanvasUVTri> Fan, Shapes;
	Fan.Reserve(64);
	Shapes.Reserve(200);
	auto Disc = [&](FVector2D Pos, float Size, FLinearColor Ink, int32 Sides=12)
	{
		FVector2D Last(Size,0);
		for (int32 I=1; I<=Sides; ++I)
		{
			const FVector2D Next = FVector2D(Size,0).GetRotated(360.*I/Sides);
			Triangle(Shapes,Pos,Pos+Last,Pos+Next,Ink);
			Last=Next;
		}
	};
	Disc(Center,Radius+6*Scale,Dark,64);
	Disc(Center,Radius+4*Scale,Gold*.65f,64);
	Disc(Center,Radius+2*Scale,Dark,64);
	Canvas->K2_DrawTriangle(nullptr,MoveTemp(Shapes));
	for (int32 I=0; I<64; ++I)
	{
		const FVector2D A=FVector2D(1,0).GetRotated(360.*I/64);
		const FVector2D B=FVector2D(1,0).GetRotated(360.*(I+1)/64);
		Triangle(Fan, Center,Center+A*Radius,Center+B*Radius,FLinearColor::White);
		auto& T = Fan.Last();
		T.V0_UV = UV(Origin);
		T.V1_UV = UV(Origin+A*Range);
		T.V2_UV = UV(Origin+B*Range);
	}
	Canvas->K2_DrawTriangle(MapTerrain,MoveTemp(Fan));

	Shapes.Reserve(384);
	const auto* Growth = Player->GetProgression();
	const int32 Quest = Growth ? Growth->GetProfileView().HerbQuestState : 0;
	const bool bCollect = Growth && Quest==1 && Growth->GetProfileView().Herbs<3;
	const AActor* Goal = nullptr;
	const AActor* Smith = nullptr;
	const bool bTurnIn = Growth && (Growth->GetProfileView().HuntKills==URPGEquipmentData::ContractGoal ||
		Growth->GetProfileView().OrdersReady || (Growth->GetProfileView().TrailReady() && !Growth->GetProfileView().bTrailRewarded));
	const auto& UI=URPGUIStyle::Get();
	TArray<ARPGTownNPC*,TInlineAllocator<4>> Villagers;
	for (TActorIterator<ARPGTownNPC> It(GetWorld()); It; ++It)
	{
		Villagers.Add(*It);
		if (bTurnIn && It->Service==ERPGTownRole::Ranger) Goal=*It;
	}
	auto Offset = [&](const AActor* Actor) { return FVector2D(Actor->GetActorLocation()) - Origin; };
	auto Pin = [&](const AActor* Actor,float Size,FLinearColor Ink,int32 Sides)
	{
		const FVector2D Delta=Offset(Actor);
		if (Delta.SizeSquared()>FMath::Square(Range*.92f)) return;
		// Keep nearby enemies visible beside the player arrow at melee distances.
		const FVector2D P=Center+Delta.GetSafeNormal()*FMath::Max(Delta.Size()*Radius/Range,(13.+Size)*Scale);
		Disc(P,(Size+1.5f)*Scale,Dark,Sides);
		Disc(P,Size*Scale,Ink,Sides);
	};
	for (TActorIterator<ARPGQuestActor> It(GetWorld()); It; ++It)
	{
		if (!It->IsAvailable()) continue;
		const bool bGoal = Quest != 2 && (bCollect ? !It->bQuestGiver : It->bQuestGiver);
		if (!bTurnIn && bGoal && (!Goal || Offset(*It).SizeSquared()<Offset(Goal).SizeSquared())) Goal=*It;
		if (!bGoal || !It->bQuestGiver) Pin(*It,It->bQuestGiver ? 5.f : 3.f,It->bQuestGiver ? Gold : FLinearColor(.23f,1.f,.29f),8);
	}
	for (TActorIterator<ARPGEquipmentActor> It(GetWorld()); It; ++It)
	{
		if (It->bBlacksmith) Smith=*It;
		else if (It->IsAvailable()) Pin(*It,4,Cyan,4);
	}
	for (TActorIterator<ARPGBossPortal> It(GetWorld()); It; ++It)
	{
		Pin(*It,7,FLinearColor(.65f,.36f,1.f),4);
		if (!Goal && !bArena && Quest==2) Goal=*It;
	}
	for (TActorIterator<ADungeonPortal> It(GetWorld()); It; ++It)
	{
		const bool Mine=It->IsEmberRoute();
		const FLinearColor Ink=Mine ? FLinearColor(1,.38f,.055f) : Cyan;
		Pin(*It,7,Ink,4);
		if (Offset(*It).Size()>2050 || (Dungeon && !Dungeon->IsComplete() && It->Route==EDungeonRoute::Finish)) continue;
		FVector2D Screen;
		if (!GetOwningPlayerController()->ProjectWorldLocationToScreen(It->GetActorLocation()+FVector(0,0,270),Screen)
			|| Screen.Y<184*Scale || Screen.X<97*Scale || Screen.X>Canvas->ClipX-97*Scale) continue;
		DrawStone(Screen-FVector2D(94,18)*Scale,FVector2D(188,36)*Scale,Scale);
		DrawCaption(It->Label(),Screen,169*Scale,Scale,Ink);
	}
	for (TActorIterator<AEnemyCharacter> It(GetWorld()); It; ++It)
		if (!It->HealthComponent->IsDead())
			Pin(*It,It->IsA<ADuelBoss>() ? 8.f : 4.f,FLinearColor(1.f,.075f,.065f),4);

	const FVector2D Facing = FVector2D(1,0).GetRotated(Player->GetActorRotation().Yaw);
	const FVector2D Side(-Facing.Y,Facing.X);
	auto Arrow = [&](float Size, FLinearColor Ink)
	{
		const FVector2D Tip=Center+Facing*(Size*Scale);
		const FVector2D Tail=Center-Facing*(Size*.75f*Scale);
		const FVector2D Wing=Side*(Size*.67f*Scale);
		Triangle(Shapes,Tip,Tail+Wing,Center-Facing*(Size*.35*Scale),Ink);
		Triangle(Shapes,Tip,Center-Facing*(Size*.35*Scale),Tail-Wing,Ink);
	};
	Arrow(13,Dark);
	Arrow(10,FLinearColor::White);
	FVector2D Target = Center;
	if (Goal)
	{
		const FVector2D D = Offset(Goal);
		Target = Center + D.GetSafeNormal() * FMath::Clamp(D.Size()*Radius/Range,24.*Scale,70.*Scale);
		Disc(Target,9*Scale,Dark);
		Disc(Target,7.5f*Scale,Gold);
	}
	const FVector2D North = Center-FVector2D(0,Radius);
	Disc(North,10*Scale,Dark);
	Canvas->K2_DrawTriangle(nullptr,MoveTemp(Shapes));
	DrawCaption(TEXT("N"),North,18*Scale,Scale,Gold);
	// Keep the closest villager's name legible when several project to the same spot.
	Villagers.Sort([&](const ARPGTownNPC& A,const ARPGTownNPC& B)
	{
		return Offset(&A).SizeSquared()<Offset(&B).SizeSquared();
	});
	TArray<FVector2D,TInlineAllocator<6>> Pins, Labels;
	Pins.Add(North);
	if (Goal) Pins.Add(Target);
	auto ShopPin = [&](FVector2D Delta,const FSlateBrush& Art)
	{
		if (Delta.Size()>Range*.92f) return;
		const auto Direction = Delta.IsNearlyZero() ? FVector2D(1,0) : Delta.GetSafeNormal();
		const auto Base = Direction*FMath::Clamp(Delta.Size()*Radius/Range,23.*Scale,70.*Scale);
		for (double Angle : {0., 22., -22., 45., -45., 65., -65.})
		{
			const auto Point=Center+Base.GetRotated(Angle);
			if (Pins.ContainsByPredicate([&](FVector2D P){return (P-Point).SizeSquared()<FMath::Square(17.*Scale);})) continue;
			Pins.Add(Point);
			DrawArt(Art,Point-FVector2D(8,8)*Scale,FVector2D(16,16)*Scale);
			break;
		}
	};
	if (Smith) ShopPin(Offset(Smith),UI.Blade);
	for (auto* It : Villagers)
	{
		const FVector2D D=Offset(It);
		const FSlateBrush& Icon = It->Service==ERPGTownRole::Merchant ? UI.Coin : (It->Service==ERPGTownRole::Alchemist || It->Service==ERPGTownRole::Apothecary) ? UI.Heart : UI.Map;
		if (It!=Goal) ShopPin(D, Icon);
		FVector2D Screen;
		if (D.Size()>1400 || !GetOwningPlayerController()->ProjectWorldLocationToScreen(It->GetActorLocation()+FVector(0,0,138),Screen)) continue;
		if (Screen.Y<185*Scale && (Screen.X<408*Scale || Screen.X>Canvas->ClipX-618*Scale)) continue;
		FCollisionQueryParams Sight(SCENE_QUERY_STAT(TownLabel),false,Player);
		if (Screen.X<72*Scale || Screen.X>Canvas->ClipX-72*Scale || Screen.Y<18*Scale || Screen.Y>Canvas->ClipY-155*Scale) continue;
		if (Labels.ContainsByPredicate([&](FVector2D Other)
			{ return FMath::Abs(Other.X-Screen.X)<149*Scale && FMath::Abs(Other.Y-Screen.Y)<39*Scale; })) continue;
		Sight.AddIgnoredActor(It);
		if (GetWorld()->LineTraceTestByChannel(Player->GetPawnViewLocation(),It->GetActorLocation()+FVector(0,0,65),ECC_Visibility,Sight)) continue;
		Labels.Add(Screen);
		DrawStone(Screen-FVector2D(72,17)*Scale,FVector2D(144,34)*Scale,Scale);
		DrawArt(Icon,Screen-FVector2D(63,10)*Scale,FVector2D(20,20)*Scale);
		DrawCaption(It->Title(),Screen+FVector2D(11,0)*Scale,99*Scale,Scale,UI.Gold());
	}
	if (Goal)
		DrawCaption(bTurnIn ? TEXT("?") : Quest==0 ? TEXT("!") : Quest==2 ? TEXT("◆") : TEXT("?"),Target,13*Scale,Scale,Dark);
}

void ATPSHUD::DrawAtlas(const ATPSCharacter* Player)
{
	using namespace RPGMap;
	auto* Growth=Player->GetProgression();
	if (!Growth) return;
	const auto& P=Growth->GetProfileView();
	const auto* D=GetWorld()->GetAuthGameMode<ARPGDungeonMode>();
	const bool Arena=GetWorld()->GetAuthGameMode<ARPGBossGameMode>()!=nullptr;
	const int32 Id=ChartId(GetWorld());
	const bool Blue=Id==-2 || Id==2 || Id==4;
	const bool Field=Id<0;
	if (!MapTerrain) MapTerrain=MakeChart(Arena,Id);
	const float S=FMath::Min(Canvas->ClipX/1280.f,Canvas->ClipY/720.f);
	const FVector2D Base((Canvas->ClipX-1280*S)*.5,(Canvas->ClipY-720*S)*.5);
	auto At=[&](double X,double Y){return Base+FVector2D(X,Y)*S;};
	const FLinearColor Gold=URPGUIStyle::Gold(), Ice(.35f,.83f,1), Fire(1,.51f,.22f), Mint(.38f,1,.73f), Grey(.64f,.73f,.8f);
	const FLinearColor Ink(.014f,.023f,.039f,.98f);
	auto Label=[&](FString Name,int X,int Y,int W,float Size,FLinearColor Color)
	{
		DrawCaption(Name,At(X,Y),W*S,Size*S,Color);
	};
	DrawPanel(FVector2D::ZeroVector,FVector2D(Canvas->ClipX,Canvas->ClipY),FLinearColor(.002f,.006f,.013f,.8f));
	DrawStone(At(44,24),FVector2D(1192,672)*S,S);
	DrawPanel(At(68,47),FVector2D(1144,626)*S,Ink);
	DrawArt(URPGUIStyle::Get().Map,At(89,57),FVector2D(43,43)*S);
	const auto* Cave=FSecretCave::Inside(GetWorld());
	const FString Area=Cave ? Cave->Name : D ? D->DungeonName() : Arena ? TEXT("수호자의 폐허") : Blue ? TEXT("별내림 숲") : Field ? TEXT("불씨 협곡") : TEXT("바람숲 일대");
	Label(TEXT("월드맵    /    ")+Area,293,78,324,1.48f,Gold);
	Label(TEXT("북쪽 ↑     ·     M / Esc  닫기"),1060,78,255,1,Grey);
	const FIntPoint Chests=ARPGTreasure::Progress(GetWorld(),P);
	DrawPanel(At(479,59),FVector2D(338,40)*S,FLinearColor(.075f,.062f,.039f));
	Label(FString::Printf(TEXT("이 맵의 숨겨진 보물상자   %d / %d  개봉"),Chests.X,Chests.Y),
		648,79,314,1.09f,Chests.X==Chests.Y ? Mint : Gold);
	auto* PC=Cast<ARPGPlayerController>(GetOwningPlayerController());
	const auto* Mode=GetWorld()->GetAuthGameMode<ARPGWorldGameMode>();
	const int32 Current=Mode ? Mode->CurrentTown() : INDEX_NONE;
	float MouseX=0, MouseY=0;
	const int32 Hovered=PC && PC->GetMousePosition(MouseX,MouseY) ?
		URPGAtlasWidget::TownAt({MouseX,MouseY},{Canvas->ClipX,Canvas->ClipY}) : INDEX_NONE;
	for (int32 I=0;I<3;++I)
	{
		using Card=URPGAtlasWidget;
		const int32 X=Card::CardLeft+I*Card::CardStride;
		const bool Visited=(P.TownsVisited & (1<<I))!=0;
		const bool Available=PC && PC->CanTravelTo(I);
		const auto Color=!Visited ? Grey : I==1 ? Fire : I==2 ? Ice : Gold;
		const float Shade=Available && I==Hovered ? .32f : Available ? .16f : .055f;
		DrawPanel(At(X,Card::CardTop),FVector2D(Card::CardWidth,Card::CardHeight)*S,
			FLinearColor(Color.R*Shade+.014f,Color.G*Shade+.02f,Color.B*Shade+.031f));
		DrawPanel(At(X,Card::CardTop),FVector2D(Card::CardWidth,3)*S,Color);
		const FString Name=I==1 ? TEXT("불씨 협곡   /   화롯골") : I==2 ? TEXT("별내림 숲   /   달샘 마을") : TEXT("바람숲 마을");
		const FString Status=I==Current ? TEXT("현재 지역") : !Visited ? TEXT("미발견") :
			Available ? FString::Printf(TEXT("[%d] 이동"),I+1) : TEXT("방문함");
		Label(Name+TEXT("    ·    ")+Status,X+179,134,335,1.12f,Color);
		Label(I==1 ? TEXT("북쪽 갈림길 → 갱도    동쪽 → 광산") : I==2 ? TEXT("남쪽 갈림길 → 묘실    동쪽 → 성소") :
			TEXT("동쪽 광장   /   주황문 → 협곡   푸른문 → 숲"),X+179,160,330,.91f,Grey);
	}
	// Fixed world bounds, north up. The player and interactables use the same projection.
	const FVector2D Min=Cave ? FVector2D(-1500,-1800) : Arena ? FVector2D(-4050,-2380) : D ? FVector2D(-1510,-3160) : Field ? FVector2D(-2200,-3800) : FVector2D(-3900,-6450);
	const FVector2D Span=Cave ? FVector2D(6300,3600) : Arena ? FVector2D(8100,4760) : D ? FVector2D(11100,6320) : Field ? FVector2D(13300,7600) : FVector2D(22500,12900);
	const FVector2D Size=FVector2D(721,411)*S;
	const FVector2D Corner=At(90,199);
	if (MapTerrain && MapTerrain->GetResource())
		Canvas->K2_DrawTexture(MapTerrain,Corner,Size,UV(Min),UV(Min+Span)-UV(Min),FLinearColor::White,BLEND_Opaque);
	auto Point=[&](const AActor* A){return Corner+(FVector2D(A->GetActorLocation())-Min)/Span*Size;};
	auto Dot=[&](const AActor* A,FLinearColor Color,int R)
	{
		DrawPanel(Point(A)-FVector2D(R+2)*S,FVector2D(2*R+4)*S,Ink);
		DrawPanel(Point(A)-FVector2D(R)*S,FVector2D(2*R)*S,Color);
	};
	auto Pin=[&](const AActor* A,const FString& Text,FLinearColor Color,int DY)
	{
		Dot(A,Color,5);
		auto Pos=Point(A)+FVector2D(0,DY)*S;
		Pos.X=FMath::Clamp(Pos.X,Corner.X+76*S,Corner.X+Size.X-76*S);
		Pos.Y=FMath::Clamp(Pos.Y,Corner.Y+15*S,Corner.Y+Size.Y-15*S);
		DrawPanel(Pos-FVector2D(72,13)*S,FVector2D(144,26)*S,Ink);
		DrawCaption(Text,Pos,132*S,.91f*S,Color);
	};
	for (TActorIterator<AEnemyCharacter> It(GetWorld());It;++It)
		if (!It->HealthComponent->IsDead()) Dot(*It,FLinearColor(1,.1f,.06f),3);
	for (TActorIterator<ADungeonPortal> It(GetWorld());It;++It)
	{
		const auto R=It->Route;
		const bool Back=R==EDungeonRoute::Return || R==EDungeonRoute::Home || R==EDungeonRoute::Finish;
		Pin(*It,It->Label(),Back ? Gold : It->IsEmberRoute() ? Fire : Ice,
			R==EDungeonRoute::Canyon ? -48 : R==EDungeonRoute::Grove ? 48 : R==EDungeonRoute::Home ? 33 : R==EDungeonRoute::Vault ? 28 : -28);
	}
	for (TActorIterator<ARPGBossPortal> It(GetWorld());It;++It) Pin(*It,Arena ? TEXT("바람숲 귀환") : TEXT("폐허의 수호자"),Gold,-26);
	for (TActorIterator<ARPGTownNPC> It(GetWorld());It;++It)
	{
		if (It->Service==ERPGTownRole::Apothecary) Pin(*It,It->Title(),Mint,-25);
		else if (It->Service==ERPGTownRole::Ranger) Pin(*It,TEXT("카일  ·  의뢰"),Gold,91);
		else Dot(*It,Mint,3);
	}
	if (!Id && !Arena)
	{
		Label(TEXT("햇살 초원"),384,347,145,1.1f,FLinearColor::White);
		Label(TEXT("고대 숲 폐허"),638,347,150,1.1f,FLinearColor::White);
	}
	Dot(Player,FLinearColor::White,6);
	DrawPanel(Point(Player)-FVector2D(3)*S,FVector2D(6)*S,Ice);
	if (Field)
	{
		Label(Blue ? TEXT("달샘 마을") : TEXT("화롯골"),210,310,145,1.12f,Gold);
		Label(Blue ? TEXT("별내림 숲   Lv.8~10") : TEXT("불씨 협곡   Lv.5~7"),601,Blue ? 310 : 510,202,1.18f,FLinearColor::White);
	}
	Label(TEXT("흰색  내 위치    /    빨강  적    /    초록  상인    /    관문 근처에서 F로 이동"),450,639,707,.95f,Grey);
	const TCHAR* Hint=Current==INDEX_NONE || !Player->IsInSafeArea() ? TEXT("빠른 이동은 마을 안전 구역에서만 가능") :
		!Growth->CanChangeEquipment() ? TEXT("전투 종료 5초 후 빠른 이동 가능") :
		P.TownsVisited==1 ? TEXT("다른 마을을 방문하면 빠른 이동 개방") : TEXT("빠른 이동  ·  위 마을 클릭 또는 1~3");
	Label(Hint,1010,639,346,.97f,Gold);
	DrawPanel(At(830,199),FVector2D(360,411)*S,FLinearColor(.029f,.041f,.058f));
	Label(TEXT("두 마을의 불빛"),1010,226,312,1.32f,Gold);
	Label(Growth->TrailObjective(),1010,257,324,1,FLinearColor::White);
	for (int32 I=0;I<2;++I)
	{
		const int32 Y=302+I*128;
		Label(FString::Printf(TEXT("%s    ·    필드 %d / 3"),I ? TEXT("별내림 숲") : TEXT("불씨 협곡"),I ? P.GroveKills : P.CanyonKills),1010,Y,316,1.1f,I ? Ice : Fire);
		for (int32 J=0;J<2;++J)
		{
			const int32 K=2*I+J, Bit=1<<K;
			const FString Name=Growth->TripName(ERPGExpedition(K));
			Label(Name+(P.TrailClears&Bit ? TEXT("  ·  완료") : TEXT("")),934,Y+36+34*J,177,.95f,P.TrailClears&Bit ? Mint : Grey);
			Label(P.OrdersReady&Bit ? TEXT("보상 수령 가능") : P.Orders&Bit ? TEXT("토벌 중") : TEXT("의뢰 미수락"),1101,Y+36+34*J,137,.88f,P.OrdersReady&Bit ? Gold : Grey);
		}
	}
	DrawPanel(At(848,531),FVector2D(324,1)*S,FLinearColor(.18f,.2f,.21f));
	int32 Unlocked=0;
	for (const auto& Secret : FSecretCave::All())
	{
		const bool Earned=P.OpenedTreasures.Contains(Secret.Chest);
		Unlocked+=Earned ? 1 : 0;
		Label(Earned ? Secret.Achievement : TEXT("미발견"),Secret.Region==1 ? 925 : 1095,589,157,.88f,Earned ? Mint : Grey);
	}
	Label(FString::Printf(TEXT("비밀동굴 업적    %d / %d"),Unlocked,FSecretCave::All().Num()),1010,557,316,1,Gold);
}
