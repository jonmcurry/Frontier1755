// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/FrontierCombatTypes.h"
#include "GameFramework/SaveGame.h"
#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPath.h"
#include "FrontierSaveGame.generated.h"

/**
 * Serializable per-slot weapon state persisted inside UFrontierSaveGame.
 * Stores soft asset reference + CurrentReloadStage, PowderDampness, and SteelCondition.
 */
USTRUCT(BlueprintType)
struct FRONTIER1755_API FFrontierSavedWeaponSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	FSoftObjectPath WeaponDataPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame", meta = (ClampMin = "0", ClampMax = "4"))
	int32 CurrentReloadStage = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PowderDampness = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SteelCondition = 1.0f;
};

/**
 * Cross-platform SaveGame container for Frontier1755 (01_SYSTEM_ARCHITECTURE.md Core/).
 * Persists character background, use-based mastery skill proficiencies, unlocked Tech.* tags,
 * 4-slot equipment state (staged reloads, dampness, steel condition), and non-transient vitals.
 * Meta-attributes (IncomingHealthDamage, IncomingPostureDamage) are strictly excluded.
 */
UCLASS(BlueprintType)
class FRONTIER1755_API UFrontierSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* DefaultSaveSlotName = TEXT("Frontier1755_Slot0");
	static constexpr int32 DefaultUserIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	int32 SaveFormatVersion = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	FSoftObjectPath ActiveBackgroundPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	EFrontierFaction SavedFaction = EFrontierFaction::Player;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	TMap<EFrontierMasterySkill, float> SavedSkillLevels;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	FGameplayTagContainer UnlockedTechniqueTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	TMap<EFrontierEquipmentSlot, FFrontierSavedWeaponSlot> SavedWeaponSlots;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	EFrontierEquipmentSlot ActiveEquipmentSlot = EFrontierEquipmentSlot::LongArm;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	bool bIsWeaponDrawn = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	float SavedHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	float SavedStamina = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|SaveGame")
	float SavedPosture = 100.0f;
};
