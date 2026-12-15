// Copyright Epic Games, Inc. All Rights Reserved.

#include "TPSHUD.h"
#include "../Components/DuelComponents.h"
#include "RPGUIStyle.h"
#include "Engine/Texture2D.h"
#include "../World/RPGBossGameMode.h"
#include "../World/RPGDungeon.h"
#include "../Enemy/DungeonSentinel.h"
#include "../Enemy/RuinsGuardian.h"
#include "../World/RPGWorldGameMode.h"
#include "../World/RPGRegion.h"
#include "../World/RPGSecretPassage.h"
#include "../Enemy/EnemyCharacter.h"
#include "EngineUtils.h"
#include "../Components/RPGSkillComponent.h"
#include "../RPG/RPGProgressionComponent.h"
#include "../RPG/RPGPlayerController.h"
#include "../RPG/RPGInteractable.h"
#include "../RPG/RPGSaveSubsystem.h"
#include "../Components/StaminaComponent.h"
#include "Engine/GameInstance.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/UserInterfaceSettings.h"
#include "Engine/Engine.h"
#include "../Character/TPSCharacter.h"
#include "../Components/HealthComponent.h"
#include "../Components/WeaponComponent.h"
#include "../TPSGameMode.h"
#include "../Weapon/WeaponBase.h"

void ATPSHUD::DrawHUD()
{
	Super::DrawHUD();

	const ATPSCharacter* TPSCharacter = Cast<ATPSCharacter>(GetOwningPawn());
	if (!Canvas || !TPSCharacter || !GEngine || Canvas->ClipX<=0 || Canvas->ClipY<=0)
	{
		return;
	}

	// Canvas bypasses UMG's DPI scaling. Share its application scale while keeping the HUD aspect ratio.
	const float UIScale = FMath::Min(Canvas->ClipX/1280.f, Canvas->ClipY/720.f) * GetDefault<UUserInterfaceSettings>()->ApplicationScale;

	const float DamageFlashAlpha = TPSCharacter->GetDamageFlashAlpha();
	if (DamageFlashAlpha > 0.0f)
	{
		FCanvasTileItem DamageOverlay(
			FVector2D::ZeroVector,
			FVector2D(Canvas->ClipX, Canvas->ClipY),
			FLinearColor(1.0f, 0.0f, 0.0f, DamageFlashAlpha));
		DamageOverlay.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(DamageOverlay);
	}

	const auto* PC = Cast<ARPGPlayerController>(GetOwningPlayerController());
	if (PC && PC->IsAtlasOpen()) { DrawAtlas(TPSCharacter); return; }
	if ((PC && PC->HasAnyRPGMenu()) || TPSCharacter->Parry->GetAction()==EDuelAction::Finisher) return;
	for (const auto& Hit : TPSCharacter->GetHitNumbers())
	{
		const float Age = (GetWorld()->GetTimeSeconds() - Hit.Time) / .8f;
		FVector2D Screen;
		if (Age < 0 || Age >= 1 || !PC || !PC->ProjectWorldLocationToScreen(Hit.Position, Screen)) continue;
		Screen.Y -= (17.f + 48.f * Age) * UIScale;
		Screen.X += (Hit.bMelee ? 1.f : -1.f) * (65.f+20.f*Age) * UIScale;
		FLinearColor Ink = Hit.bFinisher ? FLinearColor(1.f,.57f,.08f) : Hit.bMelee ? FLinearColor::White : FLinearColor(.21f,.83f,1.f);
		Ink.A = FMath::Clamp((1.f - Age) * 3.f, 0.f, 1.f);
		DrawCaption(FString::Printf(TEXT("%.0f"), Hit.Amount), Screen, 118*UIScale,
			(1.55f + (Hit.bFinisher ? .65f : 0.f) + .55f * FMath::Max(0.f,1.f-5*Age))*UIScale, Ink);
	}
	if (TPSCharacter->ShowPerfectDodge())
		DrawCaption(TEXT("완벽 회피"), FVector2D(Canvas->ClipX*.5,Canvas->ClipY*.69), 200*UIScale, 1.6f*UIScale, URPGUIStyle::Gold());
	DrawPlayerStatus(TPSCharacter, UIScale);
	DrawWeaponStatus(TPSCharacter, UIScale);
	DrawRemainingEnemies(UIScale);
	const bool bArena = GetWorld()->GetAuthGameMode<ARPGBossGameMode>() != nullptr;
	if (bArena || GetWorld()->GetAuthGameMode<ARPGWorldGameMode>()) DrawMinimap(TPSCharacter, UIScale, bArena);
	DrawSkillBar(TPSCharacter, UIScale);
	if (const UGameInstance* GI = GetWorld()->GetGameInstance())
		if (const URPGSaveSubsystem* Save = GI->GetSubsystem<URPGSaveSubsystem>())
			if (!Save->GetLastError().IsEmpty())
				DrawLabel(Save->GetLastError(),FVector2D(28,210)*UIScale,URPGUIStyle::Get().HudFont.Get(),FLinearColor::Red,UIScale);
	if (PC)
		if (AActor* Target = PC->GetInteractionTarget())
		{
			const FString Message = IRPGInteractable::Execute_GetInteractionText(Target,GetOwningPawn());
			float W=0.f,H=0.f;
			Canvas->StrLen(URPGUIStyle::Get().HudFont.Get(),Message,W,H);
			const float Width = FMath::Clamp(W+68.f,240.f,660.f)*UIScale;
			const FVector2D Center(Canvas->ClipX*.5f,Canvas->ClipY*.72f);
			DrawStone(Center-FVector2D(Width*.5,24*UIScale),FVector2D(Width,48*UIScale),UIScale);
			DrawCaption(Message,Center,Width-34*UIScale,UIScale,URPGUIStyle::Gold());
		}

	const ATPSGameMode* GameMode = GetWorld()->GetAuthGameMode<ATPSGameMode>();
	if (GameMode && GameMode->GetCombatState() == ETPSCombatState::Preparing && GameMode->GetCurrentWave() > 0)
	{
		DrawWaveClear(UIScale, GameMode->GetCurrentWave());
	}
	else if (GameMode && GameMode->GetCombatState() == ETPSCombatState::Victory)
	{
		DrawCombatResult(UIScale, true);
	}
	else if ((GameMode && GameMode->GetCombatState() == ETPSCombatState::Defeat) || TPSCharacter->IsDead())
	{
		DrawCombatResult(UIScale, false);
	}
}

