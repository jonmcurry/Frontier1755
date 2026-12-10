// Copyright Frontier1755. All Rights Reserved.

#include "GAS/Abilities/GA_Vault.h"

#include "AbilitySystemComponent.h"
#include "Character/FrontierCharacterBase.h"
#include "Combat/FrontierCombatTypes.h"
#include "Components/CapsuleComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "Frontier1755.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MotionWarpingComponent.h"
#include "TimerManager.h"

UGA_Vault::UGA_Vault()
{
	StartupInputTag = FrontierGameplayTags::Input_Action_JumpVault;
	AddAbilityAssetTag(FrontierGameplayTags::Input_Action_JumpVault);

	StaminaCost = 15.0f;

	ActivationOwnedTags.AddTag(FrontierGameplayTags::State_Movement_Vaulting);

	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Dodging);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Vaulting);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_PostureBroken);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Attacking);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Dead);

	CancelAbilitiesWithTag.AddTag(FrontierGameplayTags::State_Combat_Reloading);
	CancelAbilitiesWithTag.AddTag(FrontierGameplayTags::State_Combat_Aiming);
}

bool UGA_Vault::EvaluateVaultObstacle(const ACharacter* InCharacter, FVector& OutApexLocation, FVector& OutLandingLocation) const
{
	if (!InCharacter)
	{
		return false;
	}

	const UWorld* World = InCharacter->GetWorld();
	const UCapsuleComponent* Capsule = InCharacter->GetCapsuleComponent();
	if (!World || !Capsule)
	{
		return false;
	}

	const float CapsuleRadius = Capsule->GetScaledCapsuleRadius();
	const float CapsuleHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector ActorLocation = InCharacter->GetActorLocation();
	const FVector Forward = InCharacter->GetActorForwardVector().GetSafeNormal2D();
	if (Forward.IsNearlyZero())
	{
		return false;
	}

	const float FeetZ = ActorLocation.Z - CapsuleHalfHeight;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FrontierVaultProbe), false, InCharacter);

	// 1. Forward sweep on Trace_VaultCheck up to MaxVaultDistanceCm ahead of capsule front
	const FVector ForwardStart(ActorLocation.X, ActorLocation.Y, FeetZ + 50.0f);
	const FVector ForwardEnd = ForwardStart + Forward * (CapsuleRadius + MaxVaultDistanceCm);

	FHitResult ForwardHit;
	const bool bHitObstacleFront = World->SweepSingleByChannel(
		ForwardHit,
		ForwardStart,
		ForwardEnd,
		FQuat::Identity,
		ECC_Trace_VaultCheck,
		FCollisionShape::MakeSphere(VaultProbeRadiusCm),
		QueryParams);

	if (!bHitObstacleFront || !ForwardHit.bBlockingHit)
	{
		return false;
	}

	const float DistFromOrigin2D = FVector::Dist2D(ActorLocation, ForwardHit.ImpactPoint);
	const float DistFromCapsuleFront = FMath::Max(0.0f, DistFromOrigin2D - CapsuleRadius);
	if (DistFromCapsuleFront > MaxVaultDistanceCm + 1.0f)
	{
		return false;
	}

	// 2. Downward trace onto obstacle top to measure obstacle height (45..130 cm)
	const FVector TopProbeXY = ForwardHit.ImpactPoint + Forward * 20.0f;
	const FVector TopTraceStart(TopProbeXY.X, TopProbeXY.Y, FeetZ + MaxVaultHeightCm + 45.0f);
	const FVector TopTraceEnd(TopProbeXY.X, TopProbeXY.Y, FeetZ);

	FHitResult TopHit;
	const bool bHitObstacleTop = World->SweepSingleByChannel(
		TopHit,
		TopTraceStart,
		TopTraceEnd,
		FQuat::Identity,
		ECC_Trace_VaultCheck,
		FCollisionShape::MakeSphere(12.0f),
		QueryParams);

	if (!bHitObstacleTop || TopHit.bStartPenetrating)
	{
		return false;
	}

	const float ObstacleHeightCm = TopHit.ImpactPoint.Z - FeetZ;
	if (ObstacleHeightCm < MinVaultHeightCm || ObstacleHeightCm > MaxVaultHeightCm)
	{
		return false;
	}

	OutApexLocation = FVector(TopHit.ImpactPoint.X, TopHit.ImpactPoint.Y, TopHit.ImpactPoint.Z + CapsuleHalfHeight + 8.0f);

	// 3. Probe forward past obstacle depth to find far-side landing location
	bool bFoundLanding = false;
	const float DepthSteps[] = { 65.0f, 100.0f, MaxVaultDepthCm };
	for (const float StepDist : DepthSteps)
	{
		const FVector BeyondXY = ForwardHit.ImpactPoint + Forward * (StepDist + CapsuleRadius);
		const FVector LandTraceStart(BeyondXY.X, BeyondXY.Y, TopHit.ImpactPoint.Z + 25.0f);
		const FVector LandTraceEnd(BeyondXY.X, BeyondXY.Y, FeetZ - 80.0f);

		FHitResult LandHit;
		const bool bHitFarGround = World->LineTraceSingleByChannel(
			LandHit,
			LandTraceStart,
			LandTraceEnd,
			ECC_Trace_VaultCheck,
			QueryParams);

		if (!bHitFarGround)
		{
			OutLandingLocation = FVector(BeyondXY.X, BeyondXY.Y, ActorLocation.Z);
			bFoundLanding = true;
			break;
		}

		if (!LandHit.bStartPenetrating && LandHit.ImpactPoint.Z <= TopHit.ImpactPoint.Z - 25.0f)
		{
			OutLandingLocation = FVector(BeyondXY.X, BeyondXY.Y, LandHit.ImpactPoint.Z + CapsuleHalfHeight + 2.0f);
			bFoundLanding = true;
			break;
		}
	}

	return bFoundLanding;
}

