// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/FrontierCombatTypes.h"
#include "GameFramework/HUD.h"
#include "FrontierHUD.generated.h"

class AFrontierCharacterBase;

/**
 * Pure data snapshot of a character's live combat, reload, powder, background, and interaction state.
 * Used by AFrontierHUD::DrawHUD() and verified headlessly in automation tests.
 */
USTRUCT(BlueprintType)
struct FRONTIER1755_API FFrontierHUDStatusSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float Health = 100.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float MaxHealth = 100.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float Stamina = 100.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float MaxStamina = 100.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float Posture = 100.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float MaxPosture = 100.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float ReloadSpeedMult = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float AimSwayMult = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float ParryWindowBonus = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	EFrontierEquipmentSlot ActiveSlot = EFrontierEquipmentSlot::LongArm;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	FText ActiveWeaponName;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bIsRangedWeapon = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bIsBladeWeapon = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bIsWeaponDrawn = true;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	int32 CurrentReloadStage = 4;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float PowderDampness = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float EffectiveSpreadDegrees = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	FText ActiveBackgroundName;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bIsAiming = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bIsReloading = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bIsBlocking = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bIsParryWindowActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bIsPostureBroken = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bIsObscuredBySmoke = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bNearInteractiveCampfire = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	int32 NearbyCampfirePresetCount = 0;
};

/**
 * Lightweight native UCanvas combat & status HUD for Frontier1755 (Map_CombatGym vertical slice).
 * Displays Health / Posture / Stamina bars, 4-stage flintlock reload checkpoints, Powder Dampness,
 * Gunsmoke stealth status, active DA_BG_* Background & Mastery multipliers, dynamic aim reticle,
 * and contextual [E] Campfire interaction prompts.
 */
UCLASS()
class FRONTIER1755_API AFrontierHUD : public AHUD
{
	GENERATED_BODY()

public:
	AFrontierHUD();

	virtual void DrawHUD() override;

	/** Populates an FFrontierHUDStatusSnapshot from any AFrontierCharacterBase instance. */
	UFUNCTION(BlueprintPure, Category = "Frontier|HUD")
	static bool BuildCharacterStatusSnapshot(const AFrontierCharacterBase* InCharacter, FFrontierHUDStatusSnapshot& OutSnapshot);

	/**
	 * When false (default), renders the clean minimalist bottom-left HP/Posture/Stamina HUD
	 * with contextual aiming/reload/damp-powder/campfire prompts.
	 * Set true to show full vertical-slice debug telemetry panels.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|HUD")
	bool bShowExtendedTelemetry = false;

private:
	void DrawMinimalStatusBar(
		float InLabelX,
		float InBarX,
		float InY,
		float InBarWidth,
		float InBarHeight,
		float InPct,
		const FLinearColor& InFillColor,
		const FString& InLabel);

	void DrawAimReticle(float InCenterX, float InCenterY, float InSpreadDegrees);
};