void ATPSHUD::DrawArt(const FSlateBrush& Art, FVector2D Pos, FVector2D Size, FLinearColor Tint, float Fraction)
{
	UTexture2D* Tex = Cast<UTexture2D>(Art.GetResourceObject());
	const float U = FMath::Clamp(Fraction, 0.f, 1.f);
	// Clip UVs and geometry together so the bevel stays the same size as a meter drains.
	if (Tex && U > 0.f) DrawTexture(Tex, Pos.X, Pos.Y, Size.X * U, Size.Y, 0, 0, U, 1, Tint);
}

void ATPSHUD::DrawStone(FVector2D Pos, FVector2D Size, float Scale)
{
	// Nine slices keep the stone corners intact on short prompts and taller panels.
	UTexture2D* Tex = Cast<UTexture2D>(URPGUIStyle::Get().Panel.GetResourceObject());
	if (!Tex) { DrawPanel(Pos, Size, FLinearColor(.015f,.018f,.027f,.95f)); return; }
	const double Edge = FMath::Min(11. * Scale, FMath::Min(Size.X, Size.Y) * .42);
	const double X[] = {0., Edge, Size.X-Edge, Size.X};
	const double Y[] = {0., Edge, Size.Y-Edge, Size.Y};
	const float U[] = {0.f, .045f, .955f, 1.f};
	const float V[] = {0.f, .24f, .76f, 1.f};
	for (int32 R=0; R<3; ++R)
		for (int32 C=0; C<3; ++C)
			DrawTexture(Tex, Pos.X+X[C], Pos.Y+Y[R], X[C+1]-X[C], Y[R+1]-Y[R],
				U[C], V[R], U[C+1]-U[C], V[R+1]-V[R], FLinearColor(.76f,.81f,.92f,.94f));
}

void ATPSHUD::DrawCaption(const FString& Text, FVector2D Center, float Width, float Scale, FLinearColor Color)
{
	if (Text.IsEmpty() || !GEngine) return;
	UFont* Font = URPGUIStyle::Get().HudFont.Get();
	if (!Font) return;
	float W=0.f,H=0.f;
	Canvas->StrLen(Font,Text,W,H);
	const float Fit = FMath::Min(Scale, Width / FMath::Max(W,1.f));
	DrawLabel(Text, Center-FVector2D(W,H)*(.5f*Fit), Font, Color, Fit);
}

void ATPSHUD::DrawMeter(const FSlateBrush& Fill, FVector2D Pos, FVector2D Size, float Percent, FLinearColor Tint)
{
	DrawArt(URPGUIStyle::Get().VitalFrame, Pos, Size);
	const FVector2D Inset(Size.X*.075, Size.Y*.22);
	DrawArt(Fill, Pos+Inset, FVector2D(Size.X*.85, Size.Y*.56), Tint, Percent);
}

