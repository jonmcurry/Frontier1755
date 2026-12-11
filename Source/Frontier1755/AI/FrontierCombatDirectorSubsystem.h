// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FrontierCombatDirectorSubsystem.generated.h"

class AActor;

/**
 * World-level tactical AI combat coordinator for Frontier1755.
 * Enforces anti-mobbing melee discipline by limiting simultaneous melee rushers to
 * MaxSimultaneousMeleeTokens (default 1 active attacker token) while assigning
 * remaining flanking AI to hold evenly spaced perimeter positions around their target.
 */
UCLASS()
class FRONTIER1755_API UFrontierCombatDirectorSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 CanonicalMaxMeleeTokens = 1;
	static constexpr float CanonicalPerimeterRadiusCm = 420.0f;

	/** Registers an AI combatant pawn with the combat director. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|AI|Director")
	void RegisterCombatant(AActor* CombatantActor);

	/** Unregisters an AI combatant pawn and releases any held melee attacker token. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|AI|Director")
	void UnregisterCombatant(AActor* CombatantActor);

	/**
	 * Requests an active melee rusher token for RequesterActor.
	 * Returns true if RequesterActor already holds or is newly granted one of the MaxSimultaneousMeleeTokens (1);
	 * returns false when all tokens are occupied so RequesterActor holds the flanking perimeter instead.
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontier|AI|Director")
	bool RequestMeleeAttackToken(AActor* RequesterActor, AActor* TargetActor = nullptr);

	/** Releases any melee attack token currently held by HolderActor. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|AI|Director")
	void ReleaseMeleeAttackToken(AActor* HolderActor);

	/** Returns true if CombatantActor currently holds a valid melee attack token. */
	UFUNCTION(BlueprintPure, Category = "Frontier|AI|Director")
	bool HasMeleeAttackToken(const AActor* CombatantActor) const;

	/** Purges stale/dead/posture-broken holders and returns the current number of active melee tokens. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|AI|Director")
	int32 GetActiveMeleeTokenCount();

	/** Computes a distributed standoff position at PerimeterHoldRadiusCm around TargetActor for a waiting flanker. */
	UFUNCTION(BlueprintPure, Category = "Frontier|AI|Director")
	FVector ComputeFlankingPerimeterLocation(const AActor* FlankerActor, const AActor* TargetActor) const;

	/** Maximum simultaneous melee rushers allowed across an encounter (canonical spec: 1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Director", meta = (ClampMin = "1", ClampMax = "4"))
	int32 MaxSimultaneousMeleeTokens = CanonicalMaxMeleeTokens;

	/** Standoff radius in cm maintained by flanking AI waiting for a melee token. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Director", meta = (ClampMin = "180.0"))
	float PerimeterHoldRadiusCm = CanonicalPerimeterRadiusCm;

	/** Lease duration in seconds before an unrefreshed melee token is automatically recycled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Director", meta = (ClampMin = "0.5"))
	float TokenLeaseDurationSeconds = 4.5f;

private:
	void PruneInvalidTokenHolders();
	static bool IsCombatantEligibleForMeleeToken(const AActor* CandidateActor);
	double GetWorldTimeSeconds() const;

	TArray<TWeakObjectPtr<AActor>> RegisteredCombatants;
	TMap<TWeakObjectPtr<AActor>, double> ActiveMeleeTokenTimestamps;
};
