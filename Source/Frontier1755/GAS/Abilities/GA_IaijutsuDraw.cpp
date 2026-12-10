// Copyright Frontier1755. All Rights Reserved.

#include "GAS/Abilities/GA_IaijutsuDraw.h"

#include "AbilitySystemComponent.h"
#include "Animation/Notifies/AnimNotifyState_MeleeHitTrace.h"
#include "Character/FrontierCharacterBase.h"
#include "Combat/FrontierCombatTypes.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "Frontier1755.h"
#include "GameFramework/Character.h"
#include "MotionWarpingComponent.h"
#include "TimerManager.h"

UGA_IaijutsuDraw::UGA_IaijutsuDraw()
{
	StartupInputTag = FrontierGameplayTags::Input_Action_Heavy;
	AddAbilityAssetTag(FrontierGameplayTags::Input_Action_Heavy);

	StaminaCost = 32.0f;

	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Dodging);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Vaulting);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_PostureBroken);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Attacking);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Reloading);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Dead);
}

bool UGA_IaijutsuDraw::MatchesCancelAbilityTags(const FGameplayTagContainer& CancelTags) const
{
	if (Super::MatchesCancelAbilityTags(CancelTags))
	{
		return true;
	}

	if (bOwnsRecoveryTag && CancelTags.HasTag(FrontierGameplayTags::State_Combat_Recovery))
	{
		return true;
	}

	return false;
}

bool UGA_IaijutsuDraw::CanActivateAbility(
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

	if (!ActorInfo || !ActorInfo->AvatarActor.IsValid() || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		return false;
	}

	const UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	if (bRequireIaijutsuTechniqueTag && !ASC->HasMatchingGameplayTag(FrontierGameplayTags::Tech_IaijutsuDraw))
	{
		return false;
	}

	const UFrontierEquipmentComponent* EquipmentComp = ActorInfo->AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>();
	if (!EquipmentComp)
	{
		return false;
	}

	const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData();
	if (!WeaponData || WeaponData->Category != EFrontierWeaponCategory::Blade)
	{
		return false;
	}

	const bool bIsSheathed = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Weapon_Sheathed) || !EquipmentComp->IsWeaponDrawn();
	return bIsSheathed;
}

void UGA_IaijutsuDraw::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	AActor* AvatarActor = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UFrontierEquipmentComponent* EquipmentComp = AvatarActor ? AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>() : nullptr;
	if (!AvatarActor || !EquipmentComp)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (AFrontierCharacterBase* FrontierChar = Cast<AFrontierCharacterBase>(AvatarActor))
	{
		FrontierChar->SetAiming(false);
		FrontierChar->StopSprinting();
	}

	bHoldCompleted = false;
	bOwnsAttackingTag = false;
	bOwnsRecoveryTag = false;
	HitActorsThisSwing.Empty();

	// SteelCondition (0.0..1.0) scales draw speed (0.75x rusted -> 1.25x oiled/razor sharp)
	const float SteelCondition = FMath::Clamp(EquipmentComp->GetActiveWeaponState().SteelCondition, 0.0f, 1.0f);
	const float DrawSpeedMult = FMath::Lerp(0.75f, 1.25f, SteelCondition);
	const float EffectiveHoldDuration = FMath::Max(HoldChargeDurationSeconds / DrawSpeedMult, 0.04f);

	UE_LOG(LogFrontier1755, Log, TEXT("GA_IaijutsuDraw stance entered on %s | HoldCharge=%.3fs (SteelCondition=%.2f)"),
		*GetNameSafe(AvatarActor),
		EffectiveHoldDuration,
		SteelCondition);

	if (UWorld* World = AvatarActor->GetWorld())
	{
		World->GetTimerManager().SetTimer(
			HoldChargeTimerHandle,
			this,
			&UGA_IaijutsuDraw::ExecuteIaijutsuSlash,
			EffectiveHoldDuration,
			false);
	}
	else
	{
		ExecuteIaijutsuSlash();
	}
}

