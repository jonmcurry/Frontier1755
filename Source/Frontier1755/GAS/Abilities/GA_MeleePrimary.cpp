// Copyright Frontier1755. All Rights Reserved.

#include "GAS/Abilities/GA_MeleePrimary.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/Notifies/AnimNotifyState_MeleeHitTrace.h"
#include "Character/FrontierCharacterBase.h"
#include "Character/FrontierInputBufferComponent.h"
#include "Combat/FrontierCombatTypes.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "Frontier1755.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

UGA_MeleePrimary::UGA_MeleePrimary()
{
	StartupInputTag = FrontierGameplayTags::Input_Action_Primary;
	AddAbilityAssetTag(FrontierGameplayTags::Input_Action_Primary);

	bRetriggerInstancedAbility = true;
	StaminaCost = 12.0f;

	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Dodging);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Vaulting);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Reloading);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_PostureBroken);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Dead);
}

bool UGA_MeleePrimary::MatchesCancelAbilityTags(const FGameplayTagContainer& CancelTags) const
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

bool UGA_MeleePrimary::CanActivateAbility(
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
	const bool bInComboWindow = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow);

	// Blocked during active swing frames or recovery frames UNLESS State.Combat.ComboWindow is open
	if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking) && !bInComboWindow)
	{
		return false;
	}

	if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery) && !bInComboWindow)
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
	return bIsMeleeWeapon;
}

void UGA_MeleePrimary::ActivateAbility(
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

	UWorld* World = AvatarActor->GetWorld();
	const double CurrentWorldTime = World ? World->GetTimeSeconds() : 0.0;
	if (bHasExecutedSwing && !bLastSwingWasCancelled && (CurrentWorldTime - LastCompletedSwingWorldTime) <= static_cast<double>(ComboChainResetSeconds))
	{
		CurrentComboIndex = (CurrentComboIndex + 1) % FMath::Max(MaxComboCount, 1);
	}
	else
	{
		CurrentComboIndex = 0;
	}

	bHasExecutedSwing = true;
	bLastSwingWasCancelled = false;
	HitActorsThisSwing.Empty();

	// Ensure previous combo/recovery state tags are cleared before entering active swing frames
	if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow))
	{
		ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow);
	}
	if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery))
	{
		ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Recovery);
	}

	if (!ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking))
	{
		ASC->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_Attacking);
	}
	bOwnsAttackingTag = true;
	bOwnsRecoveryTag = false;
	bOwnsComboWindowTag = false;

	const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData();
	float ActiveSwingDuration = FMath::Max(ProceduralActiveSwingSeconds, 0.05f);
	bUsingProceduralSweep = true;

	if (WeaponData && WeaponData->PrimaryActionMontage)
	{
		if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
		{
			const FName ComboSectionName(*FString::Printf(TEXT("Combo%d"), CurrentComboIndex + 1));
			const bool bHasComboSection = WeaponData->PrimaryActionMontage->GetSectionIndex(ComboSectionName) != INDEX_NONE;
			const float MontageLen = AvatarCharacter->PlayAnimMontage(
				WeaponData->PrimaryActionMontage,
				1.0f,
				bHasComboSection ? ComboSectionName : NAME_None);

			if (MontageLen > 0.0f)
			{
				bUsingProceduralSweep = false;
				ActiveSwingDuration = FMath::Max(MontageLen * 0.55f, 0.08f);
			}
		}
	}

	UE_LOG(LogFrontier1755, Log, TEXT("GA_MeleePrimary activated on %s | ComboIndex=%d | Procedural=%d"),
		*GetNameSafe(AvatarActor),
		CurrentComboIndex,
		bUsingProceduralSweep ? 1 : 0);

	if (bUsingProceduralSweep)
	{
		// Immediate strike sweep on activation frame + continuous sweep ticks across active swing frames
		TickProceduralSweep();
		if (!IsActive() || !bOwnsAttackingTag)
		{
			return;
		}
	}

	if (World)
	{
		if (bUsingProceduralSweep)
		{
			World->GetTimerManager().SetTimer(
				SweepTickTimerHandle,
				this,
				&UGA_MeleePrimary::TickProceduralSweep,
				0.025f,
				true);
		}

		World->GetTimerManager().SetTimer(
			PhaseTransitionTimerHandle,
			this,
			&UGA_MeleePrimary::EnterRecoveryPhase,
			ActiveSwingDuration,
			false);
	}
	else
	{
		EnterRecoveryPhase();
		FinishMeleeSwing();
	}
}

void UGA_MeleePrimary::TickProceduralSweep()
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
		PrimaryDamageScale);

	// If parried, ResolveSingleMeleeImpact removed State.Combat.Attacking (or triggered PostureBroken)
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