void ATPSHUD::DrawPlayerStatus(const ATPSCharacter* Character, float Scale)
{
	const UHealthComponent* Health = Character->GetHealthComponent();
	const UStaminaComponent* Stamina = Character->GetStamina();
	if (!Health || !Stamina || !GEngine) return;
	const URPGUIStyle& UI = URPGUIStyle::Get();
	const FVector2D Origin = FVector2D(20,18)*Scale;
	auto At = [&](double X, double Y) { return Origin+FVector2D(X,Y)*Scale; };
	const URPGProgressionComponent* Growth = Character->GetProgression();
	if (Growth)
	{
		const FRPGProfile& P = Growth->GetProfileView();
		DrawStone(At(0,0),FVector2D(316,52)*Scale,Scale);
		DrawArt(UI.Star,At(12,7),FVector2D(33,37)*Scale);
		DrawCaption(FString::Printf(TEXT("Lv. %d"),P.Level),At(83,25),68*Scale,1.25f*Scale,UI.Gold());
		DrawArt(UI.Coin,At(148,10),FVector2D(31,32)*Scale);
		DrawCaption(FString::Printf(TEXT("%lld 골드"),P.Gold),At(242,25),113*Scale,Scale,UI.Gold());
		const int32 Required = Growth->GetRequiredExperience();
		const float Percent = Required > 0 ? float(P.Experience)/Required : 1.f;
		DrawMeter(UI.ExperienceFill,At(18,125),FVector2D(294,27)*Scale,Percent);
		DrawCaption(Required > 0 ? FString::Printf(TEXT("XP   %d / %d"),P.Experience,Required) : TEXT("최고 레벨"),
			At(165,138),224*Scale,.88f*Scale);
	}

	const URPGSkillComponent* Skills = Character->GetSkills();
	if (Skills && Skills->GetShield() > 0)
	{
		DrawStone(At(16,154),FVector2D(294,36)*Scale,Scale);
		DrawArt(UI.Barrier, At(24,157), FVector2D(30,30)*Scale);
		DrawCaption(FString::Printf(TEXT("얼음 장벽  %.0f     %.1f초"), Skills->GetShield(), Skills->GetShieldRemaining()),
			At(179,172),235*Scale,Scale,FLinearColor(.32f,.86f,1.f));
	}
	const float HP = Health->GetHealthPercent();
	DrawMeter(HP > .3f ? UI.VitalFill : UI.StaminaFill,At(8,51),FVector2D(316,43)*Scale,HP,
		HP > .3f ? FLinearColor::White : FLinearColor(1.9f,.075f,.04f));
	DrawArt(UI.Heart,At(-2,51),FVector2D(45,42)*Scale);
	DrawCaption(FString::Printf(TEXT("체력   %.0f / %.0f"),Health->GetCurrentHealth(),Health->GetMaxHealth()),
		At(166,72),236*Scale,Scale);
	DrawMeter(UI.StaminaFill,At(18,91),FVector2D(294,36)*Scale,
		Stamina->GetCurrent()/FMath::Max(1.f,Stamina->GetMaximum()));
	DrawCaption(FString::Printf(TEXT("스태미나   %.0f / %.0f"),Stamina->GetCurrent(),Stamina->GetMaximum()),
		At(165,109),224*Scale,.95f*Scale);
}

void ATPSHUD::DrawWeaponStatus(const ATPSCharacter* Character, float Scale)
{
	const URPGUIStyle& UI = URPGUIStyle::Get();
	const FVector2D P(Canvas->ClipX-310*Scale,Canvas->ClipY-118*Scale);
	DrawStone(P,FVector2D(290,98)*Scale,Scale);
	const bool Archer = Character->IsArcher();
	const bool Town = Character->IsInSafeArea();
	if (Archer)
	{
		auto Line = [&](float X, float Y, float U, float V)
		{
			DrawLine(P.X+X*Scale,P.Y+Y*Scale,P.X+U*Scale,P.Y+V*Scale,UI.Gold(),2*Scale);
		};
		Line(20,17,36,24); Line(36,24,42,38); Line(42,38,36,52); Line(36,52,20,59);
		Line(20,17,20,59); Line(13,38,50,38); Line(45,33,50,38); Line(45,43,50,38);
		if (!Town && !Character->IsDead() && !Character->DuelLocked())
		{
			const float X=Canvas->ClipX*.5f, Y=Canvas->ClipY*.5f;
			const float Gap=(8.f-4.f*Character->GetChargePercent())*Scale;
			const FLinearColor Color=Character->IsChargingHeavy() ? UI.Gold() : FLinearColor::White;
			for (auto D : {FVector2D(1,0),FVector2D(-1,0),FVector2D(0,1),FVector2D(0,-1)})
			{
				const FVector2D Start=FVector2D(X,Y)+D*Gap, End=Start+D*6*Scale;
				DrawLine(Start.X,Start.Y,End.X,End.Y,FLinearColor(0,0,0,.65f),4*Scale);
				DrawLine(Start.X,Start.Y,End.X,End.Y,Color,2*Scale);
			}
			DrawRect(Color,X-Scale,Y-Scale,2*Scale,2*Scale);
		}
	}
	else DrawArt(UI.Blade,P+FVector2D(13,13)*Scale,FVector2D(39,50)*Scale);
	const FString Status = Town ? (Archer ? TEXT("궁수  ·  스패로우") : TEXT("검사  ·  오로라"))
		: Archer ? (Character->IsChargingHeavy() ? TEXT("강사격 충전 중") : Character->IsHeavyAttacking() ? TEXT("강사격") : TEXT("좌클릭  연속 사격"))
		: Character->IsChargingHeavy() ? TEXT("강공격 충전 중")
		: Character->IsHeavyAttacking() ? TEXT("강공격")
		: Character->GetComboStep()>0 ? FString::Printf(TEXT("연속 공격  %d / 3"),Character->GetComboStep())
		: TEXT("좌클릭  연속 공격");
	DrawCaption(Status,P+FVector2D(167,25)*Scale,207*Scale,Scale,UI.Gold());
	if (Character->IsChargingHeavy())
		DrawMeter(UI.StaminaFill,P+FVector2D(50,37)*Scale,FVector2D(232,27)*Scale,Character->GetChargePercent());
	else
		DrawCaption(Town ? TEXT("[Esc]  캐릭터 선택")
			: Archer ? TEXT("우클릭 길게  강사격") : TEXT("우클릭 길게  강공격"),P+FVector2D(167,50)*Scale,207*Scale,.94f*Scale);
	DrawCaption(TEXT("Space  회피     Shift  질주"),P+FVector2D(145,74)*Scale,251*Scale,.93f*Scale);
}

