// Copyright Frontier1755. All Rights Reserved.

#include "AI/FrontierAIController.h"

#include "AI/FrontierCombatDirectorSubsystem.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Character/FrontierCharacterBase.h"
#include "Combat/FrontierCombatTypes.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierSmokeVolume.h"
#include "Combat/FrontierWeaponActor.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GAS/FrontierAbilitySystemComponent.h"
#include "Navigation/PathFollowingComponent.h"

AFrontierAIController::AFrontierAIController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AFrontierAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (UWorld* World = GetWorld())
	{
		if (UFrontierCombatDirectorSubsystem* Director = World->GetSubsystem<UFrontierCombatDirectorSubsystem>())
		{
			Director->RegisterCombatant(InPawn);
		}
	}
}

void AFrontierAIController::OnUnPossess()
{
	APawn* PreviousPawn = GetPawn();
	if (PreviousPawn)
	{
		if (UWorld* World = GetWorld())
		{
			if (UFrontierCombatDirectorSubsystem* Director = World->GetSubsystem<UFrontierCombatDirectorSubsystem>())
			{
				Director->UnregisterCombatant(PreviousPawn);
			}
		}
	}

	CurrentCombatTarget.Reset();
	bHasLineOfSightToTarget = false;
	CurrentCombatRole = EFrontierAICombatRole::Idle;

	Super::OnUnPossess();
}

void AFrontierAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	EvaluateTacticalCombatStep(DeltaSeconds);
}

bool AFrontierAIController::HasClearSightlineToTarget(const AActor* TargetActor) const
{
	const APawn* ControlledPawn = GetPawn();
	if (!IsValid(ControlledPawn) || !IsValid(TargetActor) || ControlledPawn == TargetActor)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const UAbilitySystemComponent* SelfASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(ControlledPawn);
	if (SelfASC && SelfASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
	{
		return false;
	}

	const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor);
	if (TargetASC && TargetASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
	{
		return false;
	}

	// 1. Black-powder gunsmoke sightline break (Status.ObscuredBySmoke OR ray intersecting AFrontierSmokeVolume)
	if ((TargetASC && TargetASC->HasMatchingGameplayTag(FrontierGameplayTags::Status_ObscuredBySmoke)) ||
		(SelfASC && SelfASC->HasMatchingGameplayTag(FrontierGameplayTags::Status_ObscuredBySmoke)))
	{
		return false;
	}

	const FVector EyeLocation = ControlledPawn->GetPawnViewLocation();
	const FVector TargetLocation = TargetActor->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f);

	if (AFrontierSmokeVolume::IsSightlineObscuredBySmoke(World, EyeLocation, TargetLocation))
	{
		return false;
	}

	const float DistToTarget = FVector::Dist(EyeLocation, TargetLocation);
	if (DistToTarget > SightRadiusCm)
	{
		return false;
	}

	// 2. Woodland fern/brush concealment (crouching inside Obj_FoliageStealth volume beyond CloseAwarenessRadiusCm)
	if (DistToTarget > CloseAwarenessRadiusCm &&
		TargetASC && TargetASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Crouching))
	{
		FCollisionObjectQueryParams StealthObjectQuery;
		StealthObjectQuery.AddObjectTypesToQuery(ECC_Obj_FoliageStealth);
		FCollisionQueryParams OverlapParams(SCENE_QUERY_STAT(FrontierAIFoliageStealthCheck), false, TargetActor);

		const bool bInsideStealthFoliage = World->OverlapAnyTestByObjectType(
			TargetActor->GetActorLocation(),
			FQuat::Identity,
			StealthObjectQuery,
			FCollisionShape::MakeSphere(34.0f),
			OverlapParams);

		if (bInsideStealthFoliage)
		{
			return false;
		}
	}

	// 3. Peripheral vision cone check (360-degree close awareness within CloseAwarenessRadiusCm)
	if (DistToTarget > CloseAwarenessRadiusCm && VisionHalfAngleDegrees < 179.5f)
	{
		const FVector Forward2D = ControlledPawn->GetActorForwardVector().GetSafeNormal2D();
		const FVector DirToTarget2D = (TargetActor->GetActorLocation() - ControlledPawn->GetActorLocation()).GetSafeNormal2D();
		if (!Forward2D.IsNearlyZero() && !DirToTarget2D.IsNearlyZero())
		{
			const float MinCosAngle = FMath::Cos(FMath::DegreesToRadians(VisionHalfAngleDegrees));
			if (FVector::DotProduct(Forward2D, DirToTarget2D) < MinCosAngle)
			{
				return false;
			}
		}
	}

	// 4. World geometry occlusion trace on ECC_Visibility
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(FrontierAISightTrace), false, ControlledPawn);
	TraceParams.AddIgnoredActor(TargetActor);

	if (const UFrontierEquipmentComponent* SelfEquip = ControlledPawn->FindComponentByClass<UFrontierEquipmentComponent>())
	{
		if (const AFrontierWeaponActor* SelfWeapon = SelfEquip->GetActiveWeaponActor())
		{
			TraceParams.AddIgnoredActor(SelfWeapon);
		}
	}
	if (const UFrontierEquipmentComponent* TargetEquip = TargetActor->FindComponentByClass<UFrontierEquipmentComponent>())
	{
		if (const AFrontierWeaponActor* TargetWeapon = TargetEquip->GetActiveWeaponActor())
		{
			TraceParams.AddIgnoredActor(TargetWeapon);
		}
	}

	FHitResult BlockingHit;
	const bool bBlockedByWorld = World->LineTraceSingleByChannel(
		BlockingHit,
		EyeLocation,
		TargetLocation,
		ECC_Visibility,
		TraceParams);

	return !bBlockedByWorld;
}

