// Copyright Frontier1755. All Rights Reserved.

#include "GAS/Abilities/GA_Dodge.h"

#include "AbilitySystemComponent.h"
#include "Character/FrontierCharacterBase.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "Frontier1755.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MotionWarpingComponent.h"
#include "TimerManager.h"

UGA_Dodge::UGA_Dodge()
{
	StartupInputTag = FrontierGameplayTags::Input_Action_Dodge;
	AddAbilityAssetTag(FrontierGameplayTags::Input_Action_Dodge);

	StaminaCost = 22.0f;
	RecoveryCancelExtraStaminaCost = 10.0f;

	CooldownGameplayTag = FrontierGameplayTags::Cooldown_Dodge;
	CooldownDurationSeconds = 0.65f;

	ActivationOwnedTags.AddTag(FrontierGameplayTags::State_Movement_Dodging);

	ActivationBlockedTags.AddTag(FrontierGameplayTags::Cooldown_Dodge);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_PostureBroken);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Vaulting);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Dodging);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Attacking);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Dead);

	CancelAbilitiesWithTag.AddTag(FrontierGameplayTags::State_Combat_Reloading);
	CancelAbilitiesWithTag.AddTag(FrontierGameplayTags::State_Combat_Recovery);
	CancelAbilitiesWithTag.AddTag(FrontierGameplayTags::State_Combat_Aiming);
}

void UGA_Dodge::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ACharacter* AvatarCharacter = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!AvatarCharacter)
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
	}

	if (ActorInfo->AbilitySystemComponent.IsValid())
	{
		UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
		if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery))
		{
			ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Recovery);
		}
		if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading))
		{
			ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Reloading);
		}
		if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Aiming))
		{
			ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Aiming);
		}
	}

	FVector DodgeDirection = AvatarCharacter->GetLastMovementInputVector();
	DodgeDirection.Z = 0.0f;
	if (DodgeDirection.SizeSquared2D() > KINDA_SMALL_NUMBER)
	{
		DodgeDirection = DodgeDirection.GetSafeNormal2D();
	}
	else
	{
		DodgeDirection = -AvatarCharacter->GetActorForwardVector().GetSafeNormal2D();
	}

	if (AFrontierCharacterBase* FrontierChar = Cast<AFrontierCharacterBase>(AvatarCharacter))
	{
		if (UMotionWarpingComponent* MotionWarp = FrontierChar->GetMotionWarpingComponent())
		{
			const FVector TargetLocation = AvatarCharacter->GetActorLocation() + DodgeDirection * DodgeDistanceCm;
			MotionWarp->AddOrUpdateWarpTargetFromLocationAndRotation(
				TEXT("DodgeTarget"),
				TargetLocation,
				AvatarCharacter->GetActorRotation());
		}
	}

	float ActiveDuration = DodgeDurationSeconds;
	if (DodgeMontage)
	{
		const float MontageLen = AvatarCharacter->PlayAnimMontage(DodgeMontage);
		if (MontageLen > 0.0f)
		{
			ActiveDuration = MontageLen;
		}
	}
	else if (UCharacterMovementComponent* MoveComp = AvatarCharacter->GetCharacterMovement())
	{
		MoveComp->Velocity = DodgeDirection * ProceduralDodgeSpeed;
	}

	UE_LOG(LogFrontier1755, Log, TEXT("GA_Dodge activated on %s | Dir=%s | CancelledRecovery=%d"),
		*GetNameSafe(AvatarCharacter),
		*DodgeDirection.ToCompactString(),
		bWasInRecoveryOnPreActivate ? 1 : 0);

	if (UWorld* World = AvatarCharacter->GetWorld())
	{
		World->GetTimerManager().SetTimer(
			DodgeDurationTimerHandle,
			this,
			&UGA_Dodge::OnDodgeDurationFinished,
			FMath::Max(ActiveDuration, 0.05f),
			false);
	}
	else
	{
		OnDodgeDurationFinished();
	}
}

void UGA_Dodge::OnDodgeDurationFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_Dodge::EndAbility(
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
			World->GetTimerManager().ClearTimer(DodgeDurationTimerHandle);
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
