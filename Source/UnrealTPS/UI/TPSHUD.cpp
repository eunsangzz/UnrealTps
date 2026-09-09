// Copyright Epic Games, Inc. All Rights Reserved.

#include "TPSHUD.h"
#include "../RPG/RPGProgressionComponent.h"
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
 if (GEngine)
 {
  const FVector2D Origin(28.f * UIScale, 32.f * UIScale);
  DrawPanel(Origin, FVector2D(330, 160) * UIScale, FLinearColor(0.015f, 0.02f, 0.025f, 0.85f));
  if (const URPGProgressionComponent* Progression = TPSCharacter->GetProgression())
  {
   const FRPGProfile P = Progression->GetProfile();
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

	const ATPSGameMode* GameMode = GetWorld()->GetAuthGameMode<ATPSGameMode>();
	if (GameMode && GameMode->GetCombatState() == ETPSCombatState::Preparing && GameMode->GetCurrentWave() > 0)
	{
		DrawWaveClear(UIScale, GameMode->GetCurrentWave());
	}
	else if (GameMode && GameMode->GetCombatState() == ETPSCombatState::Victory)
	{
		DrawCombatResult(UIScale, true);
	}
	else if (GameMode && GameMode->GetCombatState() == ETPSCombatState::Defeat)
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

	const FString RestartText = TEXT("PRESS ENTER TO RESTART");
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