void AFrontierAIController::SetCombatTarget(AActor* NewTarget)
{
	CurrentCombatTarget = NewTarget;
	if (!NewTarget)
	{
		bHasLineOfSightToTarget = false;
		CurrentCombatRole = EFrontierAICombatRole::Idle;
		ClearFocus(EAIFocusPriority::Gameplay);

		if (UWorld* World = GetWorld())
		{
			if (UFrontierCombatDirectorSubsystem* Director = World->GetSubsystem<UFrontierCombatDirectorSubsystem>())
			{
				Director->ReleaseMeleeAttackToken(GetPawn());
			}
		}
	}
}

void AFrontierAIController::EvaluateTacticalCombatStep(float DeltaSeconds)
{
	APawn* ControlledPawn = GetPawn();
	if (!IsValid(ControlledPawn))
	{
		return;
	}

	AFrontierCharacterBase* FrontierChar = Cast<AFrontierCharacterBase>(ControlledPawn);
	UFrontierAbilitySystemComponent* ASC = FrontierChar ? FrontierChar->GetFrontierAbilitySystemComponent() : nullptr;
	UFrontierEquipmentComponent* EquipComp = FrontierChar ? FrontierChar->GetEquipmentComponent() : nullptr;
	UWorld* World = GetWorld();
	UFrontierCombatDirectorSubsystem* Director = World ? World->GetSubsystem<UFrontierCombatDirectorSubsystem>() : nullptr;

	if (ASC && (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead) ||
	            ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken)))
	{
		if (Director)
		{
			Director->ReleaseMeleeAttackToken(ControlledPawn);
		}
		StopMovement();
		return;
	}

	AActor* CandidateTarget = CurrentCombatTarget.Get();
	if (!IsValid(CandidateTarget))
	{
		CandidateTarget = AcquireBestHostileTarget();
	}

	if (!IsValid(CandidateTarget))
	{
		bHasLineOfSightToTarget = false;
		CurrentCombatRole = EFrontierAICombatRole::Idle;
		if (Director)
		{
			Director->ReleaseMeleeAttackToken(ControlledPawn);
		}
		if (FrontierChar && FrontierChar->IsAiming())
		{
			FrontierChar->SetAiming(false);
		}
		return;
	}

	// Evaluate sightline (including AFrontierSmokeVolume & Status.ObscuredBySmoke break)
	if (!HasClearSightlineToTarget(CandidateTarget))
	{
		const bool bPreviouslyHadSight = bHasLineOfSightToTarget || CurrentCombatTarget.IsValid();
		bHasLineOfSightToTarget = false;
		ClearFocus(EAIFocusPriority::Gameplay);

		if (FrontierChar && FrontierChar->IsAiming())
		{
			FrontierChar->SetAiming(false);
		}

		if (Director)
		{
			Director->ReleaseMeleeAttackToken(ControlledPawn);
		}

		CurrentCombatRole = bPreviouslyHadSight
			? EFrontierAICombatRole::SightObscuredSearching
			: EFrontierAICombatRole::Idle;
		StopMovement();
		return;
	}

	CurrentCombatTarget = CandidateTarget;
	bHasLineOfSightToTarget = true;
	LastKnownTargetLocation = CandidateTarget->GetActorLocation();
	SetFocus(CandidateTarget, EAIFocusPriority::Gameplay);

	const float DistToTarget = FVector::Dist2D(ControlledPawn->GetActorLocation(), LastKnownTargetLocation);
	const UFrontierWeaponDataAsset* ActiveWeapon = EquipComp ? EquipComp->GetActiveWeaponData() : nullptr;
	const bool bHasMeleeSlot = EquipComp && EquipComp->HasWeaponInSlot(EFrontierEquipmentSlot::PrimaryMelee);
	const bool bHasLongArmSlot = EquipComp && EquipComp->HasWeaponInSlot(EFrontierEquipmentSlot::LongArm);

	const bool bWantsMelee = bPreferMeleeRush ||
		(DistToTarget <= MeleeTransitionDistanceCm && bHasMeleeSlot) ||
		(!bHasLongArmSlot && bHasMeleeSlot);

	if (bWantsMelee)
	{
		if (FrontierChar && FrontierChar->IsAiming())
		{
			FrontierChar->SetAiming(false);
		}

		if (EquipComp && bHasMeleeSlot && EquipComp->GetActiveSlot() != EFrontierEquipmentSlot::PrimaryMelee)
		{
			EquipComp->EquipSlot(EFrontierEquipmentSlot::PrimaryMelee);
		}

		const bool bGrantedMeleeToken = Director
			? Director->RequestMeleeAttackToken(ControlledPawn, CandidateTarget)
			: true;

		if (bGrantedMeleeToken)
		{
			CurrentCombatRole = EFrontierAICombatRole::MeleeRusher;
			AssignedPerimeterLocation = LastKnownTargetLocation;

			if (DistToTarget > MeleeStrikeRangeCm)
			{
				SteerPawnTowardLocation(LastKnownTargetLocation, MeleeStrikeRangeCm * 0.85f);
			}
			else
			{
				StopMovement();
				if (ASC)
				{
					ASC->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_Primary);
				}
			}
		}
		else
		{
			// Another combatant holds the 1 active melee token -> hold flanking perimeter
			CurrentCombatRole = EFrontierAICombatRole::HoldingFlankPerimeter;
			AssignedPerimeterLocation = Director
				? Director->ComputeFlankingPerimeterLocation(ControlledPawn, CandidateTarget)
				: ControlledPawn->GetActorLocation();

			SteerPawnTowardLocation(AssignedPerimeterLocation, 45.0f);
		}

		return;
	}

	// Ranged volley / staged reload engagement
	if (Director)
	{
		Director->ReleaseMeleeAttackToken(ControlledPawn);
	}

	CurrentCombatRole = EFrontierAICombatRole::RangedEngagement;
	StopMovement();

	if (EquipComp && bHasLongArmSlot && EquipComp->GetActiveSlot() != EFrontierEquipmentSlot::LongArm)
	{
		EquipComp->EquipSlot(EFrontierEquipmentSlot::LongArm);
		ActiveWeapon = EquipComp->GetActiveWeaponData();
	}

	if (ActiveWeapon && (ActiveWeapon->bIsFirearm || ActiveWeapon->Category == EFrontierWeaponCategory::Bow))
	{
		if (EquipComp && EquipComp->IsActiveWeaponReadyToFire())
		{
			if (FrontierChar)
			{
				FrontierChar->SetAiming(true);
			}
			if (ASC)
			{
				ASC->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_Primary);
			}
		}
		else
		{
			if (FrontierChar && FrontierChar->IsAiming())
			{
				FrontierChar->SetAiming(false);
			}
			if (ASC && !ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading))
			{
				ASC->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_Reload);
			}
		}
	}
}

