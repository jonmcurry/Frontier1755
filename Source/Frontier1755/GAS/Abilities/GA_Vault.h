// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GA_Vault.generated.h"

class ACharacter;
class UAnimMontage;

/**
 * Context-sensitive obstacle vault ability (Input.Action.JumpVault, 15 Stamina).
 * Probes ECC_Trace_VaultCheck up to 120 cm ahead for obstacles 45..130 cm high (e.g., 90 cm logs),
 * configures MotionWarping targets ("VaultApex", "VaultLand"), and traverses the obstacle.
 */
UCLASS()
class FRONTIER1755_API UGA_Vault : public UFrontierGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_Vault();

	/** Evaluates whether a vaultable obstacle exists within MaxVaultDistanceCm ahead of InCharacter. */
	UFUNCTION(BlueprintPure, Category = "Frontier|Abilities|Vault")
	bool EvaluateVaultObstacle(const ACharacter* InCharacter, FVector& OutApexLocation, FVector& OutLandingLocation) const;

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

	/** Maximum forward reach ahead of character capsule to detect vaultable obstacles (spec: 120 cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Vault")
	float MaxVaultDistanceCm = 120.0f;

	/** Minimum obstacle height above character feet to trigger a vault instead of step-up. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Vault")
	float MinVaultHeightCm = 45.0f;

	/** Maximum obstacle height above character feet (90 cm greybox logs fall cleanly inside 45..130 cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Vault")
	float MaxVaultHeightCm = 130.0f;

	/** Maximum front-to-back thickness of a vaultable obstacle. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Vault")
	float MaxVaultDepthCm = 140.0f;

	/** Sphere sweep radius used on ECC_Trace_VaultCheck. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Vault")
	float VaultProbeRadiusCm = 18.0f;

	/** Duration of procedural greybox vault arc when VaultMontage is unset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Vault")
	float ProceduralVaultDurationSeconds = 0.45f;

	/** Optional MotionWarping vault montage ("VaultApex" and "VaultLand" warp targets). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Vault")
	TObjectPtr<UAnimMontage> VaultMontage = nullptr;

private:
	void TickProceduralVault();
	void FinishVaultAbility();

	FTimerHandle VaultStepTimerHandle;
	FVector CachedStartLocation = FVector::ZeroVector;
	FVector CachedApexLocation = FVector::ZeroVector;
	FVector CachedLandingLocation = FVector::ZeroVector;
	float ElapsedVaultTime = 0.0f;
};
