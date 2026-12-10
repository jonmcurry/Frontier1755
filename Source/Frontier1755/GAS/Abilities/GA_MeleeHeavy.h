// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GA_MeleeHeavy.generated.h"

class AActor;

/**
 * Committed heavy melee cleave / posture-breaker ability (Input.Action.Heavy, 28 Stamina cost).
 * Blocked during Dodging, Reloading, PostureBroken, Attacking, and Recovery.
 * Yields to UGA_IaijutsuDraw when an EFrontierWeaponCategory::Blade is currently State.Weapon.Sheathed.
 */
UCLASS()
class FRONTIER1755_API UGA_MeleeHeavy : public UFrontierGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_MeleeHeavy();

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

	/** Damage and posture multiplier applied to WeaponData->BaseHealthDamage and PostureDamage. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "1.0"))
	float HeavyDamageScale = 1.60f;

	/** Sphere sweep radius in cm on ECC_Trace_WeaponMelee (canonical: 12.0 cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "1.0"))
	float MeleeTraceRadiusCm = 12.0f;

	/** Duration of active heavy cleave frames (State.Combat.Attacking) in procedural greybox mode. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "0.05"))
	float ProceduralActiveSwingSeconds = 0.34f;

	/** Duration of post-cleave State.Combat.Recovery in procedural greybox mode. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "0.05"))
	float ProceduralRecoverySeconds = 0.32f;

private:
	void TickProceduralSweep();
	void EnterRecoveryPhase();
	void FinishHeavySwing();
	void ClearCombatStateTags(UAbilitySystemComponent* InASC);

	FTimerHandle SweepTickTimerHandle;
	FTimerHandle PhaseTransitionTimerHandle;

	TSet<TWeakObjectPtr<AActor>> HitActorsThisSwing;

	bool bUsingProceduralSweep = false;
	bool bOwnsAttackingTag = false;
	bool bOwnsRecoveryTag = false;
};