void ATPSHUD::DrawRemainingEnemies(float Scale)
{
	if (!GEngine || !GetWorld())
	{
		return;
	}
	const auto* WorldMode=GetWorld()->GetAuthGameMode<ARPGWorldGameMode>();
	const auto* BossMode=Cast<ARPGBossGameMode>(WorldMode);
	const auto* DungeonMode=Cast<ARPGDungeonMode>(WorldMode);
	if (const ADuelBoss* Boss=WorldMode && (BossMode || (DungeonMode && DungeonMode->InCombat())) ? WorldMode->GetDuelBoss() : nullptr)
	{
		const URPGUIStyle& UI = URPGUIStyle::Get();
		const FVector2D Pos((Canvas->ClipX-514.f*Scale)*.5f,12.f*Scale);
		auto At = [&](double X, double Y) { return Pos+FVector2D(X,Y)*Scale; };
		const auto* Hero=Cast<ATPSCharacter>(GetOwningPawn());
		const bool Active=Boss->Fighting(Hero);
		const FLinearColor Frost(.22f,.83f,1.f);
		DrawStone(Pos,FVector2D(514,Active ? 126 : 100)*Scale,Scale);
		DrawCaption(Boss->DisplayTitle(),
			At(257,20),450*Scale,1.16f*Scale,UI.Gold());
		DrawMeter(UI.StaminaFill,At(1,30),FVector2D(512,36)*Scale,Boss->HealthComponent->GetHealthPercent(),
			Boss->IsEnraged() ? FLinearColor(2.f,.045f,.08f) : FLinearColor(1.6f,.12f,.09f));
		DrawCaption(FString::Printf(TEXT("%.0f / %.0f"),Boss->HealthComponent->GetCurrentHealth(),Boss->HealthComponent->GetMaxHealth()),
			At(257,48),350*Scale,.94f*Scale);
		FString Message=Boss->GetPatternText();
		FLinearColor Hint=FLinearColor::White;
		if (Active)
		{
			const auto* Gauge=Boss->Stagger.Get();
			const float Fraction=Gauge->IsBroken() ? Gauge->GetRemaining()/Gauge->Duration : Gauge->GetFraction();
			DrawPanel(At(36,71),FVector2D(294,7)*Scale,FLinearColor(.085f,.105f,.15f));
			if (Fraction>0) DrawPanel(At(36,71),FVector2D(294*Fraction,7)*Scale,Gauge->IsBroken() ? UI.Gold() : Frost);
			const FString Label=Gauge->GetImmunity()>0 ? FString::Printf(TEXT("면역 %.1f초"),Gauge->GetImmunity()) :
				Gauge->IsBroken() ? TEXT("자세 붕괴") : FString::Printf(TEXT("무력화 %.0f%%"),100*Fraction);
			DrawCaption(Label,At(407,74),138*Scale,.93f*Scale,Frost);
			if (Boss->CanParry()) { Message+=TEXT("  ·  [E] 패링"); Hint=Frost; }
			else if (Boss->GetPhase()==EGuardianPhase::Windup || Boss->GetPhase()==EGuardianPhase::Leap)
			{
				Message+=TEXT("  ·  [Space] 회피");
				Hint=FLinearColor(1.f,.33f,.23f);
			}
			FString Prompt;
			if (Hero->Finisher->CanStart(Boss)) Prompt=TEXT("좌클릭  ·  특수 일격");
			else if (Boss->GetPhase()==EGuardianPhase::Staggered && !Hero->DuelLocked()) Prompt=TEXT("가까이 접근해 특수 일격");
			else if (Hero->Parry->CanCounter() && !Gauge->IsBroken()) Prompt=TEXT("패링 성공  ·  좌클릭 반격");
			if (!Prompt.IsEmpty())
			{
				const FVector2D Center(Canvas->ClipX*.5,Canvas->ClipY*.66);
				DrawStone(Center-FVector2D(150,22)*Scale,FVector2D(300,44)*Scale,Scale);
				DrawCaption(Prompt,Center,272*Scale,1.22f*Scale,UI.Gold());
			}
		}
		DrawCaption(Message,At(257,Active ? 100 : 76),468*Scale,Scale,Hint);
		const float Progress = Boss->GetWarningProgress();
		if (Progress > 0.f)
		{
			DrawPanel(At(38,114),FVector2D(438,4)*Scale,FLinearColor(.14f,.07f,.03f));
			DrawPanel(At(38,114),FVector2D(438*Progress,4)*Scale,
				Boss->IsAimLocked() ? FLinearColor(1.f,.22f,.06f) : FLinearColor(1.f,.64f,.09f));
		}
		if (BossMode && BossMode->HasWon())
			DrawCaption(BossMode->GetBoss()->GrantedFirstReward() ? TEXT("최초 처치 보상 획득   ·   경험치 500   골드 200") : TEXT("재도전 완료   ·   최초 보상은 이미 수령했습니다"),
				At(257,120),505*Scale,Scale,UI.Gold());
		return;
	}
	if (const auto* Dungeon=GetWorld()->GetAuthGameMode<ARPGDungeonMode>())
	{
		const bool Stars=Dungeon->IsSanctum();
		const bool Done=Dungeon->IsComplete();
		const FLinearColor Tint=Stars ? FLinearColor(.36f,.8f,1) : FLinearColor(1,.53f,.18f);
		const FVector2D Corner(Canvas->ClipX-550*Scale,18*Scale);
		DrawStone(Corner,FVector2D(355,148)*Scale,Scale);
		auto Line=[&](double Y,const FString& Text,FLinearColor Ink)
		{
			DrawCaption(Text,Corner+FVector2D(178,Y)*Scale,323*Scale,Scale,Ink);
		};
		Line(24,FString::Printf(TEXT("%s    ·    %d / %d    ·    Lv.%d"),*Dungeon->DungeonName(),
			FMath::Min(Dungeon->RoomCount(),Dungeon->RoomIndex()+1),Dungeon->RoomCount(),Dungeon->Level()),Tint);
		Line(57,Done ? TEXT("탐험 완료  ·  동쪽 귀환석 [F]") : Dungeon->InCombat()
			? FString::Printf(TEXT("남은 적 %d    ·    전멸 시 다음 문 개방"),Dungeon->Remaining()) : TEXT("동쪽으로 이동해 전투 시작"),FLinearColor::White);
		const auto* Hero=Cast<ATPSCharacter>(GetOwningPawn());
		if (Hero && Hero->GetProgression())
		{
			const auto& Bag=Hero->GetProgression()->GetProfileView();
			Line(90,FString::Printf(TEXT("%s %d    ·    강화석 %d"),Stars ? TEXT("별빛 결정") : TEXT("잿불 결정"),
				Stars ? Bag.StarCrystals : Bag.Embers,Bag.Materials[1]),Tint);
		}
		Line(121,Stars ? TEXT("+7~9 확정 강화    ·    +10 두 결정 필요") : TEXT("+4~6 확정 강화    ·    +10 두 결정 필요"),URPGUIStyle::Gold());
		int32 Warnings=0;
		for (TActorIterator<ADungeonSentinel> It(GetWorld());It;++It)
		{
			if (It->HealthComponent->IsDead()) continue;
			if (It->IsCasting())
			{
				const FVector2D Center(Canvas->ClipX*.5-90*Scale,(50.+Warnings++*47.)*Scale);
				DrawStone(Center-FVector2D(142,22)*Scale,FVector2D(284,44)*Scale,Scale);
				DrawCaption(It->Warning(),Center,248*Scale,Scale,FLinearColor(1,.56f,.21f));
			}
			FVector2D Screen;
			if (!GetOwningPlayerController()->ProjectWorldLocationToScreen(It->GetActorLocation()+FVector(0,0,It->IsElite()?211:170),Screen)) continue;
			if (Screen.Y<175*Scale && (Screen.X<362*Scale || Screen.X>Canvas->ClipX-635*Scale)) continue;
			DrawCaption(FString::Printf(TEXT("Lv.%d  %s"),It->EnemyLevel,*It->Title()),Screen-FVector2D(0,13)*Scale,174*Scale,Scale,Tint);
			DrawPanel(Screen-FVector2D(75,0)*Scale,FVector2D(150,6)*Scale,FLinearColor(.02f,.02f,.04f));
			DrawPanel(Screen-FVector2D(75,0)*Scale,FVector2D(150*It->HealthComponent->GetHealthPercent(),6)*Scale,FLinearColor(.94f,.13f,.08f));
		}
		return;
	}
	if (WorldMode)
	{
		const ARPGRegion* Region = GetOwningPawn() ? WorldMode->GetRegionAt(GetOwningPawn()->GetActorLocation()) : nullptr;
		if (!Region) return;
		const URPGUIStyle& UI = URPGUIStyle::Get();
		const FVector2D Position(Canvas->ClipX-550*Scale,18*Scale);
		auto At = [&](double X, double Y) { return Position+FVector2D(X,Y)*Scale; };
		DrawStone(Position,FVector2D(360,162)*Scale,Scale);
		DrawArt(UI.Map,At(14,12),FVector2D(50,48)*Scale);
		DrawCaption(Region->RegionName.ToString(),At(209,25),266*Scale,1.14f*Scale,Region->RegionColor);
		if (const auto* Cave=FSecretCave::Inside(GetWorld()))
		{
			const auto* Hero=Cast<ATPSCharacter>(GetOwningPawn());
			const auto* P=Hero ? Hero->GetProgression() : nullptr;
			const bool Earned=P && P->GetProfileView().OpenedTreasures.Contains(Cave->Chest);
			DrawCaption(TEXT("비밀동굴   ·   서쪽 귀환석 [F]"),At(209,51),266*Scale,.95f*Scale);
			DrawArt(UI.Divider,At(68,64),FVector2D(224,30)*Scale);
			DrawCaption(Earned ? TEXT("업적 달성") : TEXT("숨겨진 상자를 찾아보세요"),At(180,105),324*Scale,Scale,UI.Gold());
			DrawCaption(Earned ? Cave->Achievement : TEXT("업적 상자   0 / 1"),At(180,133),321*Scale,Scale);
			const float Age=Earned ? float(GetWorld()->GetTimeSeconds()-P->LastAchievementTime()) : 5.f;
			if (Age>=0 && Age<4)
			{
				const float Ease=FMath::SmoothStep(0.f,.32f,Age)*FMath::SmoothStep(0.f,.32f,4.f-Age);
				const FVector2D Origin(Canvas->ClipX*.5-275*Scale,(-99+130*Ease)*Scale);
				DrawStone(Origin,FVector2D(378,91)*Scale,Scale);
				DrawArt(UI.Star,Origin+FVector2D(23,18)*Scale,FVector2D(54,54)*Scale);
				DrawCaption(TEXT("비밀동굴  ·  업적 달성"),Origin+FVector2D(217,29)*Scale,251*Scale,.92f*Scale,UI.Gold());
				DrawCaption(Cave->Achievement,Origin+FVector2D(217,60)*Scale,258*Scale,1.32f*Scale);
			}
			return;
		}
		const bool Canyon=GetWorld()->GetMapName().EndsWith(TEXT("RPG_EmberCanyon"));
		const bool Grove=GetWorld()->GetMapName().EndsWith(TEXT("RPG_StarGrove"));
		DrawCaption(Region->bSafeZone ? (Canyon ? TEXT("안전 구역   ·   동쪽 → 불씨 협곡") : Grove ? TEXT("안전 구역   ·   동쪽 → 별내림 숲") : TEXT("안전 구역   ·   동쪽 길 → 햇살 초원"))
			: FString::Printf(TEXT("사냥터   Lv. %d – %d   ·   서쪽 길 → 마을"),Region->MinLevel,Region->MaxLevel),
			At(209,50),268*Scale,.91f*Scale);
		DrawArt(UI.Divider,At(68,64),FVector2D(224,30)*Scale);
		if (const ATPSCharacter* Player = Cast<ATPSCharacter>(GetOwningPawn()))
		{
			if (const URPGProgressionComponent* Growth = Player->GetProgression())
			{
				const FRPGProfile& Quest = Growth->GetProfileView();
				const FString Title = Quest.HerbQuestState == 2 ? TEXT("미라의 약초 심부름   ·   완료") : TEXT("미라의 약초 심부름");
				const FString Objective = Quest.HerbQuestState == 0 ? TEXT("마을 광장의 미라와 대화하세요  [F]")
					: Quest.HerbQuestState == 2 ? TEXT("보상 수령   ·   경험치 150 / 골드 50")
					: Quest.Herbs >= 3 ? TEXT("미라에게 돌아가 약초를 전달하세요")
					: FString::Printf(TEXT("햇살 초원에서 약초 채집   %d / 3"),Quest.Herbs);
				const bool Trail=Canyon || Grove || (Quest.bTrailAccepted && !Quest.bTrailRewarded) || Quest.HerbQuestState==2;
				DrawCaption(Trail ? TEXT("두 마을의 불빛   ·   [M] 월드맵") : Title+TEXT("   [M] 지도"),At(180,108),322*Scale,Scale,UI.Gold());
				DrawCaption(Trail ? Growth->TrailObjective() : Objective,At(180,135),322*Scale,.96f*Scale);
				if (Quest.Orders)
				{
					const int32 Y=Quest.HuntKills>=0 ? 207 : 163;
					DrawStone(At(0,Y),FVector2D(360,43)*Scale,Scale);
					DrawCaption(Quest.OrdersReady ? TEXT("토벌 완료   ·   카일에게 보상 수령") : TEXT("토벌 의뢰 진행 중   ·   M으로 확인"),At(180,Y+21),326*Scale,Scale,UI.Gold());
				}
				if (Quest.HuntKills>=0)
				{
					DrawStone(At(0,163),FVector2D(360,43)*Scale,Scale);
					const FString Hunt = Quest.HuntKills == URPGEquipmentData::ContractGoal
						? TEXT("의뢰 완료   ·   정찰대장 카일에게 복귀")
						: FString::Printf(TEXT("희귀 %s 의뢰   ·   필드 적 처치   %d / %d"),
							*URPGEquipmentData::SlotName(Quest.HuntSlot),Quest.HuntKills,URPGEquipmentData::ContractGoal);
					DrawCaption(Hunt,At(180,184),326*Scale,Scale,URPGEquipmentData::GradeColor(ERPGGrade::Rare));
				}
			}
		}
		for (TActorIterator<AEnemyCharacter> It(GetWorld()); It; ++It)
		{
			if (!It->FieldRegion || It->HealthComponent->IsDead() || FVector::DistSquared(It->GetActorLocation(), GetOwningPawn()->GetActorLocation()) > FMath::Square(2200.f)) continue;
			FVector2D Screen;
			if (!GetOwningPlayerController()->ProjectWorldLocationToScreen(It->GetActorLocation() + FVector(0,0,140), Screen)) continue;
			const bool Ranged=It->IsA<ARangedEnemyCharacter>();
			const TCHAR* Name=Canyon ? (Ranged ? TEXT("잿불 추적자") : TEXT("석탄 약탈자")) :
				Grove ? (Ranged ? TEXT("달빛 감시자") : TEXT("별숲 망령")) : TEXT("");
			DrawCaption(FString::Printf(TEXT("Lv.%d  %s"),It->EnemyLevel,It->IsReturningHome() ? TEXT("복귀 중") : Name),
				Screen-FVector2D(0,14)*Scale,154*Scale,Scale);
			DrawPanel(Screen - FVector2D(40,0) * Scale, FVector2D(80,5) * Scale, FLinearColor(0.08f,0.08f,0.08f));
			DrawPanel(Screen - FVector2D(40,0) * Scale, FVector2D(80 * It->HealthComponent->GetHealthPercent(),5) * Scale, FLinearColor(0.85f,0.2f,0.12f));
		}
		return;
	}

	const ATPSGameMode* GameMode = GetWorld()->GetAuthGameMode<ATPSGameMode>();
	const int32 RemainingEnemies = GameMode ? GameMode->GetRemainingEnemyCount() : 0;
	const int32 CurrentWave = GameMode ? GameMode->GetCurrentWave() : 0;
	const int32 MaxWave = GameMode ? GameMode->GetMaxWave() : 0;
	const FString WaveLabel = GameMode && GameMode->IsTutorialWave()
		? FString::Printf(TEXT("TUTORIAL  WAVE %d/%d"), CurrentWave, MaxWave)
		: FString::Printf(TEXT("WAVE %d/%d  ENEMIES ALIVE"), CurrentWave, MaxWave);

	const FVector2D Size(240.0f, 72.0f);
	const FVector2D Position(Canvas->ClipX - Size.X * Scale - 42.0f * Scale, 38.0f * Scale);
	DrawPanel(Position, Size * Scale, FLinearColor(0.015f, 0.02f, 0.025f, 0.8f));
	DrawLabel(
		WaveLabel,
		Position + FVector2D(16.0f, 10.0f) * Scale,
		URPGUIStyle::Get().HudFont.Get(),
		AccentColor,
		Scale * .8f);
	DrawLabel(
		FString::Printf(TEXT("%d"), RemainingEnemies),
		Position + FVector2D(16.0f, 27.0f) * Scale,
		URPGUIStyle::Get().HudFont.Get(),
		FLinearColor::White,
		Scale);
}

