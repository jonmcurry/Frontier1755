// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GA_FireRanged.generated.h"

/**
 * Fires the active ranged weapon (Input.Action.Primary, 0 Stamina cost).
 * Requires a ranged weapon at CurrentReloadStage == 4; delegates shot, misfire,
 * 350 cm AFrontierSmokeVolume spawn, and CurrentReloadStage = 0 reset to UFrontierBallisticsComponent.
 */
UCLASS()
class FRONTIER1755_API UGA_FireRanged : public UFrontierGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_FireRanged();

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
