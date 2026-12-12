// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "Combat/FrontierCombatTypes.h"
#include "FrontierAbilitySystemComponent.generated.h"

class AVolume;
class UAnimMontage;
class UGameplayEffect;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFrontierCharacterDied, AActor*, DeadActor);

/**
 * Custom Ability System Component for Frontier1755 player and humanoid AI characters.
 * Handles input tag activation, posture-break / stamina-pause effects, death state transition,
 * and attribute regeneration rules.
 */
UCLASS(ClassGroup = (Frontier), meta = (BlueprintSpawnableComponent))
class FRONTIER1755_API UFrontierAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UFrontierAbilitySystemComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void AbilitySpecInputPressed(FGameplayAbilitySpec& Spec) override;
	virtual void AbilitySpecInputReleased(FGameplayAbilitySpec& Spec) override;

	/** Activates any matching ability mapped to the given Input.Action.* tag. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|GAS")
	bool TryActivateAbilityByInputTag(const FGameplayTag& InputTag);

	/** Updates InputPressed state on all ability specs matching InputTag without triggering activation. */
	void SetInputTagPressedState(const FGameplayTag& InputTag, bool bIsPressed);

	/** Cancels active UFrontierGameplayAbility instances owning or currently in combat phases matching CancelTags. */
	void CancelFrontierAbilitiesMatchingStateTags(const FGameplayTagContainer& CancelTags, UGameplayAbility* IgnoreAbility = nullptr);

	/** Forwards press events to matching specs and attempts activation. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|GAS")
	void AbilityInputTagPressed(const FGameplayTag& InputTag);

	/** Forwards release events to active specs matching InputTag. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|GAS")
	void AbilityInputTagReleased(const FGameplayTag& InputTag);

	/** Called by UFrontierAttributeSet when Stamina is reduced by a StaminaCost effect. */
	void NotifyStaminaConsumed();

	/** Called by UFrontierAttributeSet when Health or Posture damage is received. */
	void NotifyCombatHitReceived();

	/** Applies GE_PostureBroken (State.Combat.PostureBroken for 1.5s) and broadcasts OnPostureBroken. */
	void TriggerPostureBreak();

	/** Grants State.Combat.Dead and triggers death montage or ragdoll fallback on the avatar character. */
	void TriggerDeath();

	/** Applies a timed GameplayTag via an optional GE class or a runtime transient HasDuration GE. */
	void ApplyTimedLooseEffectTag(TSubclassOf<UGameplayEffect> OptionalEffectClass, const FGameplayTag& TagToGrant, float DurationSeconds);

	/** Configures an Instant UGameplayEffect Blueprint CDO to modify TargetAttributeName via SetByCaller (Data.Magnitude). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|GAS|Authoring")
	static bool ConfigureInstantSetByCallerEffectCDO(TSubclassOf<UGameplayEffect> EffectClass, FName TargetAttributeName);

	/** Configures a HasDuration or Infinite UGameplayEffect Blueprint CDO to grant GrantedTagName via UTargetTagsGameplayEffectComponent. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|GAS|Authoring")
	static bool ConfigureTagGrantingEffectCDO(
		TSubclassOf<UGameplayEffect> EffectClass,
		FName GrantedTagName,
		bool bInfiniteDuration,
		float DurationSeconds = 1.5f);

	/** Builds a 3D box brush on an AVolume (e.g., ANavMeshBoundsVolume) and notifies UNavigationSystemV1 in Editor builds. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|GAS|Authoring")
	static bool ConfigureVolumeBoxBrush(AVolume* VolumeActor, FVector BoxSizeCm);

	UPROPERTY(BlueprintAssignable, Category = "Frontier|Combat")
	FOnPostureBroken OnPostureBroken;

	UPROPERTY(BlueprintAssignable, Category = "Frontier|Combat")
	FOnFrontierCharacterDied OnCharacterDied;

	/** Optional Blueprint GE_PostureBroken asset (falls back to 1.5s State.Combat.PostureBroken runtime GE if unset). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Effects")
	TSubclassOf<UGameplayEffect> PostureBrokenEffectClass;

	/** Optional Blueprint GE_StaminaRegen asset (falls back to native +22/s or +8/s blocking regen if unset). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Effects")
	TSubclassOf<UGameplayEffect> StaminaRegenEffectClass;

	/** Optional Blueprint GE for Status.Stamina.RegenPaused (falls back to 1.1s runtime GE if unset). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Effects")
	TSubclassOf<UGameplayEffect> StaminaRegenPauseEffectClass;

	/** Optional default death montage played before/instead of immediate ragdoll when Health reaches 0. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Death")
	TObjectPtr<UAnimMontage> DefaultDeathMontage = nullptr;

	/** Enables native tick regeneration for Posture (+15/s after 2.0s) and Stamina fallback (+22/s base, +8/s blocking). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Regen")
	bool bEnableNativeAttributeRegen = true;

	static constexpr float StaminaRegenBasePerSec = 22.0f;
	static constexpr float StaminaRegenBlockingPerSec = 8.0f;
	static constexpr float StaminaRegenPauseDuration = 1.1f;
	static constexpr float PostureRegenPerSec = 15.0f;
	static constexpr float PostureRegenHitDelay = 2.0f;
	static constexpr float PostureBrokenDuration = 1.5f;

private:
	double LastCombatHitWorldTime = -100.0;
};
