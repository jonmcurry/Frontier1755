// Copyright Frontier1755. All Rights Reserved.

#include "GAS/Abilities/GA_FireRanged.h"

#include "Combat/FrontierBallisticsComponent.h"
#include "Combat/FrontierCombatTypes.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Core/FrontierGameplayTags.h"
#include "GameFramework/Character.h"

UGA_FireRanged::UGA_FireRanged()
{
	StartupInputTag = FrontierGameplayTags::Input_Action_Primary;
	AddAbilityAssetTag(FrontierGameplayTags::Input_Action_Primary);

	StaminaCost = 0.0f;

	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Reloading);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Dodging);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_PostureBroken);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Dead);
}

bool UGA_FireRanged::CanActivateAbility(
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

	const AActor* AvatarActor = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	if (!AvatarActor)
	{
		return false;
	}

	const UFrontierEquipmentComponent* EquipmentComp = AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>();
	if (!EquipmentComp || !EquipmentComp->IsActiveWeaponReadyToFire())
	{
		return false;
	}

	const UFrontierWeaponDataAsset* WeaponData = EquipmentComp->GetActiveWeaponData();
	if (!WeaponData)
	{
		return false;
	}

	const bool bIsRangedWeapon = WeaponData->bIsFirearm || WeaponData->Category == EFrontierWeaponCategory::Bow;
	return bIsRangedWeapon;
}

void UGA_FireRanged::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	AActor* AvatarActor = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	if (!AvatarActor || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UFrontierEquipmentComponent* EquipmentComp = AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>();
	UFrontierBallisticsComponent* BallisticsComp = AvatarActor->FindComponentByClass<UFrontierBallisticsComponent>();
	UFrontierWeaponDataAsset* WeaponData = EquipmentComp ? EquipmentComp->GetActiveWeaponData() : nullptr;

	if (!BallisticsComp || !WeaponData)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const FFrontierBallisticShotResult ShotResult = BallisticsComp->ExecuteRangedShot(WeaponData);

	if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
	{
		if (ShotResult.bMisfired)
		{
			if (WeaponData->ReloadMontage)
			{
				AvatarCharacter->PlayAnimMontage(WeaponData->ReloadMontage, 1.0f, FName(TEXT("Misfire_Recover")));
			}
		}
		else if (WeaponData->PrimaryActionMontage)
		{
			AvatarCharacter->PlayAnimMontage(WeaponData->PrimaryActionMontage);
		}
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
