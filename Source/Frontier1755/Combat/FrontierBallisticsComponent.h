// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
#include "FrontierBallisticsComponent.generated.h"

class AFrontierSmokeVolume;
class UFrontierWeaponDataAsset;
class UGameplayEffect;

USTRUCT(BlueprintType)
struct FRONTIER1755_API FFrontierBallisticShotResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Ballistics")
	bool bMisfired = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Ballistics")
	bool bBlockingHit = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Ballistics")
	FHitResult HitResult;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Ballistics")
	float AppliedHealthDamage = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Ballistics")
	float AppliedPostureDamage = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Ballistics")
	TObjectPtr<AFrontierSmokeVolume> SpawnedSmokeVolume = nullptr;
};

/**
 * Handles flintlock/bow ranged ballistics on ECC_Trace_Ballistics (passing through Obj_FoliageStealth),
 * damp-powder misfire checks, AimSwayMult cone spread, distance damage falloff, and 350 cm gunsmoke spawning.
 */
UCLASS(ClassGroup = (Frontier), meta = (BlueprintSpawnableComponent))
class FRONTIER1755_API UFrontierBallisticsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFrontierBallisticsComponent();

	/** Executes a ranged shot for the owner's currently equipped weapon (or explicit InWeaponData). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Ballistics")
	FFrontierBallisticShotResult ExecuteRangedShot(UFrontierWeaponDataAsset* OptionalOverrideWeapon = nullptr);

	/** Computes effective misfire probability [0..0.95] from BaseMisfireChance and PowderDampness. */
	UFUNCTION(BlueprintPure, Category = "Frontier|Ballistics")
	float CalculateMisfireProbability(const UFrontierWeaponDataAsset* InWeaponData, float InPowderDampness) const;

	/** Computes effective half-angle spread in degrees scaled by AttributeSet->AimSwayMult and hipfire penalty. */
	UFUNCTION(BlueprintPure, Category = "Frontier|Ballistics")
	float CalculateEffectiveSpreadDegrees(const UFrontierWeaponDataAsset* InWeaponData) const;

	/** Helper that applies Health, Posture, and/or Stamina damage via configured GE or runtime transient Instant GE. */
	static void ApplyCombatDamageToTarget(
		AActor* SourceActor,
		AActor* TargetActor,
		float InHealthDamage,
		float InPostureDamage,
		float InStaminaDamage = 0.0f,
		TSubclassOf<UGameplayEffect> OptionalHealthGE = nullptr,
		TSubclassOf<UGameplayEffect> OptionalPostureGE = nullptr);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Ballistics")
	TSubclassOf<AFrontierSmokeVolume> SmokeVolumeClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Ballistics")
	float GunsmokeRadiusCm = 350.0f;

	/** Additional misfire probability added at PowderDampness == 1.0 (soaked pan powder). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Ballistics", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SoakedPowderMisfireBonus = 0.65f;

	/** Spread multiplier applied when firing from the hip without State.Combat.Aiming. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Ballistics", meta = (ClampMin = "1.0"))
	float HipfireSpreadMultiplier = 2.75f;

	/** Minimum damage ratio preserved at maximum ballistic trace distance (2x EffectiveRangeCm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Ballistics", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MinFalloffDamageRatio = 0.40f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Effects")
	TSubclassOf<UGameplayEffect> HealthDamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Effects")
	TSubclassOf<UGameplayEffect> PostureDamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Effects")
	TSubclassOf<UGameplayEffect> StaminaCostEffectClass;

private:
	void ResolveAimRay(FVector& OutOrigin, FVector& OutDirection) const;
	FVector ResolveMuzzleSpawnLocation() const;
};
