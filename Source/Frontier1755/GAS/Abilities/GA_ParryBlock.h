// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GA_ParryBlock.generated.h"

class UAnimMontage;

/**
 * Timed parry deflection & sustained guard ability (Input.Action.ParryBlock, 0 base Stamina cost, +10 recovery-cancel cost).
 * Opens State.Combat.ParryWindow for BaseParryWindowSeconds (0.22s) + AttributeSet->GetParryWindowBonus(),
 * while holding State.Combat.Blocking until input release.
 */
UCLASS()
class FRONTIER1755_API UGA_ParryBlock : public UFrontierGameplayAbility
{
	GENERATED_BODY()

public:
	static constexpr float CanonicalParryWindowSeconds = 0.22f;

	UGA_ParryBlock();

	/** Computes effective parry window duration (0.22s base + AttributeSet->GetParryWindowBonus()). */
	UFUNCTION(BlueprintPure, Category = "Frontier|Abilities|Parry")
	float GetEffectiveParryWindowSeconds() const;

	virtual void OnInputTagReleased() override;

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

	/** Base parry deflection window in seconds (spec: 0.22s, extended up to +0.06s by ParryWindowBonus). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Parry", meta = (ClampMin = "0.05"))
	float BaseParryWindowSeconds = CanonicalParryWindowSeconds;

	/** Optional guard/parry raise montage. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Parry")
	TObjectPtr<UAnimMontage> ParryBlockMontage = nullptr;

private:
	void OnParryWindowExpired();
	void ClearParryWindowTag(UAbilitySystemComponent* InASC);

	FTimerHandle ParryWindowTimerHandle;
	bool bParryWindowActive = false;
	bool bOwnsParryWindowTag = false;
	bool bReleaseRequestedDuringParryWindow = false;
};
