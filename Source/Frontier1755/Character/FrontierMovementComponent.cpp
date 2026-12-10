// Copyright Frontier1755. All Rights Reserved.

#include "Character/FrontierMovementComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Core/FrontierGameplayTags.h"
#include "GameFramework/Character.h"

UFrontierMovementComponent::UFrontierMovementComponent()
{
	NavAgentProps.bCanCrouch = true;
	bOrientRotationToMovement = true;
	bUseControllerDesiredRotation = false;
	RotationRate = FreeLookRotationRate;
	MaxWalkSpeed = BaseWalkSpeed;
	MaxWalkSpeedCrouched = CrouchWalkSpeed;
}

float UFrontierMovementComponent::GetMaxSpeed() const
{
	const AActor* OwnerActor = GetOwner();
	const UAbilitySystemComponent* OwnerASC = OwnerActor ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor) : nullptr;

	if (OwnerASC)
	{
		if (OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead) ||
			OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken))
		{
			return 0.0f;
		}
	}

	if (MovementMode != MOVE_Walking && MovementMode != MOVE_NavWalking)
	{
		return Super::GetMaxSpeed();
	}

	if (IsCrouching())
	{
		return CrouchWalkSpeed;
	}

	const bool bAimingOrBlocking = bIsInStrafeMode ||
		(OwnerASC && (OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Aiming) ||
		              OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking)));
	if (bAimingOrBlocking)
	{
		return AimWalkSpeed;
	}

	const bool bSprinting = bSprintRequested ||
		(OwnerASC && OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Sprinting));
	if (bSprinting)
	{
		const bool bReloadingWithoutRunningLoad = OwnerASC &&
			OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading) &&
			!OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::Tech_RunningLoad);

		if (!bReloadingWithoutRunningLoad)
		{
			return SprintWalkSpeed;
		}
	}

	return BaseWalkSpeed;
}

void UFrontierMovementComponent::SetStrafeMode(bool bEnable8WayStrafe)
{
	bIsInStrafeMode = bEnable8WayStrafe;
	bOrientRotationToMovement = !bEnable8WayStrafe;
	bUseControllerDesiredRotation = bEnable8WayStrafe;
	RotationRate = bEnable8WayStrafe ? StrafeRotationRate : FreeLookRotationRate;
}

void UFrontierMovementComponent::SetSprintRequested(bool bNewSprintRequested)
{
	bSprintRequested = bNewSprintRequested;
}

float UFrontierMovementComponent::CalculateStrafeDirectionDegrees() const
{
	const AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return 0.0f;
	}

	FVector HorizontalVelocity = Velocity;
	HorizontalVelocity.Z = 0.0f;
	if (HorizontalVelocity.SizeSquared2D() < KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}

	const FVector VelocityDir = HorizontalVelocity.GetSafeNormal2D();
	FVector ForwardDir = OwnerActor->GetActorForwardVector();
	ForwardDir.Z = 0.0f;
	ForwardDir = ForwardDir.GetSafeNormal2D();

	const float ForwardDot = FVector::DotProduct(ForwardDir, VelocityDir);
	const FVector Cross = FVector::CrossProduct(ForwardDir, VelocityDir);
	const float AngleRadians = FMath::Atan2(Cross.Z, ForwardDot);
	return FMath::RadiansToDegrees(AngleRadians);
}
