// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GA_QuickSwap.generated.h"

/**
 * Rapidly swaps to the previously active or secondary melee equipment slot (Input.Action.QuickSwap, 0 Stamina cost).
 * Cancels State.Combat.Reloading and State.Combat.Aiming while preserving all per-slot reload checkpoints.
 */
UCLASS()
class FRONTIER1755_API UGA_QuickSwap : public UFrontierGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_QuickSwap();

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
};
