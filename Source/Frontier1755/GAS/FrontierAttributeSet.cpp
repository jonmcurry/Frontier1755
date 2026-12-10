// Copyright Frontier1755. All Rights Reserved.

#include "GAS/FrontierAttributeSet.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "GAS/FrontierAbilitySystemComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"
#include "ScalableFloat.h"
#include "UObject/Package.h"

UFrontierAttributeSet::UFrontierAttributeSet()
{
	InitMaxHealth(100.0f);
	InitHealth(100.0f);

	InitMaxStamina(100.0f);
	InitStamina(100.0f);

	InitMaxPosture(100.0f);
	InitPosture(100.0f);

	InitReloadSpeedMult(1.0f);
	InitAimSwayMult(1.0f);
	InitParryWindowBonus(0.0f);

	InitIncomingHealthDamage(0.0f);
	InitIncomingPostureDamage(0.0f);
}

void UFrontierAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UFrontierAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFrontierAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFrontierAttributeSet, Stamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFrontierAttributeSet, MaxStamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFrontierAttributeSet, Posture, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFrontierAttributeSet, MaxPosture, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFrontierAttributeSet, ReloadSpeedMult, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFrontierAttributeSet, AimSwayMult, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFrontierAttributeSet, ParryWindowBonus, COND_None, REPNOTIFY_Always);
}

void UFrontierAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	ClampAttributeValue(Attribute, NewValue);

	if (UAbilitySystemComponent* OwningASC = GetOwningAbilitySystemComponent())
	{
		if (Attribute == GetMaxHealthAttribute() && GetHealth() > NewValue)
		{
			OwningASC->ApplyModToAttributeUnsafe(GetHealthAttribute(), EGameplayModOp::Override, NewValue);
		}
		else if (Attribute == GetMaxStaminaAttribute() && GetStamina() > NewValue)
		{
			OwningASC->ApplyModToAttributeUnsafe(GetStaminaAttribute(), EGameplayModOp::Override, NewValue);
		}
		else if (Attribute == GetMaxPostureAttribute() && GetPosture() > NewValue)
		{
			OwningASC->ApplyModToAttributeUnsafe(GetPostureAttribute(), EGameplayModOp::Override, NewValue);
		}
	}
}

void UFrontierAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);

	ClampAttributeValue(Attribute, NewValue);
}

void UFrontierAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	UAbilitySystemComponent& TargetASC = Data.Target;
	UFrontierAbilitySystemComponent* FrontierASC = Cast<UFrontierAbilitySystemComponent>(&TargetASC);
	const FGameplayAttribute& ModifiedAttribute = Data.EvaluatedData.Attribute;

	if (ModifiedAttribute == GetIncomingHealthDamageAttribute())
	{
		const float LocalHealthDamage = GetIncomingHealthDamage();
		SetIncomingHealthDamage(0.0f);

		if (LocalHealthDamage > 0.0f && !TargetASC.HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
		{
			const float NewHealth = FMath::Clamp(GetHealth() - LocalHealthDamage, 0.0f, GetMaxHealth());
			SetHealth(NewHealth);

			if (FrontierASC)
			{
				FrontierASC->NotifyCombatHitReceived();
			}

			if (NewHealth <= 0.0f)
			{
				HandleZeroHealth(TargetASC);
			}
		}
	}
	else if (ModifiedAttribute == GetHealthAttribute())
	{
		const float ClampedHealth = FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth());
		SetHealth(ClampedHealth);

		if (Data.EvaluatedData.Magnitude < 0.0f && FrontierASC)
		{
			FrontierASC->NotifyCombatHitReceived();
		}

		if (ClampedHealth <= 0.0f && !TargetASC.HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
		{
			HandleZeroHealth(TargetASC);
		}
	}
	else if (ModifiedAttribute == GetIncomingPostureDamageAttribute())
	{
		const float LocalPostureDamage = GetIncomingPostureDamage();
		SetIncomingPostureDamage(0.0f);

		if (LocalPostureDamage > 0.0f && !TargetASC.HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
		{
			const float NewPosture = FMath::Clamp(GetPosture() - LocalPostureDamage, 0.0f, GetMaxPosture());
			SetPosture(NewPosture);

			if (FrontierASC)
			{
				FrontierASC->NotifyCombatHitReceived();
			}

			if (NewPosture <= 0.0f)
			{
				HandleZeroPosture(TargetASC);
			}
		}
	}
	else if (ModifiedAttribute == GetPostureAttribute())
	{
		const float ClampedPosture = FMath::Clamp(GetPosture(), 0.0f, GetMaxPosture());
		SetPosture(ClampedPosture);

		if (Data.EvaluatedData.Magnitude < 0.0f && !TargetASC.HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
		{
			if (FrontierASC)
			{
				FrontierASC->NotifyCombatHitReceived();
			}

			if (ClampedPosture <= 0.0f)
			{
				HandleZeroPosture(TargetASC);
			}
		}
	}
	else if (ModifiedAttribute == GetStaminaAttribute())
	{
		const float ClampedStamina = FMath::Clamp(GetStamina(), 0.0f, GetMaxStamina());
		SetStamina(ClampedStamina);

		if (Data.EvaluatedData.Magnitude < 0.0f && FrontierASC)
		{
			FrontierASC->NotifyStaminaConsumed();
		}
	}
	else if (ModifiedAttribute == GetReloadSpeedMultAttribute())
	{
		SetReloadSpeedMult(FMath::Clamp(GetReloadSpeedMult(), 1.0f, 1.45f));
	}
	else if (ModifiedAttribute == GetAimSwayMultAttribute())
	{
		SetAimSwayMult(FMath::Clamp(GetAimSwayMult(), 0.35f, 1.0f));
	}
	else if (ModifiedAttribute == GetParryWindowBonusAttribute())
	{
		SetParryWindowBonus(FMath::Clamp(GetParryWindowBonus(), 0.0f, 0.06f));
	}
}

void UFrontierAttributeSet::ClampAttributeValue(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
	else if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxStamina());
	}
	else if (Attribute == GetMaxStaminaAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
	else if (Attribute == GetPostureAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxPosture());
	}
	else if (Attribute == GetMaxPostureAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
	else if (Attribute == GetReloadSpeedMultAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 1.0f, 1.45f);
	}
	else if (Attribute == GetAimSwayMultAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.35f, 1.0f);
	}
	else if (Attribute == GetParryWindowBonusAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 0.06f);
	}
	else if (Attribute == GetIncomingHealthDamageAttribute() || Attribute == GetIncomingPostureDamageAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
}

