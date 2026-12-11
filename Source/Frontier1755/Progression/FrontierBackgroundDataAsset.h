// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/FrontierCombatTypes.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "FrontierBackgroundDataAsset.generated.h"

class UFrontierTechniqueDataAsset;
class UFrontierWeaponDataAsset;

/**
 * Primary Data Asset defining one of the 5 historical starting backgrounds in Frontier1755.
 * Configures initial mastery skill levels, starting equipment loadout, innate Tech.* tags,
 * and core attribute baselines without locking the player into rigid classes.
 */
UCLASS(BlueprintType)
class FRONTIER1755_API UFrontierBackgroundDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UFUNCTION(BlueprintCallable, Category = "Frontier|Progression")
	void SetInnateTechniquesByTagNames(const TArray<FName>& InTagNames);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FText BackgroundName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity", meta = (MultiLine = "true"))
	FText LoreDescription;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	EFrontierFaction DefaultFaction = EFrontierFaction::Player;

	/** Starting mastery proficiencies [0..100] across Rifle, Musket, Bow, Pistol, Blades, TomahawkClub, and Woodcraft. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Progression")
	TMap<EFrontierMasterySkill, float> StartingSkillLevels;

	/** Innate Tech.* GameplayTags granted immediately when this background is applied. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Progression")
	FGameplayTagContainer InnateTechniqueTags;

	/** Optional structured technique data assets unlocked from the start for this background. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Progression")
	TArray<TObjectPtr<UFrontierTechniqueDataAsset>> StartingTechniques;

	/** Starting weapons assigned to Slots 1..4 when this background is applied. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loadout")
	TMap<EFrontierEquipmentSlot, TObjectPtr<UFrontierWeaponDataAsset>> StartingLoadout;

	/** Equipment slot drawn into hands upon applying this background preset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loadout")
	EFrontierEquipmentSlot InitialEquippedSlot = EFrontierEquipmentSlot::LongArm;

	/** If true, starts with the active weapon sheathed (e.g., Exiled Ronin ready for GA_IaijutsuDraw). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loadout")
	bool bStartWeaponSheathed = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attributes", meta = (ClampMin = "10.0"))
	float BaseMaxHealth = 100.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attributes", meta = (ClampMin = "10.0"))
	float BaseMaxStamina = 100.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attributes", meta = (ClampMin = "10.0"))
	float BaseMaxPosture = 100.0f;
};
