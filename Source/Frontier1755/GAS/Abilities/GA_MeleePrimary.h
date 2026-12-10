// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GA_MeleePrimary.generated.h"

class AActor;

/**
 * Primary light melee combo ability (Input.Action.Primary, 12 Stamina cost).
 * Chains up to 3 combo strikes when re-triggered inside State.Combat.ComboWindow,
 * sweeps active AFrontierWeaponActor sockets via UAnimNotifyState_MeleeHitTrace,
 * and transitions through State.Combat.Attacking -> State.Combat.Recovery.
 */
UCLASS()
class FRONTIER1755_API UGA_MeleePrimary : public UFrontierGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_MeleePrimary();

	UFUNCTION(BlueprintPure, Category = "Frontier|Abilities|Melee")
	int32 GetCurrentComboIndex() const { return CurrentComboIndex; }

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

	/** Number of strikes in the primary melee combo loop (Combo1..ComboN). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "1", ClampMax = "6"))
	int32 MaxComboCount = 3;

	/** Maximum elapsed time after a swing finishes/chains before combo index resets to 0. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "0.05"))
	float ComboChainResetSeconds = 0.55f;

	/** Damage multiplier applied to WeaponData->BaseHealthDamage and PostureDamage. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "0.1"))
	float PrimaryDamageScale = 1.0f;

	/** Sphere sweep radius in cm on ECC_Trace_WeaponMelee (canonical: 12.0 cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "1.0"))
	float MeleeTraceRadiusCm = 12.0f;

	/** Duration of active strike frames (State.Combat.Attacking) when using procedural greybox timing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "0.05"))
	float ProceduralActiveSwingSeconds = 0.22f;

	/** Duration of State.Combat.ComboWindow opened at the start of recovery in procedural greybox mode. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "0.05"))
	float ProceduralComboWindowSeconds = 0.18f;

	/** Total duration of State.Combat.Recovery following active swing frames in procedural greybox mode. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "0.05"))
	float ProceduralRecoverySeconds = 0.26f;

private:
	void TickProceduralSweep();
	void EnterRecoveryPhase();
	void CloseProceduralComboWindow();
	void FinishMeleeSwing();
	void ClearCombatStateTags(UAbilitySystemComponent* InASC);

	FTimerHandle SweepTickTimerHandle;
	FTimerHandle PhaseTransitionTimerHandle;
	FTimerHandle ComboWindowCloseTimerHandle;

	TSet<TWeakObjectPtr<AActor>> HitActorsThisSwing;

	int32 CurrentComboIndex = 0;
	double LastCompletedSwingWorldTime = -100.0;
	bool bHasExecutedSwing = false;
	bool bLastSwingWasCancelled = false;
	bool bUsingProceduralSweep = false;

	bool bOwnsAttackingTag = false;
	bool bOwnsRecoveryTag = false;
	bool bOwnsComboWindowTag = false;
};