void UFrontierAttributeSet::HandleZeroHealth(UAbilitySystemComponent& TargetASC) const
{
	if (UFrontierAbilitySystemComponent* FrontierASC = Cast<UFrontierAbilitySystemComponent>(&TargetASC))
	{
		FrontierASC->TriggerDeath();
		return;
	}

	if (!TargetASC.HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
	{
		TargetASC.AddLooseGameplayTag(FrontierGameplayTags::State_Combat_Dead);
	}
	TargetASC.CancelAllAbilities();

	if (ACharacter* AvatarCharacter = Cast<ACharacter>(TargetASC.GetAvatarActor()))
	{
		if (UCharacterMovementComponent* MoveComp = AvatarCharacter->GetCharacterMovement())
		{
			MoveComp->StopMovementImmediately();
			MoveComp->DisableMovement();
		}
		if (UCapsuleComponent* Capsule = AvatarCharacter->GetCapsuleComponent())
		{
			Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (USkeletalMeshComponent* MeshComp = AvatarCharacter->GetMesh())
		{
			MeshComp->SetCollisionProfileName(TEXT("Ragdoll"));
			MeshComp->SetAllBodiesSimulatePhysics(true);
			MeshComp->SetSimulatePhysics(true);
			MeshComp->WakeAllRigidBodies();
		}
	}
}

void UFrontierAttributeSet::HandleZeroPosture(UAbilitySystemComponent& TargetASC)
{
	if (UFrontierAbilitySystemComponent* FrontierASC = Cast<UFrontierAbilitySystemComponent>(&TargetASC))
	{
		FrontierASC->TriggerPostureBreak();
	}
	else
	{
		UGameplayEffect* TransientEffect = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
		TransientEffect->DurationPolicy = EGameplayEffectDurationType::HasDuration;
		TransientEffect->DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(UFrontierAbilitySystemComponent::PostureBrokenDuration));

		UTargetTagsGameplayEffectComponent& TargetTagsComponent = TransientEffect->FindOrAddComponent<UTargetTagsGameplayEffectComponent>();
		FInheritedTagContainer TagChanges;
		TagChanges.Added.AddTag(FrontierGameplayTags::State_Combat_PostureBroken);
		TargetTagsComponent.SetAndApplyTargetTagChanges(TagChanges);

		FGameplayEffectContextHandle EffectContext = TargetASC.MakeEffectContext();
		FGameplayEffectSpec Spec(TransientEffect, EffectContext, 1.0f);
		TargetASC.ApplyGameplayEffectSpecToSelf(Spec);
	}

	// Reset Posture = MaxPosture * 0.5f after applying GE_PostureBroken
	SetPosture(GetMaxPosture() * 0.5f);
}

void UFrontierAttributeSet::OnRep_Health(const FGameplayAttributeData& OldHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFrontierAttributeSet, Health, OldHealth);
}

void UFrontierAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFrontierAttributeSet, MaxHealth, OldMaxHealth);
}

void UFrontierAttributeSet::OnRep_Stamina(const FGameplayAttributeData& OldStamina)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFrontierAttributeSet, Stamina, OldStamina);
}

void UFrontierAttributeSet::OnRep_MaxStamina(const FGameplayAttributeData& OldMaxStamina)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFrontierAttributeSet, MaxStamina, OldMaxStamina);
}

void UFrontierAttributeSet::OnRep_Posture(const FGameplayAttributeData& OldPosture)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFrontierAttributeSet, Posture, OldPosture);
}

void UFrontierAttributeSet::OnRep_MaxPosture(const FGameplayAttributeData& OldMaxPosture)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFrontierAttributeSet, MaxPosture, OldMaxPosture);
}

void UFrontierAttributeSet::OnRep_ReloadSpeedMult(const FGameplayAttributeData& OldReloadSpeedMult)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFrontierAttributeSet, ReloadSpeedMult, OldReloadSpeedMult);
}

void UFrontierAttributeSet::OnRep_AimSwayMult(const FGameplayAttributeData& OldAimSwayMult)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFrontierAttributeSet, AimSwayMult, OldAimSwayMult);
}

void UFrontierAttributeSet::OnRep_ParryWindowBonus(const FGameplayAttributeData& OldParryWindowBonus)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFrontierAttributeSet, ParryWindowBonus, OldParryWindowBonus);
}
