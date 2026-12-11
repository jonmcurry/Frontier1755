// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/FrontierCombatTypes.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "FrontierTechniqueDataAsset.generated.h"

class UGameplayAbility;

/**
 * Primary Data Asset defining a combat or woodcraft technique unlocked via skill mastery or character background
 * (e.g., Tech.IaijutsuDraw, Tech.RunningLoad, Tech.BayonetHook, Tech.OffHandPistolShot).
 */
UCLASS(BlueprintType)
class FRONTIER1755_API UFrontierTechniqueDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UFUNCTION(BlueprintCallable, Category = "Frontier|Progression")
	void SetTechniqueTagByName(FName InTagName);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Technique")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Technique", meta = (MultiLine = "true"))
	FText Description;

	/** Canonical Tech.* tag granted onto the character's ASC when unlocked. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Technique")
	FGameplayTag TechniqueTag;

	/** Governing mastery skill required to unlock this technique organically through use. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Technique")
	EFrontierMasterySkill GoverningSkill = EFrontierMasterySkill::Blades;

	/** Minimum skill level [0..100] at which UFrontierMasteryComponent auto-unlocks this technique. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Technique", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float RequiredSkillLevel = 25.0f;

	/** Optional GameplayAbility granted when this technique is unlocked. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Technique")
	TSubclassOf<UGameplayAbility> GrantedAbilityClass;
};