AActor* AFrontierAIController::AcquireBestHostileTarget() const
{
	const APawn* ControlledPawn = GetPawn();
	const UWorld* World = GetWorld();
	if (!IsValid(ControlledPawn) || !World)
	{
		return nullptr;
	}

	AActor* BestTarget = nullptr;
	float BestDistSq = FMath::Square(SightRadiusCm);

	for (TActorIterator<AFrontierCharacterBase> It(World); It; ++It)
	{
		AFrontierCharacterBase* Candidate = *It;
		if (!IsValid(Candidate) || Candidate == ControlledPawn)
		{
			continue;
		}

		if (!AreActorsHostile(ControlledPawn, Candidate))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(ControlledPawn->GetActorLocation(), Candidate->GetActorLocation());
		if (DistSq <= BestDistSq && HasClearSightlineToTarget(Candidate))
		{
			BestDistSq = DistSq;
			BestTarget = Candidate;
		}
	}

	return BestTarget;
}

bool AFrontierAIController::AreActorsHostile(const AActor* SelfActor, const AActor* OtherActor) const
{
	const AFrontierCharacterBase* SelfChar = Cast<AFrontierCharacterBase>(SelfActor);
	const AFrontierCharacterBase* OtherChar = Cast<AFrontierCharacterBase>(OtherActor);
	if (!SelfChar || !OtherChar)
	{
		return false;
	}

	if (SelfChar->Faction == EFrontierFaction::Neutral || OtherChar->Faction == EFrontierFaction::Neutral)
	{
		return false;
	}

	return SelfChar->Faction != OtherChar->Faction;
}

void AFrontierAIController::SteerPawnTowardLocation(const FVector& Destination, float AcceptanceRadiusCm)
{
	APawn* ControlledPawn = GetPawn();
	if (!IsValid(ControlledPawn))
	{
		return;
	}

	const FVector Delta = Destination - ControlledPawn->GetActorLocation();
	if (Delta.SizeSquared2D() <= FMath::Square(AcceptanceRadiusCm))
	{
		StopMovement();
		return;
	}

	const EPathFollowingRequestResult::Type MoveResult = MoveToLocation(Destination, AcceptanceRadiusCm, true, true, false, true);
	if (MoveResult == EPathFollowingRequestResult::Failed)
	{
		// Direct movement input fallback when a greybox gym map has no baked NavMesh volume
		ControlledPawn->AddMovementInput(Delta.GetSafeNormal2D(), 1.0f);
	}
}
