// Copyright Frontier1755. All Rights Reserved.

#include "Animation/Notifies/AnimNotifyState_MeleeHitTrace.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Combat/FrontierBallisticsComponent.h"
#include "Combat/FrontierCombatTypes.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponActor.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "Frontier1755.h"
#include "GameFramework/Character.h"
#include "Kismet/KismetSystemLibrary.h"
#include "NiagaraFunctionLibrary.h"

FString UAnimNotifyState_MeleeHitTrace::GetNotifyName_Implementation() const
{
	return TEXT("Frontier Melee Hit Trace");
}

void UAnimNotifyState_MeleeHitTrace::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (MeshComp)
	{
		TSet<TWeakObjectPtr<AActor>>& HitActorsThisWindow = HitActorsByMesh.FindOrAdd(MeshComp);
		HitActorsThisWindow.Empty();
	}
}

void UAnimNotifyState_MeleeHitTrace::NotifyTick(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float FrameDeltaTime,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);

	if (!MeshComp)
	{
		return;
	}

	AActor* AttackerActor = MeshComp->GetOwner();
	if (!AttackerActor)
	{
		return;
	}

	TSet<TWeakObjectPtr<AActor>>& HitActorsThisWindow = HitActorsByMesh.FindOrAdd(MeshComp);
	PerformSweepAndResolveHits(
		AttackerActor,
		HitActorsThisWindow,
		TraceRadiusCm,
		DamageScale,
		ParrySparkVFX,
		AttackerDeflectMontage);
}

void UAnimNotifyState_MeleeHitTrace::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	if (MeshComp)
	{
		HitActorsByMesh.Remove(MeshComp);
	}

	Super::NotifyEnd(MeshComp, Animation, EventReference);
}

int32 UAnimNotifyState_MeleeHitTrace::PerformSweepAndResolveHits(
	AActor* AttackerActor,
	TSet<TWeakObjectPtr<AActor>>& InOutHitActorsThisWindow,
	float InTraceRadiusCm,
	float InDamageScale,
	UNiagaraSystem* OptionalParrySparkVFX,
	UAnimMontage* OptionalAttackerDeflectMontage)
{
	if (!IsValid(AttackerActor))
	{
		return 0;
	}

	FVector TraceStart = AttackerActor->GetActorLocation() + AttackerActor->GetActorForwardVector() * 40.0f;
	FVector TraceEnd = TraceStart + AttackerActor->GetActorForwardVector() * 115.0f;

	TArray<AActor*> ActorsToIgnore;
	ActorsToIgnore.Add(AttackerActor);

	if (const UFrontierEquipmentComponent* EquipmentComp = AttackerActor->FindComponentByClass<UFrontierEquipmentComponent>())
	{
		if (const AFrontierWeaponActor* ActiveWeapon = EquipmentComp->GetActiveWeaponActor())
		{
			ActiveWeapon->GetMeleeTraceLocations(TraceStart, TraceEnd);
			ActorsToIgnore.Add(const_cast<AFrontierWeaponActor*>(ActiveWeapon));
		}
	}

	TArray<FHitResult> HitResults;
	const ETraceTypeQuery MeleeTraceQuery = UEngineTypes::ConvertToTraceType(ECC_Trace_WeaponMelee);

	UKismetSystemLibrary::SphereTraceMulti(
		AttackerActor,
		TraceStart,
		TraceEnd,
		InTraceRadiusCm,
		MeleeTraceQuery,
		false,
		ActorsToIgnore,
		EDrawDebugTrace::None,
		HitResults,
		true);

	int32 NewHitsResolved = 0;
	for (const FHitResult& Hit : HitResults)
	{
		AActor* HitActor = Hit.GetActor();
		if (!IsValid(HitActor) || HitActor == AttackerActor)
		{
			continue;
		}

		// Ignore struck weapon child actors if owned by another pawn; resolve against the owning character if applicable
		if (HitActor->IsA<AFrontierWeaponActor>() && IsValid(HitActor->GetOwner()))
		{
			HitActor = HitActor->GetOwner();
			if (HitActor == AttackerActor)
			{
				continue;
			}
		}

		if (InOutHitActorsThisWindow.Contains(HitActor))
		{
			continue;
		}

		InOutHitActorsThisWindow.Add(HitActor);

		const EFrontierMeleeHitOutcome Outcome = ResolveSingleMeleeImpact(
			AttackerActor,
			HitActor,
			Hit.ImpactPoint,
			InDamageScale,
			OptionalParrySparkVFX,
			OptionalAttackerDeflectMontage);

		++NewHitsResolved;

		// Stop remaining swing hits if the attacker's blade was parried and deflected!
		if (Outcome == EFrontierMeleeHitOutcome::Parried)
		{
			break;
		}
	}

	return NewHitsResolved;
}