bool UGA_Vault::CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const ACharacter* AvatarCharacter = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!AvatarCharacter)
	{
		return false;
	}

	FVector ApexLoc = FVector::ZeroVector;
	FVector LandLoc = FVector::ZeroVector;
	return EvaluateVaultObstacle(AvatarCharacter, ApexLoc, LandLoc);
}

void UGA_Vault::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ACharacter* AvatarCharacter = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!AvatarCharacter || !EvaluateVaultObstacle(AvatarCharacter, CachedApexLocation, CachedLandingLocation))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (AFrontierCharacterBase* FrontierChar = Cast<AFrontierCharacterBase>(AvatarCharacter))
	{
		FrontierChar->SetAiming(false);

		if (UMotionWarpingComponent* MotionWarp = FrontierChar->GetMotionWarpingComponent())
		{
			const FRotator FacingRot = AvatarCharacter->GetActorRotation();
			MotionWarp->AddOrUpdateWarpTargetFromLocationAndRotation(TEXT("VaultApex"), CachedApexLocation, FacingRot);
			MotionWarp->AddOrUpdateWarpTargetFromLocationAndRotation(TEXT("VaultLand"), CachedLandingLocation, FacingRot);
		}
	}

	if (ActorInfo->AbilitySystemComponent.IsValid())
	{
		UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
		if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Aiming))
		{
			ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Aiming);
		}
		if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading))
		{
			ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Reloading);
		}
	}

	UE_LOG(LogFrontier1755, Log, TEXT("GA_Vault activated on %s | Apex=%s | Land=%s"),
		*GetNameSafe(AvatarCharacter),
		*CachedApexLocation.ToCompactString(),
		*CachedLandingLocation.ToCompactString());

	if (VaultMontage)
	{
		const float MontageDuration = AvatarCharacter->PlayAnimMontage(VaultMontage);
		if (MontageDuration > 0.0f)
		{
			if (UWorld* World = AvatarCharacter->GetWorld())
			{
				World->GetTimerManager().SetTimer(
					VaultStepTimerHandle,
					this,
					&UGA_Vault::FinishVaultAbility,
					MontageDuration,
					false);
			}
			return;
		}
	}

	// Procedural greybox traversal arc when no VaultMontage asset is assigned yet
	CachedStartLocation = AvatarCharacter->GetActorLocation();
	ElapsedVaultTime = 0.0f;

	if (UCharacterMovementComponent* MoveComp = AvatarCharacter->GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
		MoveComp->SetMovementMode(MOVE_Flying);
	}

	if (UCapsuleComponent* Capsule = AvatarCharacter->GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
		Capsule->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
	}

	if (UWorld* World = AvatarCharacter->GetWorld())
	{
		World->GetTimerManager().SetTimer(
			VaultStepTimerHandle,
			this,
			&UGA_Vault::TickProceduralVault,
			0.016f,
			true);
	}
	else
	{
		FinishVaultAbility();
	}
}

void UGA_Vault::TickProceduralVault()
{
	ACharacter* AvatarCharacter = CurrentActorInfo ? Cast<ACharacter>(CurrentActorInfo->AvatarActor.Get()) : nullptr;
	if (!AvatarCharacter)
	{
		FinishVaultAbility();
		return;
	}

	ElapsedVaultTime += 0.016f;
	const float Duration = FMath::Max(ProceduralVaultDurationSeconds, 0.05f);
	const float Alpha = FMath::Clamp(ElapsedVaultTime / Duration, 0.0f, 1.0f);

	// Two-segment smooth Bezier arc through CachedApexLocation to CachedLandingLocation
	const FVector MidA = FMath::Lerp(CachedStartLocation, CachedApexLocation, Alpha);
	const FVector MidB = FMath::Lerp(CachedApexLocation, CachedLandingLocation, Alpha);
	const FVector NewLocation = FMath::Lerp(MidA, MidB, Alpha);

	AvatarCharacter->SetActorLocation(NewLocation, false, nullptr, ETeleportType::TeleportPhysics);

	if (Alpha >= 1.0f)
	{
		FinishVaultAbility();
	}
}

void UGA_Vault::FinishVaultAbility()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_Vault::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (ActorInfo && ActorInfo->AvatarActor.IsValid())
	{
		if (UWorld* World = ActorInfo->AvatarActor->GetWorld())
		{
			World->GetTimerManager().ClearTimer(VaultStepTimerHandle);
		}

		if (ACharacter* AvatarCharacter = Cast<ACharacter>(ActorInfo->AvatarActor.Get()))
		{
			if (UCapsuleComponent* Capsule = AvatarCharacter->GetCapsuleComponent())
			{
				Capsule->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
				Capsule->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
			}

			if (UCharacterMovementComponent* MoveComp = AvatarCharacter->GetCharacterMovement())
			{
				if (MoveComp->MovementMode == MOVE_Flying)
				{
					MoveComp->SetMovementMode(MOVE_Walking);
				}
			}
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