void UGA_IaijutsuDraw::OnInputTagReleased()
{
	// Releasing Heavy before completing the sheathed stance cancels the draw without spending 32 Stamina
	if (!bHoldCompleted)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
	}
}

void UGA_IaijutsuDraw::ExecuteIaijutsuSlash()
{
	AActor* AvatarActor = CurrentActorInfo ? CurrentActorInfo->AvatarActor.Get() : nullptr;
	UAbilitySystemComponent* ASC = (CurrentActorInfo && CurrentActorInfo->AbilitySystemComponent.IsValid())
		? CurrentActorInfo->AbilitySystemComponent.Get()
		: nullptr;
	UFrontierEquipmentComponent* EquipmentComp = AvatarActor ? AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>() : nullptr;

	if (!AvatarActor || !ASC || !EquipmentComp || !CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	bHoldCompleted = true;

	// Draw blade from scabbard -> grants State.Weapon.Drawn and removes State.Weapon.Sheathed
	EquipmentComp->DrawActiveWeapon();

	CachedEffectiveDamageScale = IaijutsuDamageScale;
	if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::Tech_IaijutsuDraw))
	{
		CachedEffectiveDamageScale += MasteryTechniqueDamageBonus;
	}

	if (AFrontierCharacterBase* FrontierChar = Cast<AFrontierCharacterBase>(AvatarActor))
	{
		if (UMotionWarpingComponent* MotionWarp = FrontierChar->GetMotionWarpingComponent())
		{
			const FVector LungeTarget = AvatarActor->GetActorLocation() + AvatarActor->GetActorForwardVector() * IaijutsuLungeDistanceCm;
			MotionWarp->AddOrUpdateWarpTargetFromLocationAndRotation(
				TEXT("IaijutsuTarget"),
				LungeTarget,
				AvatarActor->GetActorRotation());
		}
	}

	if (!ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking))
	{
		ASC->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_Attacking);
	}
	bOwnsAttackingTag = true;

	const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData();
	UAnimMontage* MontageToPlay = IaijutsuMontage
		? IaijutsuMontage.Get()
		: (WeaponData ? WeaponData->HeavyActionMontage.Get() : nullptr);

	float SlashDuration = FMath::Max(ProceduralSlashDurationSeconds, 0.05f);
	bUsingProceduralSweep = true;

	if (MontageToPlay)
	{
		if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
		{
			const float MontageLen = AvatarCharacter->PlayAnimMontage(MontageToPlay);
			if (MontageLen > 0.0f)
			{
				bUsingProceduralSweep = false;
				SlashDuration = FMath::Max(MontageLen * 0.55f, 0.08f);
			}
		}
	}

	UE_LOG(LogFrontier1755, Log, TEXT("GA_IaijutsuDraw slash unleashed on %s | DamageScale=%.2f"),
		*GetNameSafe(AvatarActor),
		CachedEffectiveDamageScale);

	if (bUsingProceduralSweep)
	{
		TickProceduralSweep();
		if (!IsActive() || !bOwnsAttackingTag)
		{
			return;
		}
	}

	if (UWorld* World = AvatarActor->GetWorld())
	{
		if (bUsingProceduralSweep)
		{
			World->GetTimerManager().SetTimer(
				SweepTickTimerHandle,
				this,
				&UGA_IaijutsuDraw::TickProceduralSweep,
				0.025f,
				true);
		}

		World->GetTimerManager().SetTimer(
			PhaseTransitionTimerHandle,
			this,
			&UGA_IaijutsuDraw::EnterRecoveryPhase,
			SlashDuration,
			false);
	}
	else
	{
		EnterRecoveryPhase();
		FinishIaijutsuAbility();
	}
}

