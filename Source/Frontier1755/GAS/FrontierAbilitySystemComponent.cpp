// Copyright Frontier1755. All Rights Reserved.

#include "GAS/FrontierAbilitySystemComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "Frontier1755.h"
#include "GAS/FrontierAttributeSet.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "ScalableFloat.h"
#include "UObject/Package.h"

UFrontierAbilitySystemComponent::UFrontierAbilitySystemComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UFrontierAbilitySystemComponent::BeginPlay()
{
	Super::BeginPlay();

	if (StaminaRegenEffectClass && GetOwner() && GetOwner()->HasAuthority())
	{
		FGameplayEffectContextHandle EffectContext = MakeEffectContext();
		EffectContext.AddSourceObject(GetOwner());
		FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(StaminaRegenEffectClass, 1.0f, EffectContext);
		if (SpecHandle.IsValid())
		{
			ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
		}
	}
}

void UFrontierAbilitySystemComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bEnableNativeAttributeRegen || DeltaTime <= 0.0f)
	{
		return;
	}

	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		return;
	}

	if (HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
	{
		return;
	}

	const UFrontierAttributeSet* FrontierAttrs = GetSet<UFrontierAttributeSet>();
	if (!FrontierAttrs)
	{
		return;
	}

	// Native Stamina regeneration fallback when GE_StaminaRegen Blueprint asset is not assigned
	if (!StaminaRegenEffectClass)
	{
		const bool bRegenPaused = HasMatchingGameplayTag(FrontierGameplayTags::Status_Stamina_RegenPaused);
		const bool bSprinting = HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Sprinting);
		if (!bRegenPaused && !bSprinting)
		{
			const float CurrentStamina = FrontierAttrs->GetStamina();
			const float MaxStamina = FrontierAttrs->GetMaxStamina();
			if (CurrentStamina < MaxStamina)
			{
				const bool bBlocking = HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking);
				const float RegenRate = bBlocking ? StaminaRegenBlockingPerSec : StaminaRegenBasePerSec;
				const float NewStamina = FMath::Min(CurrentStamina + RegenRate * DeltaTime, MaxStamina);
				SetNumericAttributeBase(UFrontierAttributeSet::GetStaminaAttribute(), NewStamina);
			}
		}
	}

	// Posture regeneration: +15.0/s when not blocking, not posture-broken, and not taking hits for 2.0s
	const bool bBlocking = HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking);
	const bool bPostureBroken = HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken);
	const UWorld* World = GetWorld();
	const double CurrentTime = World ? World->GetTimeSeconds() : 0.0;
	const bool bOutOfHitWindow = (CurrentTime - LastCombatHitWorldTime) >= static_cast<double>(PostureRegenHitDelay);

	if (!bBlocking && !bPostureBroken && bOutOfHitWindow)
	{
		const float CurrentPosture = FrontierAttrs->GetPosture();
		const float MaxPosture = FrontierAttrs->GetMaxPosture();
		if (CurrentPosture < MaxPosture)
		{
			const float NewPosture = FMath::Min(CurrentPosture + PostureRegenPerSec * DeltaTime, MaxPosture);
			SetNumericAttributeBase(UFrontierAttributeSet::GetPostureAttribute(), NewPosture);
		}
	}
}

void UFrontierAbilitySystemComponent::AbilitySpecInputPressed(FGameplayAbilitySpec& Spec)
{
	Super::AbilitySpecInputPressed(Spec);

	if (Spec.IsActive())
	{
		const TArray<UGameplayAbility*> AbilityInstances = Spec.GetAbilityInstances();
		for (UGameplayAbility* AbilityInstance : AbilityInstances)
		{
			if (UFrontierGameplayAbility* FrontierAbility = Cast<UFrontierGameplayAbility>(AbilityInstance))
			{
				if (FrontierAbility->IsActive())
				{
					FrontierAbility->OnInputTagPressed();
				}
			}
		}
	}
}

