// Copyright Epic Games, Inc. All Rights Reserved.

#include "TPSHUD.h"
#include "../World/RPGBossGameMode.h"
#include "../Enemy/RuinsGuardian.h"
#include "../World/RPGWorldGameMode.h"
#include "../World/RPGRegion.h"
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
	if (!Canvas || !TPSCharacter)
	{
		return;
	}

	const float UIScale = FMath::Clamp(Canvas->ClipY / 1080.0f, 0.7f, 1.5f);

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

	DrawPlayerStatus(TPSCharacter, UIScale);
	DrawWeaponStatus(TPSCharacter, UIScale);
	DrawRemainingEnemies(UIScale);
	DrawSkillBar(TPSCharacter, UIScale);
 if (GEngine)
 {
  const FVector2D Origin(28.f * UIScale, 32.f * UIScale);
  DrawPanel(Origin, FVector2D(330, 160) * UIScale, FLinearColor(0.015f, 0.02f, 0.025f, 0.85f));
  if (const URPGProgressionComponent* Progression = TPSCharacter->GetProgression())
  {
   const FRPGProfile P = Progression->GetProfile();
   if (GetWorld()->GetAuthGameMode<ARPGWorldGameMode>() && !GetWorld()->GetAuthGameMode<ARPGBossGameMode>())
   {
   const FVector2D QuestOrigin(Canvas->ClipX - 390.f * UIScale, 32.f * UIScale);
   DrawPanel(QuestOrigin,FVector2D(365,105)*UIScale,FLinearColor(0.015f,0.025f,0.02f,0.85f));
   const FString QuestTitle = P.HerbQuestState == 2 ? TEXT("약초 심부름 완료") : TEXT("퀘스트: 미라의 약초 심부름");
   DrawLabel(QuestTitle,QuestOrigin+FVector2D(12,10)*UIScale,GEngine->GetMediumFont(),AccentColor,UIScale);
   const FString Objective = P.HerbQuestState == 0 ? TEXT("마을 광장의 미라와 대화하세요 [F]")
    : P.HerbQuestState == 2 ? TEXT("보상 수령: 경험치 150 / 골드 50")
    : P.Herbs >= 3 ? TEXT("미라에게 돌아가 약초를 전달하세요 [F]")
    : FString::Printf(TEXT("햇살 초원에서 약초 채집: %d / 3"),P.Herbs);
   DrawLabel(Objective,QuestOrigin+FVector2D(12,44)*UIScale,GEngine->GetSmallFont(),FLinearColor::White,UIScale);
   DrawLabel(FString::Printf(TEXT("보유 약초: %d"),P.Herbs),QuestOrigin+FVector2D(12,74)*UIScale,GEngine->GetSmallFont(),FLinearColor::Green,UIScale);
   }
   const int32 Required = Progression->GetRequiredExperience();
   DrawLabel(FString::Printf(TEXT("LEVEL %d    GOLD %lld"), P.Level, P.Gold), Origin + FVector2D(12, 8) * UIScale, GEngine->GetMediumFont(), AccentColor, UIScale);
   DrawLabel(Required > 0 ? FString::Printf(TEXT("XP %d / %d"), P.Experience, Required) : TEXT("MAX LEVEL"), Origin + FVector2D(12, 40) * UIScale, GEngine->GetSmallFont(), FLinearColor::White, UIScale);
   DrawPanel(Origin + FVector2D(12, 64) * UIScale, FVector2D(306, 7) * UIScale, FLinearColor(0.1f, 0.1f, 0.15f));
   const float Percent = Required > 0 ? float(P.Experience) / Required : 1.f;
   DrawPanel(Origin + FVector2D(12, 64) * UIScale, FVector2D(306 * Percent, 7) * UIScale, AccentColor);
   DrawLabel(FString::Printf(TEXT("POINTS %d   SKILL POINTS %d   [C]"), P.StatPoints, P.SkillPoints), Origin + FVector2D(12, 80) * UIScale, GEngine->GetSmallFont(), FLinearColor::White, UIScale);
  }
  const UStaminaComponent* Stamina = TPSCharacter->GetStamina();
  DrawLabel(FString::Printf(TEXT("STAMINA %.0f / %.0f"), Stamina->GetCurrent(), Stamina->GetMaximum()), Origin + FVector2D(12, 106) * UIScale, GEngine->GetSmallFont(), FLinearColor::Green, UIScale);
  DrawPanel(Origin + FVector2D(12, 137) * UIScale, FVector2D(306, 7) * UIScale, FLinearColor(0.1f, 0.15f, 0.1f));
  DrawPanel(Origin + FVector2D(12, 137) * UIScale, FVector2D(306 * Stamina->GetCurrent() / Stamina->GetMaximum(), 7) * UIScale, FLinearColor(0.2f, 0.8f, 0.4f));
  if (const UGameInstance* GI = GetWorld()->GetGameInstance())
   if (const URPGSaveSubsystem* Save = GI->GetSubsystem<URPGSaveSubsystem>())
    if (!Save->GetLastError().IsEmpty()) DrawLabel(Save->GetLastError(), FVector2D(28, 210) * UIScale, GEngine->GetSmallFont(), FLinearColor::Red, UIScale);
 }
	if (const auto* PC = Cast<ARPGPlayerController>(GetOwningPlayerController()))
		if (AActor* Target = PC->GetInteractionTarget())
		{
			const FVector2D PromptOrigin(Canvas->ClipX*0.5f-300.f*UIScale,Canvas->ClipY*0.50f);
			DrawPanel(PromptOrigin,FVector2D(600,42)*UIScale,FLinearColor(0.01f,0.02f,0.01f,0.85f));
			DrawLabel(IRPGInteractable::Execute_GetInteractionText(Target,GetOwningPawn()),PromptOrigin+FVector2D(12,10)*UIScale,GEngine->GetMediumFont(),FLinearColor::White,UIScale);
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

void ATPSHUD::DrawPlayerStatus(const ATPSCharacter* Character, float Scale)
{
	const UHealthComponent* Health = Character->GetHealthComponent();
	if (!Health || !GEngine)
	{
		return;
	}

	const float Width = 430.0f * Scale;
	const float Height = 58.0f * Scale;
	const FVector2D Position((Canvas->ClipX - Width) * 0.5f, Canvas->ClipY - 92.0f * Scale);
	DrawPanel(Position, FVector2D(Width, Height), FLinearColor(0.015f, 0.02f, 0.025f, 0.82f));

	const float HealthPercent = Health->GetHealthPercent();
	const FVector2D BarPosition = Position + FVector2D(18.0f, 27.0f) * Scale;
	const FVector2D BarSize(Width - 36.0f * Scale, 14.0f * Scale);
	DrawPanel(BarPosition, BarSize, FLinearColor(0.12f, 0.12f, 0.12f, 0.95f));

	const FLinearColor HealthColor = HealthPercent > 0.3f
		? FLinearColor(0.92f, 0.92f, 0.86f, 1.0f)
		: FLinearColor(0.9f, 0.12f, 0.08f, 1.0f);
	DrawPanel(BarPosition, FVector2D(BarSize.X * HealthPercent, BarSize.Y), HealthColor);

	DrawLabel(TEXT("HP"), Position + FVector2D(18.0f, 4.0f) * Scale, GEngine->GetSmallFont(), AccentColor, Scale);
	DrawLabel(
		FString::Printf(TEXT("%.0f"), Health->GetCurrentHealth()),
		Position + FVector2D(52.0f, 1.0f) * Scale,
		GEngine->GetMediumFont(),
		FLinearColor::White,
		Scale);
}

void ATPSHUD::DrawWeaponStatus(const ATPSCharacter* Character, float Scale)
{
	if (!GEngine) return;
	const FVector2D Size(320.0f, 142.0f);
	const FVector2D Position(Canvas->ClipX - (Size.X + 42.0f) * Scale, Canvas->ClipY - (Size.Y + 42.0f) * Scale);
	DrawPanel(Position, Size * Scale, FLinearColor(0.015f, 0.02f, 0.025f, 0.84f));
	const FString Status = Character->IsChargingHeavy() ? TEXT("CHARGING")
		: (Character->IsHeavyAttacking() ? TEXT("HEAVY ATTACK")
		: (Character->GetComboStep() > 0 ? FString::Printf(TEXT("COMBO %d / 3"), Character->GetComboStep()) : TEXT("AURORA")));
	DrawLabel(Status, Position + FVector2D(16.0f, 10.0f) * Scale, GEngine->GetMediumFont(), AccentColor, Scale);
	DrawPanel(Position + FVector2D(16.0f, 40.0f) * Scale, FVector2D(288.0f, 6.0f) * Scale, FLinearColor(0.12f, 0.15f, 0.2f));
	DrawPanel(Position + FVector2D(16.0f, 40.0f) * Scale, FVector2D(288.0f * Character->GetChargePercent(), 6.0f) * Scale, AccentColor);
	DrawLabel(TEXT("HOLD LMB  3-HIT COMBO"), Position + FVector2D(16.0f, 57.0f) * Scale, GEngine->GetSmallFont(), FLinearColor::White, Scale);
	DrawLabel(TEXT("HOLD RMB  CHARGED ATTACK"), Position + FVector2D(16.0f, 82.0f) * Scale, GEngine->GetSmallFont(), FLinearColor::White, Scale);
	DrawLabel(TEXT("SPACE  ROLL    SHIFT  SPRINT"), Position + FVector2D(16.0f, 110.0f) * Scale, GEngine->GetSmallFont(), FLinearColor::Gray, Scale);
}

void ATPSHUD::DrawRemainingEnemies(float Scale)
{
	if (!GEngine || !GetWorld())
	{
		return;
	}
	if (const ARPGBossGameMode* BossMode = GetWorld()->GetAuthGameMode<ARPGBossGameMode>())
	{
		const ARuinsGuardian* Boss = BossMode->GetBoss();
		if (!Boss) return;
		const float Width = FMath::Min(520.f*Scale, Canvas->ClipX-390.f*Scale);
		const FVector2D Pos(FMath::Max((Canvas->ClipX-Width)*.5f,370.f*Scale),28.f*Scale);
		DrawPanel(Pos,FVector2D(Width,116.f*Scale),FLinearColor(.02f,.015f,.025f,.9f));
		DrawLabel(TEXT("폐허의 수호자"),Pos+FVector2D(14,8)*Scale,GEngine->GetMediumFont(),AccentColor,Scale);
		DrawLabel(FString::Printf(TEXT("%.0f / %.0f%s"),Boss->HealthComponent->GetCurrentHealth(),Boss->HealthComponent->GetMaxHealth(),Boss->IsEnraged() ? TEXT("  · 분노") : TEXT("")),Pos+FVector2D(14,36)*Scale,GEngine->GetSmallFont(),FLinearColor::White,Scale);
		DrawPanel(Pos+FVector2D(14,58)*Scale,FVector2D(Width-28*Scale,12*Scale),FLinearColor(.12f,.05f,.05f));
		DrawPanel(Pos+FVector2D(14,58)*Scale,FVector2D((Width-28*Scale)*Boss->HealthComponent->GetHealthPercent(),12*Scale),FLinearColor(.85f,.15f,.055f));
		DrawLabel(Boss->GetPatternText(),Pos+FVector2D(14,82)*Scale,GEngine->GetSmallFont(),FLinearColor::White,Scale);
		if (BossMode->HasWon()) DrawLabel(Boss->GrantedFirstReward() ? TEXT("최초 처치 보상 획득: 경험치 500 · 골드 200") : TEXT("재도전 완료 · 최초 보상은 이미 수령했습니다"),Pos+FVector2D(14,122)*Scale,GEngine->GetSmallFont(),AccentColor,Scale);
		return;
	}
	if (const ARPGWorldGameMode* WorldMode = GetWorld()->GetAuthGameMode<ARPGWorldGameMode>())
	{
		const ARPGRegion* Region = GetOwningPawn() ? WorldMode->GetRegionAt(GetOwningPawn()->GetActorLocation()) : nullptr;
		if (!Region) return;
		const FVector2D Position(Canvas->ClipX - 342.f * Scale, 150.f * Scale);
		DrawPanel(Position, FVector2D(310, 100) * Scale, FLinearColor(0.015f, 0.025f, 0.02f, 0.85f));
		DrawLabel(Region->RegionName.ToString(), Position + FVector2D(14, 10) * Scale, GEngine->GetMediumFont(), Region->RegionColor, Scale);
		DrawLabel(Region->bSafeZone ? TEXT("SAFE ZONE / 안전구역") : FString::Printf(TEXT("HUNTING FIELD / Lv.%d - %d"), Region->MinLevel, Region->MaxLevel), Position + FVector2D(14, 43) * Scale, GEngine->GetSmallFont(), FLinearColor::White, Scale);
		DrawLabel(Region->bSafeZone ? TEXT("동쪽 길 → 햇살 초원") : TEXT("서쪽 길 → 마을    [K] 스킬"), Position + FVector2D(14, 70) * Scale, GEngine->GetSmallFont(), FLinearColor::Gray, Scale);
		for (TActorIterator<AEnemyCharacter> It(GetWorld()); It; ++It)
		{
			if (!It->FieldRegion || It->HealthComponent->IsDead() || FVector::DistSquared(It->GetActorLocation(), GetOwningPawn()->GetActorLocation()) > FMath::Square(2200.f)) continue;
			FVector2D Screen;
			if (!GetOwningPlayerController()->ProjectWorldLocationToScreen(It->GetActorLocation() + FVector(0,0,140), Screen)) continue;
			DrawLabel(FString::Printf(TEXT("Lv.%d%s"), It->EnemyLevel, It->IsReturningHome() ? TEXT("  RETURNING") : TEXT("")), Screen - FVector2D(36,20) * Scale, GEngine->GetSmallFont(), FLinearColor::White, Scale);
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
		GEngine->GetTinyFont(),
		AccentColor,
		Scale);
	DrawLabel(
		FString::Printf(TEXT("%d"), RemainingEnemies),
		Position + FVector2D(16.0f, 27.0f) * Scale,
		GEngine->GetLargeFont(),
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
	Canvas->StrLen(GEngine->GetLargeFont(), WaveClearText, TextWidth, TextHeight);

	DrawLabel(
		WaveClearText,
		FVector2D(
			(Canvas->ClipX - TextWidth * Scale * 1.25f) * 0.5f,
			Canvas->ClipY * 0.3f),
		GEngine->GetLargeFont(),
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
	Canvas->StrLen(GEngine->GetLargeFont(), ResultText, TextWidth, TextHeight);

	DrawLabel(
		ResultText,
		FVector2D(
			(Canvas->ClipX - TextWidth * Scale * 1.6f) * 0.5f,
			Canvas->ClipY * 0.38f),
		GEngine->GetLargeFont(),
		ResultColor,
		Scale * 1.6f);

	const FString RestartText = GetWorld()->GetAuthGameMode<ARPGBossGameMode>() ? TEXT("ENTER / 보스 입구에서 재도전") : GetWorld()->GetAuthGameMode<ARPGWorldGameMode>() ? TEXT("ENTER / 마을에서 부활") : TEXT("PRESS ENTER TO RESTART");
	Canvas->StrLen(GEngine->GetMediumFont(), RestartText, TextWidth, TextHeight);
	DrawLabel(
		RestartText,
		FVector2D(
			(Canvas->ClipX - TextWidth * Scale) * 0.5f,
			Canvas->ClipY * 0.52f),
		GEngine->GetMediumFont(),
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
 const URPGSkillComponent* Skills = Character->GetSkills();
 const URPGProgressionComponent* Growth = Character->GetProgression();
 const float SlotWidth = 98.f;
 const FVector2D Origin((Canvas->ClipX - SlotWidth * 4 * Scale) * 0.5f, Canvas->ClipY - 183.f * Scale);
 DrawLabel(TEXT("P EQUIPMENT   I BAG   C STATS   K SKILLS   F INTERACT"), Origin + FVector2D(0, -22) * Scale, GEngine->GetSmallFont(), FLinearColor(0.5f, 0.85f, 1.f), Scale);
 for (int32 Slot = 0; Slot < 4; ++Slot)
 {
  const FVector2D Position = Origin + FVector2D(Slot * SlotWidth, 0) * Scale;
  const ERPGSkill Skill = static_cast<ERPGSkill>(Slot);
  const int32 Rank = Growth ? Growth->GetSkillRank(Skill) : 0;
  const FRPGSkillDefinition* Definition = Skills->GetSkillData()->Find(Skill);
  const float Remaining = Skills->GetCooldownRemaining(Skill);
  const FLinearColor Color = Rank > 0 ? FLinearColor(0.35f, 0.8f, 1.f) : FLinearColor::Gray;
  DrawPanel(Position, FVector2D(SlotWidth - 4, 65) * Scale, FLinearColor(0.02f, 0.04f, 0.07f, 0.92f));
  DrawLabel(FString::Printf(TEXT("[%d] %s"), Slot + 1, Slot == 0 ? TEXT("DASH") : Slot == 1 ? TEXT("NOVA") : TEXT("---")), Position + FVector2D(8, 5) * Scale, GEngine->GetSmallFont(), Color, Scale);
  FString Status = !Definition ? TEXT("EMPTY") : Rank == 0 ? TEXT("LOCKED") : Remaining > 0 ? FString::Printf(TEXT("%.1fs"), Remaining) : FString::Printf(TEXT("READY %d"), Rank);
  DrawLabel(Status, Position + FVector2D(8, 30) * Scale, GEngine->GetSmallFont(), Color, Scale);
  if (Definition && Rank > 0)
  {
   const float Ready = 1.f - FMath::Clamp(Remaining / Definition->GetCooldown(Rank), 0.f, 1.f);
   DrawPanel(Position + FVector2D(6, 57) * Scale, FVector2D((SlotWidth - 16) * Ready, 3) * Scale, Color);
  }
 }
 if (Growth && !Growth->GetEquipmentNotice().IsEmpty())
  DrawLabel(Growth->GetEquipmentNotice(), FVector2D(28, 275) * Scale, GEngine->GetSmallFont(), FLinearColor(1.f,.8f,.4f), Scale);
 if (Skills->GetNoticeRemaining() > 0)
  DrawLabel(Skills->GetLastNotice(), FVector2D(28, 245) * Scale, GEngine->GetSmallFont(), FLinearColor(0.5f, 0.85f, 1.f), Scale);
}
