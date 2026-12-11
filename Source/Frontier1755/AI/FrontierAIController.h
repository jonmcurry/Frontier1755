// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "FrontierAIController.generated.h"

class AActor;

UENUM(BlueprintType)
enum class EFrontierAICombatRole : uint8
{
	Idle,
	SightObscuredSearching,
	RangedEngagement,
	MeleeRusher,
	HoldingFlankPerimeter
};

/**
 * Tactical AI Controller for Frontier1755 combatants (British Regulars, Woodland Skirmishers).
 * Evaluates line-of-sight with AFrontierSmokeVolume / Status.ObscuredBySmoke and FoliageStealth breaks,
 * coordinates melee rush tokens vs flanking perimeter hold via UFrontierCombatDirectorSubsystem,
 * and drives GAS ranged volley, staged reload, and melee abilities.
 */
UCLASS()
class FRONTIER1755_API AFrontierAIController : public AAIController
{
	GENERATED_BODY()

public:
	AFrontierAIController();

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Evaluates whether ControlledPawn currently has an unobstructed sightline to TargetActor.
	 * Immediately returns false if either actor has Status.ObscuredBySmoke, the ray intersects
	 * an AFrontierSmokeVolume, or TargetActor is crouching inside an Obj_FoliageStealth brush volume.
	 */
	UFUNCTION(BlueprintPure, Category = "Frontier|AI|Perception")
	bool HasClearSightlineToTarget(const AActor* TargetActor) const;

	/** Explicitly assigns or clears the AI's primary combat target and refreshes perception/director state. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|AI|Combat")
	void SetCombatTarget(AActor* NewTarget);

	UFUNCTION(BlueprintPure, Category = "Frontier|AI|Combat")
	AActor* GetCombatTarget() const { return CurrentCombatTarget.Get(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|AI|Combat")
	bool HasLineOfSightToCombatTarget() const { return bHasLineOfSightToTarget; }

	UFUNCTION(BlueprintPure, Category = "Frontier|AI|Combat")
	EFrontierAICombatRole GetCurrentCombatRole() const { return CurrentCombatRole; }

	UFUNCTION(BlueprintPure, Category = "Frontier|AI|Combat")
	FVector GetAssignedPerimeterLocation() const { return AssignedPerimeterLocation; }

	/** Executes one deterministic perception + CombatDirector token + GAS action evaluation step. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|AI|Combat")
	void EvaluateTacticalCombatStep(float DeltaSeconds);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Perception", meta = (ClampMin = "300.0"))
	float SightRadiusCm = 4500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Perception", meta = (ClampMin = "20.0", ClampMax = "180.0"))
	float VisionHalfAngleDegrees = 85.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Perception", meta = (ClampMin = "50.0"))
	float CloseAwarenessRadiusCm = 220.0f;

	/** Distance below which AI transitions from ranged flintlock fire to melee / bayonet engagement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Combat", meta = (ClampMin = "120.0"))
	float MeleeTransitionDistanceCm = 700.0f;

	/** Reach within which a MeleeRusher holding the director token triggers GA_MeleePrimary. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Combat", meta = (ClampMin = "80.0"))
	float MeleeStrikeRangeCm = 145.0f;

	/** When true, AI actively seeks close melee combat (requesting the CombatDirector melee token). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Combat")
	bool bPreferMeleeRush = false;

private:
	AActor* AcquireBestHostileTarget() const;
	bool AreActorsHostile(const AActor* SelfActor, const AActor* OtherActor) const;
	void SteerPawnTowardLocation(const FVector& Destination, float AcceptanceRadiusCm);

	TWeakObjectPtr<AActor> CurrentCombatTarget;
	FVector LastKnownTargetLocation = FVector::ZeroVector;
	FVector AssignedPerimeterLocation = FVector::ZeroVector;
	EFrontierAICombatRole CurrentCombatRole = EFrontierAICombatRole::Idle;
	bool bHasLineOfSightToTarget = false;
};
