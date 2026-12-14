#include "TPSHUD.h"
#include "RPGUIStyle.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Enemy/EnemyCharacter.h"
#include "../Enemy/RuinsGuardian.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../World/RPGBossPortal.h"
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
		if (Dungeon)
		{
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
	if (!MapTerrain) MapTerrain = MakeChart(bArena,Dungeon ? (Dungeon->IsSanctum() ? 2 : 1) : 0);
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
	const bool bTurnIn = Growth && Growth->GetProfileView().HuntKills==URPGEquipmentData::ContractGoal;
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
		const bool Mine=It->Route==EDungeonRoute::Mine;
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
			Pin(*It,It->IsA<ARuinsGuardian>() ? 8.f : 4.f,FLinearColor(1.f,.075f,.065f),4);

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
		const FSlateBrush& Icon = It->Service==ERPGTownRole::Merchant ? UI.Coin : It->Service==ERPGTownRole::Alchemist ? UI.Heart : UI.Map;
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
