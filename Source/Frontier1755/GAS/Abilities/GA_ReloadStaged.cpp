// Copyright Frontier1755. All Rights Reserved.

#include "GAS/Abilities/GA_ReloadStaged.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "Frontier1755.h"
#include "GAS/FrontierAttributeSet.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

UGA_ReloadStaged::UGA_ReloadStaged()
{
	StartupInputTag = FrontierGameplayTags::Input_Action_Reload;
	AddAbilityAssetTag(FrontierGameplayTags::Input_Action_Reload);

	StaminaCost = 0.0f;

	ActivationOwnedTags.AddTag(FrontierGameplayTags::State_Combat_Reloading);

	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Attacking);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Dodging);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Blocking);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_PostureBroken);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Dead);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Reloading);
}

FName UGA_ReloadStaged::GetSectionNameForReloadStage(int32 InCurrentReloadStage)
{
	const int32 NextStageIndex = FMath::Clamp(InCurrentReloadStage + 1, 1, 4);
	return FName(*FString::Printf(TEXT("Reload_Stage%d"), NextStageIndex));
}

bool UGA_ReloadStaged::CanActivateAbility(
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

	// Blocked by State.Movement.Sprinting UNLESS character possesses Tech.RunningLoad
	if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Sprinting) &&
		!ASC->HasMatchingGameplayTag(FrontierGameplayTags::Tech_RunningLoad))
	{
		return false;
	}

	const UFrontierEquipmentComponent* EquipmentComp = ActorInfo->AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>();
	if (!EquipmentComp)
	{
		return false;
	}

	const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData();
	if (!WeaponData || (!WeaponData->bIsFirearm && WeaponData->Category != EFrontierWeaponCategory::Bow))
	{
		return false;
	}

	return EquipmentComp->GetCurrentReloadStage() < 4;
}

void UGA_ReloadStaged::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	AActor* AvatarActor = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UFrontierEquipmentComponent* EquipmentComp = AvatarActor ? AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>() : nullptr;
	if (!AvatarActor || !EquipmentComp || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const int32 StartingStage = EquipmentComp->GetCurrentReloadStage();
	if (StartingStage >= 4)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	LastResumedSectionName = GetSectionNameForReloadStage(StartingStage);

	float ReloadSpeedMult = 1.0f;
	if (ActorInfo->AbilitySystemComponent.IsValid())
	{
		if (const UFrontierAttributeSet* AttrSet = ActorInfo->AbilitySystemComponent->GetSet<UFrontierAttributeSet>())
		{
			ReloadSpeedMult = FMath::Max(AttrSet->GetReloadSpeedMult(), 0.1f);
		}
	}

	EquipmentComp->OnReloadStageChanged.RemoveDynamic(this, &UGA_ReloadStaged::OnEquipmentReloadStageUpdated);
	EquipmentComp->OnReloadStageChanged.AddDynamic(this, &UGA_ReloadStaged::OnEquipmentReloadStageUpdated);

	const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData();
	bool bPlayingMontage = false;

	if (WeaponData && WeaponData->ReloadMontage)
	{
		if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
		{
			const float MontageLen = AvatarCharacter->PlayAnimMontage(WeaponData->ReloadMontage, ReloadSpeedMult, LastResumedSectionName);
			if (USkeletalMeshComponent* MeshComp = AvatarCharacter->GetMesh())
			{
				if (UAnimInstance* AnimInst = MeshComp->GetAnimInstance())
				{
					AnimInst->Montage_JumpToSection(LastResumedSectionName, WeaponData->ReloadMontage);
				}
			}
			bPlayingMontage = MontageLen > 0.0f;
		}
	}

	UE_LOG(LogFrontier1755, Log, TEXT("GA_ReloadStaged activated on %s | CurrentStage=%d -> Jumping to section '%s' (SpeedMult=%.2f)"),
		*GetNameSafe(AvatarActor),
		StartingStage,
		*LastResumedSectionName.ToString(),
		ReloadSpeedMult);

	if (!bPlayingMontage)
	{
		if (UWorld* World = AvatarActor->GetWorld())
		{
			const float EffectiveStageInterval = FMath::Max(ProceduralSecondsPerStage / ReloadSpeedMult, 0.05f);
			World->GetTimerManager().SetTimer(
				ProceduralStageTimerHandle,
				this,
				&UGA_ReloadStaged::AdvanceProceduralReloadStage,
				EffectiveStageInterval,
				true);
		}
	}
}

void UGA_ReloadStaged::OnEquipmentReloadStageUpdated(EFrontierEquipmentSlot InSlot, int32 InNewStage)
{
	const AActor* AvatarActor = CurrentActorInfo ? CurrentActorInfo->AvatarActor.Get() : nullptr;
	const UFrontierEquipmentComponent* EquipmentComp = AvatarActor ? AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>() : nullptr;
	if (!EquipmentComp || InSlot != EquipmentComp->GetActiveSlot())
	{
		return;
	}

	if (InNewStage >= 4)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UGA_ReloadStaged::AdvanceProceduralReloadStage()
{
	AActor* AvatarActor = CurrentActorInfo ? CurrentActorInfo->AvatarActor.Get() : nullptr;
	UFrontierEquipmentComponent* EquipmentComp = AvatarActor ? AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>() : nullptr;
	if (!EquipmentComp)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	const int32 NextStage = FMath::Clamp(EquipmentComp->GetCurrentReloadStage() + 1, 1, 4);
	EquipmentComp->CommitReloadStage(NextStage);
}

void UGA_ReloadStaged::EndAbility(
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
			World->GetTimerManager().ClearTimer(ProceduralStageTimerHandle);
		}

		if (UFrontierEquipmentComponent* EquipmentComp = AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>())
		{
			EquipmentComp->OnReloadStageChanged.RemoveDynamic(this, &UGA_ReloadStaged::OnEquipmentReloadStageUpdated);

			if (bWasCancelled)
			{
				if (const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData())
				{
					if (WeaponData->ReloadMontage)
					{
						if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
						{
							AvatarCharacter->StopAnimMontage(WeaponData->ReloadMontage);
						}
					}
				}
			}
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