void UGA_MeleePrimary::EnterRecoveryPhase()
{
	AActor* AvatarActor = CurrentActorInfo ? CurrentActorInfo->AvatarActor.Get() : nullptr;
	UAbilitySystemComponent* ASC = (CurrentActorInfo && CurrentActorInfo->AbilitySystemComponent.IsValid())
		? CurrentActorInfo->AbilitySystemComponent.Get()
		: nullptr;

	if (!AvatarActor || !ASC)
	{
		FinishMeleeSwing();
		return;
	}

	UWorld* World = AvatarActor->GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(SweepTickTimerHandle);
		World->GetTimerManager().ClearTimer(PhaseTransitionTimerHandle);
		LastCompletedSwingWorldTime = World->GetTimeSeconds();
	}

	const bool bWasParryDeflected = !bOwnsAttackingTag;

	// Enter Recovery BEFORE removing Attacking so Frame-1 InputBuffer flushes see State.Combat.Recovery
	if (!ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery))
	{
		ASC->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_Recovery);
	}
	bOwnsRecoveryTag = true;

	// Open ComboWindow in procedural mode (unless the blade was deflected by a parry)
	if (bUsingProceduralSweep && !bWasParryDeflected)
	{
		if (!ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow))
		{
			ASC->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow);
		}
		bOwnsComboWindowTag = true;
	}

	// Removing Attacking fires UFrontierInputBufferComponent::OnAttackingTagChanged(0) synchronously
	if (bOwnsAttackingTag)
	{
		bOwnsAttackingTag = false;
		if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking))
		{
			ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Attacking);
		}
	}

	// An InputBuffer flush (e.g., combo chain or GA_Dodge / GA_ParryBlock recovery-cancel) may have already ended this instance
	if (!IsActive())
	{
		return;
	}

	if (World)
	{
		const float RecoveryDuration = FMath::Max(ProceduralRecoverySeconds, 0.05f);
		if (bOwnsComboWindowTag)
		{
			const float ComboDuration = FMath::Clamp(ProceduralComboWindowSeconds, 0.03f, RecoveryDuration);
			World->GetTimerManager().SetTimer(
				ComboWindowCloseTimerHandle,
				this,
				&UGA_MeleePrimary::CloseProceduralComboWindow,
				ComboDuration,
				false);
		}

		World->GetTimerManager().SetTimer(
			PhaseTransitionTimerHandle,
			this,
			&UGA_MeleePrimary::FinishMeleeSwing,
			RecoveryDuration,
			false);
	}
	else
	{
		FinishMeleeSwing();
	}
}

void UGA_MeleePrimary::CloseProceduralComboWindow()
{
	if (!bOwnsComboWindowTag)
	{
		return;
	}

	bOwnsComboWindowTag = false;
	if (CurrentActorInfo && CurrentActorInfo->AbilitySystemComponent.IsValid())
	{
		UAbilitySystemComponent* ASC = CurrentActorInfo->AbilitySystemComponent.Get();
		if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow))
		{
			ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow);
		}
	}
}

void UGA_MeleePrimary::FinishMeleeSwing()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_MeleePrimary::ClearCombatStateTags(UAbilitySystemComponent* InASC)
{
	if (!InASC)
	{
		bOwnsAttackingTag = false;
		bOwnsComboWindowTag = false;
		bOwnsRecoveryTag = false;
		return;
	}

	if (bOwnsComboWindowTag)
	{
		bOwnsComboWindowTag = false;
		if (InASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow))
		{
			InASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow);
		}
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

void UGA_MeleePrimary::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	bLastSwingWasCancelled = bWasCancelled;

	if (ActorInfo && ActorInfo->AvatarActor.IsValid())
	{
		AActor* AvatarActor = ActorInfo->AvatarActor.Get();
		if (UWorld* World = AvatarActor->GetWorld())
		{
			World->GetTimerManager().ClearTimer(SweepTickTimerHandle);
			World->GetTimerManager().ClearTimer(PhaseTransitionTimerHandle);
			World->GetTimerManager().ClearTimer(ComboWindowCloseTimerHandle);
			if (!bWasCancelled)
			{
				LastCompletedSwingWorldTime = World->GetTimeSeconds();
			}
		}

		if (bWasCancelled)
		{
			if (const UFrontierEquipmentComponent* EquipmentComp = AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>())
			{
				if (const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData())
				{
					if (WeaponData->PrimaryActionMontage)
					{
						if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
						{
							AvatarCharacter->StopAnimMontage(WeaponData->PrimaryActionMontage);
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
