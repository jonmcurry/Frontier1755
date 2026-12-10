// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GA_Dodge.generated.h"

class UAnimMontage;

/**
 * Directional combat dodge / quick-step ability (Input.Action.Dodge).
 * Costs 22 Stamina (+10 Stamina surcharge when cancelling State.Combat.Recovery),
 * cancels Reloading / Recovery / Aiming, grants State.Movement.Dodging, and applies Cooldown.Dodge.
 */
UCLASS()
class FRONTIER1755_API UGA_Dodge : public UFrontierGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_Dodge();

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

	/** Horizontal displacement target distance in cm for MotionWarping / root impulse. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Dodge")
	float DodgeDistanceCm = 380.0f;

	/** Active duration of the dodge window before State.Movement.Dodging ends. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Dodge")
	float DodgeDurationSeconds = 0.35f;

	/** Launch velocity magnitude when DodgeMontage is unset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Dodge")
	float ProceduralDodgeSpeed = 1050.0f;

	/** Optional directional dodge montage ("DodgeTarget" warp target). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Dodge")
	TObjectPtr<UAnimMontage> DodgeMontage = nullptr;

private:
	void OnDodgeDurationFinished();

	FTimerHandle DodgeDurationTimerHandle;
};
