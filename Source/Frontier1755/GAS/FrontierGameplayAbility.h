// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayTagContainer.h"
#include "FrontierGameplayAbility.generated.h"

class AFrontierCharacterBase;
class UFrontierAbilitySystemComponent;
class UFrontierMovementComponent;

/**
 * Base GameplayAbility class for Frontier1755.
 * Provides InputTag registration, native Stamina cost + recovery-cancel surcharge checks/deduction
 * (with seamless upgrade to Blueprint CostGameplayEffectClass), and native cooldown tag support.
 */
UCLASS(Abstract)
class FRONTIER1755_API UFrontierGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UFrontierGameplayAbility();

	UFUNCTION(BlueprintPure, Category = "Frontier|Ability")
	AFrontierCharacterBase* GetFrontierCharacterFromActorInfo() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Ability")
	UFrontierAbilitySystemComponent* GetFrontierASCFromActorInfo() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Ability")
	UFrontierMovementComponent* GetFrontierMovementFromActorInfo() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Ability")
	const FGameplayTag& GetStartupInputTag() const { return StartupInputTag; }

	/** Called by UFrontierAbilitySystemComponent when StartupInputTag is pressed while this ability is active. */
	virtual void OnInputTagPressed() {}

	/** Called by UFrontierAbilitySystemComponent when StartupInputTag is released while this ability is active. */
	virtual void OnInputTagReleased() {}

	/** Returns true if the ability spec currently reports its mapped input as held down. */
	bool IsInputTagCurrentlyPressed() const;

	/** Returns true if this active ability owns or is currently in a transient combat phase matching CancelTags. */
	virtual bool MatchesCancelAbilityTags(const FGameplayTagContainer& CancelTags) const;

	virtual void PreActivate(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
		const FGameplayEventData* TriggerEventData = nullptr) override;

	virtual bool CheckCost(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ApplyCost(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;

	virtual bool CheckCooldown(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ApplyCooldown(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;

	/** Canonical Input.Action.* tag mapped to this ability. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Ability")
	FGameplayTag StartupInputTag;

	/** Base Stamina cost deducted on CommitAbility when CostGameplayEffectClass is unset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Ability", meta = (ClampMin = "0.0"))
	float StaminaCost = 0.0f;

	/** Additional Stamina cost added when this ability cancels State.Combat.Recovery (e.g., +10 for Dodge/ParryBlock). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Ability", meta = (ClampMin = "0.0"))
	float RecoveryCancelExtraStaminaCost = 0.0f;

	/** Optional Cooldown.* GameplayTag applied for CooldownDurationSeconds when CooldownGameplayEffectClass is unset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Ability")
	FGameplayTag CooldownGameplayTag;

	/** Duration in seconds for CooldownGameplayTag when CooldownGameplayEffectClass is unset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Ability", meta = (ClampMin = "0.0"))
	float CooldownDurationSeconds = 0.0f;

protected:
	/** Adds an asset tag to this ability using UE 5.5+ SetAssetTags API. */
	void AddAbilityAssetTag(const FGameplayTag& InTag);

	/** Cached in PreActivate prior to CancelAbilitiesWithTag removing State.Combat.Recovery. */
	mutable bool bWasInRecoveryOnPreActivate = false;
};