EFrontierMeleeHitOutcome UAnimNotifyState_MeleeHitTrace::ResolveSingleMeleeImpact(
	AActor* AttackerActor,
	AActor* TargetActor,
	const FVector& ImpactLocation,
	float InDamageScale,
	UNiagaraSystem* OptionalParrySparkVFX,
	UAnimMontage* OptionalAttackerDeflectMontage)
{
	if (!IsValid(AttackerActor) || !IsValid(TargetActor))
	{
		return EFrontierMeleeHitOutcome::None;
	}

	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor);
	if (!TargetASC)
	{
		// Wall-clank / static world hit
		return EFrontierMeleeHitOutcome::None;
	}

	if (TargetASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
	{
		return EFrontierMeleeHitOutcome::None;
	}

	float BaseHealthDmg = 40.0f;
	float BasePostureDmg = 30.0f;
	float BlockStaminaDrain = 22.0f;
	float SteelCondition = 1.0f;

	if (const UFrontierEquipmentComponent* AttackerEquip = AttackerActor->FindComponentByClass<UFrontierEquipmentComponent>())
	{
		const FFrontierWeaponInstanceState ActiveState = AttackerEquip->GetActiveWeaponState();
		SteelCondition = ActiveState.SteelCondition;
		if (const UFrontierWeaponDataAsset* WeaponData = ActiveState.WeaponData)
		{
			BaseHealthDmg = WeaponData->BaseHealthDamage;
			BasePostureDmg = WeaponData->PostureDamage;
			BlockStaminaDrain = WeaponData->BlockStaminaCost;
		}
	}

	const float SteelPostureMult = FMath::Lerp(0.55f, 1.0f, FMath::Clamp(SteelCondition, 0.0f, 1.0f));
	const float ScaledHealthDamage = BaseHealthDmg * InDamageScale;
	const float ScaledPostureDamage = BasePostureDmg * InDamageScale * SteelPostureMult;

	const FVector TargetForward = TargetActor->GetActorForwardVector().GetSafeNormal2D();
	const FVector DirTargetToAttacker = (AttackerActor->GetActorLocation() - TargetActor->GetActorLocation()).GetSafeNormal2D();
	const float FrontalDot = FVector::DotProduct(TargetForward, DirTargetToAttacker);
	const bool bInFrontalArc = FrontalDot > FrontalParryArcMinDot;

	// 1. Parry Deflection Resolution: State.Combat.ParryWindow + frontal 140 degree arc (Dot > 0.35f)
	if (bInFrontalArc && TargetASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow))
	{
		// Target takes 0 Health/Stamina damage; Attacker takes 45.0f Posture damage
		UFrontierBallisticsComponent::ApplyCombatDamageToTarget(
			TargetActor,
			AttackerActor,
			0.0f,
			ParryAttackerPostureDamage,
			0.0f);

		if (OptionalParrySparkVFX)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				TargetActor,
				OptionalParrySparkVFX,
				ImpactLocation);
		}

		if (OptionalAttackerDeflectMontage)
		{
			if (ACharacter* AttackerChar = Cast<ACharacter>(AttackerActor))
			{
				AttackerChar->PlayAnimMontage(OptionalAttackerDeflectMontage);
			}
		}

		if (UAbilitySystemComponent* AttackerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(AttackerActor))
		{
			AttackerASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Attacking);
		}

		UE_LOG(LogFrontier1755, Log, TEXT("PARRY DEFLECTION: %s parried %s (dot=%.2f) -> 0 dmg to defender, %.1f Posture dmg to attacker."),
			*GetNameSafe(TargetActor), *GetNameSafe(AttackerActor), FrontalDot, ParryAttackerPostureDamage);

		return EFrontierMeleeHitOutcome::Parried;
	}

	// 2. Guard Block Resolution: State.Combat.Blocking in frontal arc
	if (bInFrontalArc && TargetASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking))
	{
		const float BlockedPostureDmg = ScaledPostureDamage * BlockedPostureDamageRatio;
		UFrontierBallisticsComponent::ApplyCombatDamageToTarget(
			AttackerActor,
			TargetActor,
			0.0f,
			BlockedPostureDmg,
			BlockStaminaDrain);

		UE_LOG(LogFrontier1755, Log, TEXT("BLOCKED HIT: %s blocked %s -> 0 Health, %.1f Stamina, %.1f Posture dmg."),
			*GetNameSafe(TargetActor), *GetNameSafe(AttackerActor), BlockStaminaDrain, BlockedPostureDmg);

		return EFrontierMeleeHitOutcome::Blocked;
	}

	// 3. Unblocked Direct Hit: Apply Health & Posture damage
	UFrontierBallisticsComponent::ApplyCombatDamageToTarget(
		AttackerActor,
		TargetActor,
		ScaledHealthDamage,
		ScaledPostureDamage,
		0.0f);

	UE_LOG(LogFrontier1755, Log, TEXT("MELEE HIT: %s struck %s -> %.1f Health, %.1f Posture dmg."),
		*GetNameSafe(AttackerActor), *GetNameSafe(TargetActor), ScaledHealthDamage, ScaledPostureDamage);

	return EFrontierMeleeHitOutcome::DirectHit;
}