void UFrontierAbilitySystemComponent::AbilitySpecInputReleased(FGameplayAbilitySpec& Spec)
{
	Super::AbilitySpecInputReleased(Spec);

	if (Spec.IsActive())
	{
		const TArray<UGameplayAbility*> AbilityInstances = Spec.GetAbilityInstances();
		for (UGameplayAbility* AbilityInstance : AbilityInstances)
		{
			if (UFrontierGameplayAbility* FrontierAbility = Cast<UFrontierGameplayAbility>(AbilityInstance))
			{
				if (FrontierAbility->IsActive())
				{
					FrontierAbility->OnInputTagReleased();
				}
			}
		}
	}
}

void UFrontierAbilitySystemComponent::SetInputTagPressedState(const FGameplayTag& InputTag, bool bIsPressed)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability)
		{
			continue;
		}

		const bool bMatchesDynamicTag = Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag);
		const bool bMatchesAbilityTag = Spec.Ability->GetAssetTags().HasTagExact(InputTag);
		if (bMatchesDynamicTag || bMatchesAbilityTag)
		{
			Spec.InputPressed = bIsPressed;
		}
	}
}

void UFrontierAbilitySystemComponent::CancelFrontierAbilitiesMatchingStateTags(
	const FGameplayTagContainer& CancelTags,
	UGameplayAbility* IgnoreAbility)
{
	if (CancelTags.IsEmpty())
	{
		return;
	}

	TArray<FGameplayAbilitySpecHandle> HandlesToCancel;
	{
		ABILITYLIST_SCOPE_LOCK();
		for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
		{
			if (!Spec.IsActive())
			{
				continue;
			}

			const TArray<UGameplayAbility*> AbilityInstances = Spec.GetAbilityInstances();
			for (UGameplayAbility* AbilityInstance : AbilityInstances)
			{
				if (!AbilityInstance || AbilityInstance == IgnoreAbility || !AbilityInstance->IsActive())
				{
					continue;
				}

				if (const UFrontierGameplayAbility* FrontierAbility = Cast<UFrontierGameplayAbility>(AbilityInstance))
				{
					if (FrontierAbility->MatchesCancelAbilityTags(CancelTags))
					{
						HandlesToCancel.AddUnique(Spec.Handle);
					}
				}
			}
		}
	}

	for (const FGameplayAbilitySpecHandle& HandleToCancel : HandlesToCancel)
	{
		CancelAbilityHandle(HandleToCancel);
	}
}

bool UFrontierAbilitySystemComponent::TryActivateAbilityByInputTag(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return false;
	}

	bool bActivatedAny = false;
	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability)
		{
			continue;
		}

		const bool bMatchesDynamicTag = Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag);
		const bool bMatchesAbilityTag = Spec.Ability->GetAssetTags().HasTagExact(InputTag);
		if (bMatchesDynamicTag || bMatchesAbilityTag)
		{
			bActivatedAny |= TryActivateAbility(Spec.Handle);
		}
	}

	if (!bActivatedAny)
	{
		bActivatedAny = TryActivateAbilitiesByTag(FGameplayTagContainer(InputTag));
	}

	return bActivatedAny;
}

void UFrontierAbilitySystemComponent::AbilityInputTagPressed(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	bool bActivatedAny = false;
	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability)
		{
			continue;
		}

		const bool bMatchesDynamicTag = Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag);
		const bool bMatchesAbilityTag = Spec.Ability->GetAssetTags().HasTagExact(InputTag);
		if (bMatchesDynamicTag || bMatchesAbilityTag)
		{
			Spec.InputPressed = true;
			if (Spec.IsActive())
			{
				AbilitySpecInputPressed(Spec);
			}
			else
			{
				bActivatedAny |= TryActivateAbility(Spec.Handle);
			}
		}
	}

	if (!bActivatedAny)
	{
		TryActivateAbilitiesByTag(FGameplayTagContainer(InputTag));
	}
}

void UFrontierAbilitySystemComponent::AbilityInputTagReleased(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability)
		{
			continue;
		}

		const bool bMatchesDynamicTag = Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag);
		const bool bMatchesAbilityTag = Spec.Ability->GetAssetTags().HasTagExact(InputTag);
		if (bMatchesDynamicTag || bMatchesAbilityTag)
		{
			Spec.InputPressed = false;
			if (Spec.IsActive())
			{
				AbilitySpecInputReleased(Spec);
			}
		}
	}
}

