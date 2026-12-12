// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/FrontierCombatTypes.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "FrontierMasteryComponent.generated.h"

class UAbilitySystemComponent;
class UFrontierBackgroundDataAsset;
class UFrontierTechniqueDataAsset;

/**
 * Tracks use-based proficiency [0..100] across all 7 EFrontierMasterySkill categories,
 * recalculates GAS mastery multipliers (ReloadSpeedMult, AimSwayMult, ParryWindowBonus),
 * unlocks Tech.* tags at skill thresholds, and supports hot-swapping UFrontierBackgroundDataAsset presets.
 */
UCLASS(ClassGroup = (Frontier), meta = (BlueprintSpawnableComponent))
class FRONTIER1755_API UFrontierMasteryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr float MaxSkillLevel = 100.0f;

	UFrontierMasteryComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Applies a historical background preset (skills, innate Tech.* tags, starting loadout, and vitals). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Progression")
	bool ApplyBackgroundPreset(UFrontierBackgroundDataAsset* InBackground, bool bRestoreVitals = true);

	UFUNCTION(BlueprintPure, Category = "Frontier|Progression")
	UFrontierBackgroundDataAsset* GetActiveBackground() const { return ActiveBackground; }

	/** Adds proficiency points to a skill [0..100], unlocking eligible techniques and updating GAS attributes. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Progression")
	float AddSkillProficiency(EFrontierMasterySkill InSkill, float InDeltaPoints);

	/** Directly sets a skill level [0..100] and refreshes GAS mastery attributes. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Progression")
	void SetSkillLevel(EFrontierMasterySkill InSkill, float InNewLevel);

	UFUNCTION(BlueprintPure, Category = "Frontier|Progression")
	float GetSkillLevel(EFrontierMasterySkill InSkill) const;

	/** Grants a Tech.* tag onto the owning character's ASC and tracks it in GrantedTechniqueTags. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Progression")
	void GrantTechniqueTag(const FGameplayTag& InTechniqueTag);

	UFUNCTION(BlueprintPure, Category = "Frontier|Progression")
	bool HasTechniqueTag(const FGameplayTag& InTechniqueTag) const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Progression")
	const FGameplayTagContainer& GetGrantedTechniqueTags() const { return GrantedTechniqueTags; }

	/** Recomputes ReloadSpeedMult [1.0..1.45], AimSwayMult [0.35..1.0], and ParryWindowBonus [0.0..0.06] on UFrontierAttributeSet. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Progression")
	void RecalculateMasteryAttributes();

	UPROPERTY(BlueprintAssignable, Category = "Frontier|Progression")
	FOnMasteryUpdated OnMasteryUpdated;

	/** Optional default background applied automatically on BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Progression")
	TObjectPtr<UFrontierBackgroundDataAsset> DefaultBackground = nullptr;

	/** Optional catalog of techniques unlocked automatically when their RequiredSkillLevel threshold is reached. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Progression")
	TArray<TObjectPtr<UFrontierTechniqueDataAsset>> UnlockableTechniques;

protected:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Frontier|Progression")
	TObjectPtr<UFrontierBackgroundDataAsset> ActiveBackground = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frontier|Progression")
	TMap<EFrontierMasterySkill, float> SkillLevels;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Frontier|Progression")
	FGameplayTagContainer GrantedTechniqueTags;

private:
	UFUNCTION()
	void HandleEquipmentSlotChanged(EFrontierEquipmentSlot InNewSlot, const FFrontierWeaponInstanceState& InWeaponState);

	UAbilitySystemComponent* ResolveOwnerASC() const;
	void ClearGrantedTechniquesFromASC();
	void EvaluateTechniqueUnlocks();
};
