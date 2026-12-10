// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/FrontierCombatTypes.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GA_ReloadStaged.generated.h"

/**
 * Staged checkpoint reload ability (Input.Action.Reload, 0 Stamina cost).
 * Reads CurrentReloadStage (0..3) and jumps to Reload_Stage{CurrentReloadStage + 1},
 * scaling playback speed by AttributeSet->ReloadSpeedMult and supporting sprint-reload when Tech.RunningLoad is active.
 */
UCLASS()
class FRONTIER1755_API UGA_ReloadStaged : public UFrontierGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_ReloadStaged();

	/** Returns the canonical montage section name (Reload_Stage1..Reload_Stage4) for a given CurrentReloadStage (0..3). */
	UFUNCTION(BlueprintPure, Category = "Frontier|Abilities|Reload")
	static FName GetSectionNameForReloadStage(int32 InCurrentReloadStage);

	/** Returns the montage section name jumped to on the most recent activation (e.g., "Reload_Stage3"). */
	UFUNCTION(BlueprintPure, Category = "Frontier|Abilities|Reload")
	FName GetLastResumedSectionName() const { return LastResumedSectionName; }

	virtual bool CanActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr,
		const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility,
		bool bWasCancelled) override;

	/** Base duration per reload stage when procedural greybox timer fallback is used (no ReloadMontage assigned). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Reload", meta = (ClampMin = "0.1"))
	float ProceduralSecondsPerStage = 1.15f;

private:
	UFUNCTION()
	void OnEquipmentReloadStageUpdated(EFrontierEquipmentSlot InSlot, int32 InNewStage);

	void AdvanceProceduralReloadStage();

	FName LastResumedSectionName = NAME_None;
	FTimerHandle ProceduralStageTimerHandle;
};