void UGA_IaijutsuDraw::TickProceduralSweep()
{
	AActor* AvatarActor = CurrentActorInfo ? CurrentActorInfo->AvatarActor.Get() : nullptr;
	UAbilitySystemComponent* ASC = (CurrentActorInfo && CurrentActorInfo->AbilitySystemComponent.IsValid())
		? CurrentActorInfo->AbilitySystemComponent.Get()
		: nullptr;

	if (!AvatarActor || !ASC || !bOwnsAttackingTag)
	{
		return;
	}

	UAnimNotifyState_MeleeHitTrace::PerformSweepAndResolveHits(
		AvatarActor,
		HitActorsThisSwing,
		MeleeTraceRadiusCm,
		CachedEffectiveDamageScale);

	if (!IsActive())
	{
		return;
	}

	if (!ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking))
	{
		bOwnsAttackingTag = false;
		EnterRecoveryPhase();
	}
}

void UGA_IaijutsuDraw::EnterRecoveryPhase()
{
	AActor* AvatarActor = CurrentActorInfo ? CurrentActorInfo->AvatarActor.Get() : nullptr;
	UAbilitySystemComponent* ASC = (CurrentActorInfo && CurrentActorInfo->AbilitySystemComponent.IsValid())
		? CurrentActorInfo->AbilitySystemComponent.Get()
		: nullptr;

	if (!AvatarActor || !ASC)
	{
		FinishIaijutsuAbility();
		return;
	}

	UWorld* World = AvatarActor->GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(SweepTickTimerHandle);
		World->GetTimerManager().ClearTimer(PhaseTransitionTimerHandle);
	}

	if (!ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery))
	{
		ASC->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_Recovery);
	}
	bOwnsRecoveryTag = true;

	if (bOwnsAttackingTag)
	{
		bOwnsAttackingTag = false;
		if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking))
		{
			ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Attacking);
		}
	}

	if (!IsActive())
	{
		return;
	}

	if (World)
	{
		World->GetTimerManager().SetTimer(
			PhaseTransitionTimerHandle,
			this,
			&UGA_IaijutsuDraw::FinishIaijutsuAbility,
			FMath::Max(ProceduralRecoverySeconds, 0.05f),
			false);
	}
	else
	{
		FinishIaijutsuAbility();
	}
}

void UGA_IaijutsuDraw::FinishIaijutsuAbility()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_IaijutsuDraw::ClearCombatStateTags(UAbilitySystemComponent* InASC)
{
	if (!InASC)
	{
		bOwnsAttackingTag = false;
		bOwnsRecoveryTag = false;
		return;
	}

	if (bOwnsAttackingTag)
	{
		bOwnsAttackingTag = false;
		if (InASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking))
		{
			InASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Attacking);
		}
	}

	if (bOwnsRecoveryTag)
	{
		bOwnsRecoveryTag = false;
		if (InASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery))
		{
			InASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Recovery);
		}
	}
}

void UGA_IaijutsuDraw::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (ActorInfo && ActorInfo->AvatarActor.IsValid())
	{
		AActor* AvatarActor = ActorInfo->AvatarActor.Get();
		if (UWorld* World = AvatarActor->GetWorld())
		{
			World->GetTimerManager().ClearTimer(HoldChargeTimerHandle);
			World->GetTimerManager().ClearTimer(SweepTickTimerHandle);
			World->GetTimerManager().ClearTimer(PhaseTransitionTimerHandle);
		}

		if (bWasCancelled && bHoldCompleted)
		{
			UAnimMontage* MontageToStop = IaijutsuMontage.Get();
			if (!MontageToStop)
			{
				if (const UFrontierEquipmentComponent* EquipmentComp = AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>())
				{
					if (const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData())
					{
						MontageToStop = WeaponData->HeavyActionMontage.Get();
					}
				}
			}

			if (MontageToStop)
			{
				if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
				{
					AvatarCharacter->StopAnimMontage(MontageToStop);
				}
			}
		}
	}

	UAbilitySystemComponent* ASC = (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
		? ActorInfo->AbilitySystemComponent.Get()
		: nullptr;
	ClearCombatStateTags(ASC);
	HitActorsThisSwing.Empty();

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
