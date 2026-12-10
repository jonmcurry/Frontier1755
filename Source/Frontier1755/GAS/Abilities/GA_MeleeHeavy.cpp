// Copyright Frontier1755. All Rights Reserved.

#include "GAS/Abilities/GA_MeleeHeavy.h"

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
#include "TimerManager.h"

UGA_MeleeHeavy::UGA_MeleeHeavy()
{
	StartupInputTag = FrontierGameplayTags::Input_Action_Heavy;
	AddAbilityAssetTag(FrontierGameplayTags::Input_Action_Heavy);

	StaminaCost = 28.0f;

	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Dodging);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Vaulting);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Reloading);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_PostureBroken);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Recovery);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Attacking);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Dead);
}

bool UGA_MeleeHeavy::MatchesCancelAbilityTags(const FGameplayTagContainer& CancelTags) const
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

bool UGA_MeleeHeavy::CanActivateAbility(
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

	const UFrontierEquipmentComponent* EquipmentComp = ActorInfo->AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>();
	if (!EquipmentComp)
	{
		return false;
	}

	const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData();
	if (!WeaponData)
	{
		return false;
	}

	const bool bIsMeleeWeapon = !WeaponData->bIsFirearm && (WeaponData->Category != EFrontierWeaponCategory::Bow);
	if (!bIsMeleeWeapon)
	{
		return false;
	}

	// Yield Input.Action.Heavy to UGA_IaijutsuDraw when holding a sheathed Blade
	const UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	const bool bIsSheathedBlade = (WeaponData->Category == EFrontierWeaponCategory::Blade) &&
		(ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Weapon_Sheathed) || !EquipmentComp->IsWeaponDrawn());
	if (bIsSheathedBlade)
	{
		return false;
	}

	return true;
}

void UGA_MeleeHeavy::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	AActor* AvatarActor = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UAbilitySystemComponent* ASC = (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid()) ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	UFrontierEquipmentComponent* EquipmentComp = AvatarActor ? AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>() : nullptr;

	if (!AvatarActor || !ASC || !EquipmentComp || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (AFrontierCharacterBase* FrontierChar = Cast<AFrontierCharacterBase>(AvatarActor))
	{
		FrontierChar->SetAiming(false);
		FrontierChar->StopSprinting();
	}

	if (!EquipmentComp->IsWeaponDrawn())
	{
		EquipmentComp->DrawActiveWeapon();
	}

	HitActorsThisSwing.Empty();

	if (!ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking))
	{
		ASC->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_Attacking);
	}
	bOwnsAttackingTag = true;
	bOwnsRecoveryTag = false;

	const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData();
	float ActiveSwingDuration = FMath::Max(ProceduralActiveSwingSeconds, 0.05f);
	bUsingProceduralSweep = true;

	if (WeaponData && WeaponData->HeavyActionMontage)
	{
		if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
		{
			const float MontageLen = AvatarCharacter->PlayAnimMontage(WeaponData->HeavyActionMontage);
			if (MontageLen > 0.0f)
			{
				bUsingProceduralSweep = false;
				ActiveSwingDuration = FMath::Max(MontageLen * 0.60f, 0.10f);
			}
		}
	}

	UE_LOG(LogFrontier1755, Log, TEXT("GA_MeleeHeavy activated on %s | DamageScale=%.2f | Procedural=%d"),
		*GetNameSafe(AvatarActor),
		HeavyDamageScale,
		bUsingProceduralSweep ? 1 : 0);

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
				&UGA_MeleeHeavy::TickProceduralSweep,
				0.025f,
				true);
		}

		World->GetTimerManager().SetTimer(
			PhaseTransitionTimerHandle,
			this,
			&UGA_MeleeHeavy::EnterRecoveryPhase,
			ActiveSwingDuration,
			false);
	}
	else
	{
		EnterRecoveryPhase();
		FinishHeavySwing();
	}
}

void UGA_MeleeHeavy::TickProceduralSweep()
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
		HeavyDamageScale);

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

void UGA_MeleeHeavy::EnterRecoveryPhase()
{
	AActor* AvatarActor = CurrentActorInfo ? CurrentActorInfo->AvatarActor.Get() : nullptr;
	UAbilitySystemComponent* ASC = (CurrentActorInfo && CurrentActorInfo->AbilitySystemComponent.IsValid())
		? CurrentActorInfo->AbilitySystemComponent.Get()
		: nullptr;

	if (!AvatarActor || !ASC)
	{
		FinishHeavySwing();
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
			&UGA_MeleeHeavy::FinishHeavySwing,
			FMath::Max(ProceduralRecoverySeconds, 0.05f),
			false);
	}
	else
	{
		FinishHeavySwing();
	}
}

void UGA_MeleeHeavy::FinishHeavySwing()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_MeleeHeavy::ClearCombatStateTags(UAbilitySystemComponent* InASC)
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

void UGA_MeleeHeavy::EndAbility(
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
			World->GetTimerManager().ClearTimer(SweepTickTimerHandle);
			World->GetTimerManager().ClearTimer(PhaseTransitionTimerHandle);
		}

		if (bWasCancelled)
		{
			if (const UFrontierEquipmentComponent* EquipmentComp = AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>())
			{
				if (const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData())
				{
					if (WeaponData->HeavyActionMontage)
					{
						if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
						{
							AvatarCharacter->StopAnimMontage(WeaponData->HeavyActionMontage);
						}
					}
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
