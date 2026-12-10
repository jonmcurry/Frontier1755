// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "FrontierMovementComponent.generated.h"

/**
 * Custom CharacterMovementComponent supporting free exploration orientation,
 * 8-way combat/aiming strafe locomotion, sprint gating, and GAS state speed scaling.
 */
UCLASS()
class FRONTIER1755_API UFrontierMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UFrontierMovementComponent();

	virtual float GetMaxSpeed() const override;

	/** Switches between 8-way controller-aligned strafe (true) and velocity-oriented free look (false). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void SetStrafeMode(bool bEnable8WayStrafe);

	UFUNCTION(BlueprintPure, Category = "Frontier|Movement")
	bool IsInStrafeMode() const { return bIsInStrafeMode; }

	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void SetSprintRequested(bool bNewSprintRequested);

	UFUNCTION(BlueprintPure, Category = "Frontier|Movement")
	bool IsSprintRequested() const { return bSprintRequested; }

	/** Returns signed horizontal movement angle [-180, 180] relative to character facing for 8-way strafe blendspaces. */
	UFUNCTION(BlueprintPure, Category = "Frontier|Movement")
	float CalculateStrafeDirectionDegrees() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Movement")
	float BaseWalkSpeed = 450.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Movement")
	float SprintWalkSpeed = 650.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Movement")
	float AimWalkSpeed = 280.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Movement")
	float CrouchWalkSpeed = 240.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Movement")
	FRotator FreeLookRotationRate = FRotator(0.0f, 540.0f, 0.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Movement")
	FRotator StrafeRotationRate = FRotator(0.0f, 720.0f, 0.0f);

private:
	bool bIsInStrafeMode = false;
	bool bSprintRequested = false;
};
