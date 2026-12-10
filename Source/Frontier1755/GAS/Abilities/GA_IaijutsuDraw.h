// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GA_IaijutsuDraw.generated.h"

class AActor;
class UAnimMontage;

/**
 * Sheathed quick-draw slash ability (Input.Action.Heavy hold while State.Weapon.Sheathed, 32 Stamina cost).
 * Charges sheathed draw stance (draw speed scaled by SteelCondition), then commits 32 Stamina,
 * transitions weapon from State.Weapon.Sheathed -> State.Weapon.Drawn, lunges forward, and executes a high-posture cleave.
 */
UCLASS()
class FRONTIER1755_API UGA_IaijutsuDraw : public UFrontierGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_IaijutsuDraw();

	virtual void OnInputTagReleased() override;
	virtual bool MatchesCancelAbilityTags(const FGameplayTagContainer& CancelTags) const override;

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

	/** Minimum hold duration in seconds while State.Weapon.Sheathed before unleashing the Iaijutsu slash. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Iaijutsu", meta = (ClampMin = "0.05"))
	float HoldChargeDurationSeconds = 0.22f;

	/** Base damage/posture multiplier for the Iaijutsu flash-draw strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Iaijutsu", meta = (ClampMin = "1.0"))
	float IaijutsuDamageScale = 1.85f;

	/** Additional damage multiplier bonus granted when Tech.IaijutsuDraw mastery tag is active. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Iaijutsu", meta = (ClampMin = "0.0"))
	float MasteryTechniqueDamageBonus = 0.25f;

	/** If true, requires Tech.IaijutsuDraw on the ASC to activate (default false so sheathed Blades work in Milestone 3). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Iaijutsu")
	bool bRequireIaijutsuTechniqueTag = false;

	/** Forward MotionWarping lunge distance in cm ("IaijutsuTarget"). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Iaijutsu", meta = (ClampMin = "0.0"))
	float IaijutsuLungeDistanceCm = 240.0f;

	/** Sphere sweep radius in cm on ECC_Trace_WeaponMelee. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Iaijutsu", meta = (ClampMin = "1.0"))
	float MeleeTraceRadiusCm = 14.0f;

	/** Active draw-slash duration (State.Combat.Attacking) in procedural greybox mode. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Iaijutsu", meta = (ClampMin = "0.05"))
	float ProceduralSlashDurationSeconds = 0.20f;

	/** Post-slash recovery duration (State.Combat.Recovery) in procedural greybox mode. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Iaijutsu", meta = (ClampMin = "0.05"))
	float ProceduralRecoverySeconds = 0.28f;

	/** Optional dedicated Iaijutsu montage (falls back to WeaponData->HeavyActionMontage or procedural slash). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Iaijutsu")
	TObjectPtr<UAnimMontage> IaijutsuMontage = nullptr;

private:
	void ExecuteIaijutsuSlash();
	void TickProceduralSweep();
	void EnterRecoveryPhase();
	void FinishIaijutsuAbility();
	void ClearCombatStateTags(UAbilitySystemComponent* InASC);

	FTimerHandle HoldChargeTimerHandle;
	FTimerHandle SweepTickTimerHandle;
	FTimerHandle PhaseTransitionTimerHandle;

	TSet<TWeakObjectPtr<AActor>> HitActorsThisSwing;

	float CachedEffectiveDamageScale = 1.85f;
	bool bHoldCompleted = false;
	bool bUsingProceduralSweep = false;
	bool bOwnsAttackingTag = false;
	bool bOwnsRecoveryTag = false;
};