void ATPSHUD::DrawWaveClear(float Scale, int32 ClearedWave)
{
	if (!GEngine)
	{
		return;
	}

	const FString WaveClearText = FString::Printf(TEXT("WAVE %d CLEAR"), ClearedWave);
	float TextWidth = 0.0f;
	float TextHeight = 0.0f;
	Canvas->StrLen(URPGUIStyle::Get().HudFont.Get(), WaveClearText, TextWidth, TextHeight);

	DrawLabel(
		WaveClearText,
		FVector2D(
			(Canvas->ClipX - TextWidth * Scale * 1.25f) * 0.5f,
			Canvas->ClipY * 0.3f),
		URPGUIStyle::Get().HudFont.Get(),
		AccentColor,
		Scale * 1.25f);
}

void ATPSHUD::DrawCombatResult(float Scale, bool bVictory)
{
	if (!GEngine)
	{
		return;
	}

	const FLinearColor ResultColor = bVictory
		? FLinearColor(0.12f, 0.9f, 0.42f, 1.0f)
		: FLinearColor(0.95f, 0.08f, 0.04f, 1.0f);
	FCanvasTileItem Overlay(
		FVector2D::ZeroVector,
		FVector2D(Canvas->ClipX, Canvas->ClipY),
		bVictory
			? FLinearColor(0.0f, 0.12f, 0.04f, 0.52f)
			: FLinearColor(0.12f, 0.0f, 0.0f, 0.52f));
	Overlay.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Overlay);

	const FString ResultText = bVictory ? TEXT("AREA CLEAR") : TEXT("YOU DIED");
	float TextWidth = 0.0f;
	float TextHeight = 0.0f;
	Canvas->StrLen(URPGUIStyle::Get().HudFont.Get(), ResultText, TextWidth, TextHeight);

	DrawLabel(
		ResultText,
		FVector2D(
			(Canvas->ClipX - TextWidth * Scale * 1.6f) * 0.5f,
			Canvas->ClipY * 0.38f),
		URPGUIStyle::Get().HudFont.Get(),
		ResultColor,
		Scale * 1.6f);

	const FString RestartText = GetWorld()->GetAuthGameMode<ARPGBossGameMode>() ? TEXT("ENTER / 보스 입구에서 재도전") : GetWorld()->GetAuthGameMode<ARPGDungeonMode>() ? TEXT("ENTER / 현재 구역에서 재도전") : GetWorld()->GetAuthGameMode<ARPGWorldGameMode>() ? TEXT("ENTER / 마을에서 부활") : TEXT("PRESS ENTER TO RESTART");
	Canvas->StrLen(URPGUIStyle::Get().HudFont.Get(), RestartText, TextWidth, TextHeight);
	DrawLabel(
		RestartText,
		FVector2D(
			(Canvas->ClipX - TextWidth * Scale) * 0.5f,
			Canvas->ClipY * 0.52f),
		URPGUIStyle::Get().HudFont.Get(),
		FLinearColor::White,
		Scale);
}

