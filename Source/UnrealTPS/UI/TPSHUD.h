// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TPSHUD.generated.h"

UCLASS()
class UNREALTPS_API ATPSHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

protected:
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> MapTerrain;
	void DrawAtlas(const class ATPSCharacter* Player);
	void DrawMinimap(const class ATPSCharacter* Player, float Scale, bool bArena);
	void DrawArt(const struct FSlateBrush& Art, FVector2D Pos, FVector2D Size, FLinearColor Tint=FLinearColor::White, float Fraction=1.f);
	void DrawStone(FVector2D Pos, FVector2D Size, float Scale);
	void DrawCaption(const FString& Text, FVector2D Center, float Width, float Scale, FLinearColor Color=FLinearColor::White);
	void DrawMeter(const struct FSlateBrush& Fill, FVector2D Pos, FVector2D Size, float Percent, FLinearColor Tint=FLinearColor::White);
	void DrawSkillBar(const class ATPSCharacter* Character, float Scale);
	void DrawPlayerStatus(const class ATPSCharacter* Character, float Scale);
	void DrawWeaponStatus(const class ATPSCharacter* Character, float Scale);
	void DrawRemainingEnemies(float Scale);
	void DrawWaveClear(float Scale, int32 ClearedWave);
	void DrawCombatResult(float Scale, bool bVictory);
	void DrawPanel(const FVector2D& Position, const FVector2D& Size, const FLinearColor& Color);
	void DrawLabel(const FString& Text, const FVector2D& Position, class UFont* Font, const FLinearColor& Color, float Scale);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crosshair")
	float CrosshairHalfSize = 8.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crosshair")
	float CrosshairGap = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crosshair")
	float CrosshairThickness = 2.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crosshair")
	FLinearColor CrosshairColor = FLinearColor::White;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	FLinearColor AccentColor = FLinearColor(0.95f, 0.72f, 0.12f, 1.0f);
};