void UFrontierAbilitySystemComponent::NotifyStaminaConsumed()
{
	ApplyTimedLooseEffectTag(
		StaminaRegenPauseEffectClass,
		FrontierGameplayTags::Status_Stamina_RegenPaused,
		StaminaRegenPauseDuration);
}

void UFrontierAbilitySystemComponent::NotifyCombatHitReceived()
{
	if (const UWorld* World = GetWorld())
	{
		LastCombatHitWorldTime = World->GetTimeSeconds();
	}
}

void UFrontierAbilitySystemComponent::TriggerPostureBreak()
{
	CancelAllAbilities();

	ApplyTimedLooseEffectTag(
		PostureBrokenEffectClass,
		FrontierGameplayTags::State_Combat_PostureBroken,
		PostureBrokenDuration);

	AActor* Avatar = GetAvatarActor();
	UE_LOG(LogFrontier1755, Log, TEXT("Posture broken on %s (State.Combat.PostureBroken applied for %.2fs)."),
		*GetNameSafe(Avatar), PostureBrokenDuration);

	OnPostureBroken.Broadcast(Avatar);
}

void UFrontierAbilitySystemComponent::TriggerDeath()
{
	if (!HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
	{
		AddLooseGameplayTag(FrontierGameplayTags::State_Combat_Dead);
	}

	CancelAllAbilities();

	AActor* Avatar = GetAvatarActor();
	if (ACharacter* AvatarCharacter = Cast<ACharacter>(Avatar))
	{
		if (UCharacterMovementComponent* MoveComp = AvatarCharacter->GetCharacterMovement())
		{
			MoveComp->StopMovementImmediately();
			MoveComp->DisableMovement();
		}

		TInlineComponentArray<UCapsuleComponent*> AllCapsules(AvatarCharacter);
		for (UCapsuleComponent* Capsule : AllCapsules)
		{
			if (Capsule)
			{
				Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}

		float PlayedMontageLength = 0.0f;
		if (DefaultDeathMontage)
		{
			PlayedMontageLength = AvatarCharacter->PlayAnimMontage(DefaultDeathMontage);
		}

		if (PlayedMontageLength <= 0.0f)
		{
			if (USkeletalMeshComponent* MeshComp = AvatarCharacter->GetMesh())
			{
				MeshComp->SetCollisionProfileName(TEXT("Ragdoll"));
				MeshComp->SetAllBodiesSimulatePhysics(true);
				MeshComp->SetSimulatePhysics(true);
				MeshComp->WakeAllRigidBodies();
			}
		}
	}

	UE_LOG(LogFrontier1755, Log, TEXT("Character %s died (State.Combat.Dead granted)."), *GetNameSafe(Avatar));
	OnCharacterDied.Broadcast(Avatar);
}

void UFrontierAbilitySystemComponent::ApplyTimedLooseEffectTag(
	TSubclassOf<UGameplayEffect> OptionalEffectClass,
	const FGameplayTag& TagToGrant,
	float DurationSeconds)
{
	FGameplayEffectContextHandle EffectContext = MakeEffectContext();
	EffectContext.AddSourceObject(GetOwner());

	if (OptionalEffectClass)
	{
		FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(OptionalEffectClass, 1.0f, EffectContext);
		if (SpecHandle.IsValid())
		{
			ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
			return;
		}
	}

	UGameplayEffect* TransientEffect = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
	TransientEffect->DurationPolicy = EGameplayEffectDurationType::HasDuration;
	TransientEffect->DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(DurationSeconds));

	UTargetTagsGameplayEffectComponent& TargetTagsComponent = TransientEffect->FindOrAddComponent<UTargetTagsGameplayEffectComponent>();
	FInheritedTagContainer TagChanges;
	TagChanges.Added.AddTag(TagToGrant);
	TargetTagsComponent.SetAndApplyTargetTagChanges(TagChanges);

	FGameplayEffectSpec Spec(TransientEffect, EffectContext, 1.0f);
	ApplyGameplayEffectSpecToSelf(Spec);
}