void ATPSHUD::DrawPanel(const FVector2D& Position, const FVector2D& Size, const FLinearColor& Color)
{
	FCanvasTileItem Panel(Position, Size, Color);
	Panel.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Panel);
}

void ATPSHUD::DrawLabel(
	const FString& Text,
	const FVector2D& Position,
	UFont* Font,
	const FLinearColor& Color,
	float Scale)
{
	if (!Font)
	{
		return;
	}

	FCanvasTextItem TextItem(Position, FText::FromString(Text), Font, Color);
	TextItem.Scale = FVector2D(Scale);
	TextItem.EnableShadow(FLinearColor::Black);
	Canvas->DrawItem(TextItem);
}

void ATPSHUD::DrawSkillBar(const ATPSCharacter* Character, float Scale)
{
	if (!GEngine || !Character->GetSkills()) return;
	const URPGUIStyle& UI = URPGUIStyle::Get();
	const URPGSkillComponent* Skills = Character->GetSkills();
	const URPGProgressionComponent* Growth = Character->GetProgression();
	const FVector2D Origin(Canvas->ClipX*.5-170*Scale,Canvas->ClipY-128*Scale);
	DrawStone(Origin+FVector2D(-4,77)*Scale,FVector2D(348,34)*Scale,Scale);
	for (int32 Slot=0; Slot<4; ++Slot)
	{
		const FVector2D P = Origin+FVector2D(Slot*86,0)*Scale;
		const ERPGSkill Skill = RPGSkills::ForSlot(Character->IsArcher(), Slot);
		const FRPGSkillDefinition* Def = Skills->GetSkillData()->Find(Skill);
		const int32 Rank = Growth ? Growth->GetSkillRank(Skill) : 0;
		const float Remaining = Skills->GetCooldownRemaining(Skill);
		const FVector2D Inner = P+FVector2D(8,8)*Scale;
		const FVector2D Size = FVector2D(66,66)*Scale;
		DrawArt(UI.Slot,Inner,Size);
		if (Def)
		{
			const FLinearColor Tint = Rank > 0 ? FLinearColor::White : FLinearColor(.22f,.24f,.32f);
			DrawArt(UI.SkillIcon(Slot, Character->IsArcher()),Inner,Size,Tint);
			if (Rank > 0 && Remaining > 0.f)
			{
				const float Cooldown = FMath::Clamp(Remaining/FMath::Max(.01f,Def->GetCooldown(Rank)),0.f,1.f);
				DrawPanel(Inner,FVector2D(Size.X,Size.Y*Cooldown),FLinearColor(.005f,.008f,.025f,.83f));
				DrawCaption(FString::Printf(TEXT("%.1f"),Remaining),P+FVector2D(41,43)*Scale,60*Scale,1.24f*Scale);
			}
			else if (Rank == 0)
				DrawArt(UI.Key,P+FVector2D(30,23)*Scale,FVector2D(22,35)*Scale);
		}
		DrawArt(UI.SlotFrame,P,FVector2D(82,83)*Scale,Def ? FLinearColor::White : FLinearColor(.57f,.59f,.64f));
		DrawArt(UI.SmallButton,P+FVector2D(0,-1)*Scale,FVector2D(29,25)*Scale);
		DrawCaption(FString::FromInt(Slot+1),P+FVector2D(14,11)*Scale,20*Scale,.9f*Scale,UI.Gold());
		const FString Label = !Def ? TEXT("빈 슬롯") : Rank == 0 ? Def->Name.ToString()
			: FString::Printf(TEXT("%s %d"),*Def->Name.ToString(),Rank);
		DrawCaption(Label,P+FVector2D(41,94)*Scale,79*Scale,.95f*Scale,Def ? FLinearColor::White : FLinearColor(.68f,.69f,.74f));
	}

	const FVector2D Left(20*Scale,Canvas->ClipY-90*Scale);
	DrawStone(Left,FVector2D(314,70)*Scale,Scale);
	const FSlateBrush* Icons[] = {&UI.Armor,&UI.Bag,&UI.Star,&UI.SkillIcon(0, Character->IsArcher())};
	const TCHAR* Hints[] = {TEXT("P 장비"),TEXT("I 가방"),TEXT("C 스탯"),TEXT("K 스킬")};
	for (int32 I=0; I<4; ++I)
	{
		const FVector2D P = Left+FVector2D(47+I*73,0)*Scale;
		DrawArt(*Icons[I],P+FVector2D(-13,9)*Scale,FVector2D(26,28)*Scale);
		DrawCaption(Hints[I],P+FVector2D(0,49)*Scale,68*Scale,.95f*Scale);
	}
	if (Growth)
	{
		const FRPGProfile& Profile = Growth->GetProfileView();
		if (Profile.StatPoints || Profile.SkillPoints)
		{
			DrawStone(Left-FVector2D(0,39)*Scale,FVector2D(314,38)*Scale,Scale);
			DrawCaption(FString::Printf(TEXT("스탯 포인트 %d     스킬 포인트 %d"),Profile.StatPoints,Profile.SkillPoints),
				Left+FVector2D(157,-20)*Scale,285*Scale,.97f*Scale,UI.Gold());
		}
		const FVector2D Potion(Canvas->ClipX*.5+180*Scale,Canvas->ClipY-86*Scale);
		DrawStone(Potion,FVector2D(94,66)*Scale,Scale);
		DrawArt(UI.Heart,Potion+FVector2D(11,10)*Scale,FVector2D(28,26)*Scale,Profile.Potions ? FLinearColor::White : FLinearColor(.42f,.42f,.42f));
		DrawCaption(FString::Printf(TEXT("×%d"),Profile.Potions),Potion+FVector2D(62,23)*Scale,40*Scale,Scale);
		const float Cooldown = Growth->PotionCooldown();
		DrawCaption(Cooldown>0 ? FString::Printf(TEXT("%.1f초"),Cooldown) : TEXT("Q  물약"),
			Potion+FVector2D(47,47)*Scale,76*Scale,Scale,UI.Gold());
		const FString Notice=Growth->GetEquipmentNotice();
		if (!Notice.IsEmpty())
		{
			const FVector2D At(20*Scale,260*Scale);
			DrawStone(At,FVector2D(352,42)*Scale,Scale);
			DrawCaption(Notice,At+FVector2D(176,21)*Scale,330*Scale,Scale,
				Growth->GetNoticeGrade()==ERPGGrade::Common ? UI.Gold() : URPGEquipmentData::GradeColor(Growth->GetNoticeGrade()));
		}
	}
	if (Skills->GetNoticeRemaining()>0)
		DrawLabel(Skills->GetLastNotice(),FVector2D(28,233)*Scale,URPGUIStyle::Get().HudFont.Get(),FLinearColor(.5f,.85f,1.f),Scale);
}
