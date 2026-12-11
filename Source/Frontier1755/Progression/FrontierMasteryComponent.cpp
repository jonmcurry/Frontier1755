// Copyright Frontier1755. All Rights Reserved.

#include "Progression/FrontierMasteryComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/GameplayAbility.h"
#include "Character/FrontierCharacterBase.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Frontier1755.h"
#include "GAS/FrontierAttributeSet.h"
#include "GAS/FrontierGameplayAbility.h"
#include "Progression/FrontierBackgroundDataAsset.h"
#include "Progression/FrontierTechniqueDataAsset.h"

UFrontierMasteryComponent::UFrontierMasteryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	const EFrontierMasterySkill AllSkills[] = {
		EFrontierMasterySkill::Rifle,
		EFrontierMasterySkill::Musket,
		EFrontierMasterySkill::Bow,
		EFrontierMasterySkill::Pistol,
		EFrontierMasterySkill::Blades,
		EFrontierMasterySkill::TomahawkClub,
		EFrontierMasterySkill::Woodcraft
	};

	for (const EFrontierMasterySkill Skill : AllSkills)
	{
		SkillLevels.Add(Skill, 0.0f);
	}
}

void UFrontierMasteryComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* OwnerActor = GetOwner())
	{
		if (UFrontierEquipmentComponent* EquipmentComp = OwnerActor->FindComponentByClass<UFrontierEquipmentComponent>())
		{
			EquipmentComp->OnEquipmentSlotChanged.RemoveDynamic(this, &UFrontierMasteryComponent::HandleEquipmentSlotChanged);
			EquipmentComp->OnEquipmentSlotChanged.AddDynamic(this, &UFrontierMasteryComponent::HandleEquipmentSlotChanged);
		}
	}

	if (DefaultBackground && !ActiveBackground)
	{
		ApplyBackgroundPreset(DefaultBackground, true);
	}
	else
	{
		EvaluateTechniqueUnlocks();
		RecalculateMasteryAttributes();
	}
}

void UFrontierMasteryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AActor* OwnerActor = GetOwner())
	{
		if (UFrontierEquipmentComponent* EquipmentComp = OwnerActor->FindComponentByClass<UFrontierEquipmentComponent>())
		{
			EquipmentComp->OnEquipmentSlotChanged.RemoveDynamic(this, &UFrontierMasteryComponent::HandleEquipmentSlotChanged);
		}
	}

	Super::EndPlay(EndPlayReason);
}

bool UFrontierMasteryComponent::ApplyBackgroundPreset(UFrontierBackgroundDataAsset* InBackground, bool bRestoreVitals)
{
	if (!InBackground)
	{
		return false;
	}

	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return false;
	}

	if (AFrontierCharacterBase* FrontierChar = Cast<AFrontierCharacterBase>(OwnerActor))
	{
		FrontierChar->InitializeAbilitySystem();
		if (InBackground->DefaultFaction != EFrontierFaction::Neutral)
		{
			FrontierChar->Faction = InBackground->DefaultFaction;
		}
	}

	ClearGrantedTechniquesFromASC();
	ActiveBackground = InBackground;

	// 1. Reset and populate mastery skill levels
	for (TPair<EFrontierMasterySkill, float>& Pair : SkillLevels)
	{
		Pair.Value = 0.0f;
	}

	for (const TPair<EFrontierMasterySkill, float>& StartPair : InBackground->StartingSkillLevels)
	{
		const float ClampedLevel = FMath::Clamp(StartPair.Value, 0.0f, MaxSkillLevel);
		SkillLevels.Add(StartPair.Key, ClampedLevel);
		OnMasteryUpdated.Broadcast(StartPair.Key, ClampedLevel);
	}

	// 2. Grant innate Tech.* tags and structured starting techniques
	for (const FGameplayTag& TechTag : InBackground->InnateTechniqueTags)
	{
		GrantTechniqueTag(TechTag);
	}

	UAbilitySystemComponent* OwnerASC = ResolveOwnerASC();
	for (const TObjectPtr<UFrontierTechniqueDataAsset>& TechAsset : InBackground->StartingTechniques)
	{
		if (!TechAsset)
		{
			continue;
		}

		if (TechAsset->TechniqueTag.IsValid())
		{
			GrantTechniqueTag(TechAsset->TechniqueTag);
		}

		if (OwnerASC && TechAsset->GrantedAbilityClass && OwnerActor->HasAuthority())
		{
			if (!OwnerASC->FindAbilitySpecFromClass(TechAsset->GrantedAbilityClass))
			{
				FGameplayAbilitySpec Spec(TechAsset->GrantedAbilityClass, 1, INDEX_NONE, OwnerActor);
				if (const UFrontierGameplayAbility* FrontierCDO = Cast<UFrontierGameplayAbility>(TechAsset->GrantedAbilityClass->GetDefaultObject()))
				{
					if (FrontierCDO->StartupInputTag.IsValid())
					{
						Spec.GetDynamicSpecSourceTags().AddTag(FrontierCDO->StartupInputTag);
					}
				}
				OwnerASC->GiveAbility(Spec);
			}
		}
	}

	EvaluateTechniqueUnlocks();

	// 3. Configure base vital attributes on UFrontierAttributeSet
	if (OwnerASC && OwnerASC->GetSet<UFrontierAttributeSet>())
	{
		const float NewMaxHealth = FMath::Max(InBackground->BaseMaxHealth, 10.0f);
		const float NewMaxStamina = FMath::Max(InBackground->BaseMaxStamina, 10.0f);
		const float NewMaxPosture = FMath::Max(InBackground->BaseMaxPosture, 10.0f);

		OwnerASC->SetNumericAttributeBase(UFrontierAttributeSet::GetMaxHealthAttribute(), NewMaxHealth);
		OwnerASC->SetNumericAttributeBase(UFrontierAttributeSet::GetMaxStaminaAttribute(), NewMaxStamina);
		OwnerASC->SetNumericAttributeBase(UFrontierAttributeSet::GetMaxPostureAttribute(), NewMaxPosture);

		if (bRestoreVitals)
		{
			OwnerASC->SetNumericAttributeBase(UFrontierAttributeSet::GetHealthAttribute(), NewMaxHealth);
			OwnerASC->SetNumericAttributeBase(UFrontierAttributeSet::GetStaminaAttribute(), NewMaxStamina);
			OwnerASC->SetNumericAttributeBase(UFrontierAttributeSet::GetPostureAttribute(), NewMaxPosture);
		}
	}

	// 4. Replace equipment loadout with background StartingLoadout
	if (UFrontierEquipmentComponent* EquipmentComp = OwnerActor->FindComponentByClass<UFrontierEquipmentComponent>())
	{
		EquipmentComp->OnEquipmentSlotChanged.RemoveDynamic(this, &UFrontierMasteryComponent::HandleEquipmentSlotChanged);
		EquipmentComp->OnEquipmentSlotChanged.AddDynamic(this, &UFrontierMasteryComponent::HandleEquipmentSlotChanged);

		if (InBackground->StartingLoadout.Num() > 0)
		{
			EquipmentComp->ClearAllSlots();

			for (const TPair<EFrontierEquipmentSlot, TObjectPtr<UFrontierWeaponDataAsset>>& LoadoutPair : InBackground->StartingLoadout)
			{
				if (LoadoutPair.Value)
				{
					EquipmentComp->AssignWeaponToSlot(LoadoutPair.Key, LoadoutPair.Value, 4);
				}
			}

			if (EquipmentComp->HasWeaponInSlot(InBackground->InitialEquippedSlot))
			{
				EquipmentComp->EquipSlot(InBackground->InitialEquippedSlot);
			}
			else
			{
				for (const TPair<EFrontierEquipmentSlot, TObjectPtr<UFrontierWeaponDataAsset>>& LoadoutPair : InBackground->StartingLoadout)
				{
					if (LoadoutPair.Value && EquipmentComp->EquipSlot(LoadoutPair.Key))
					{
						break;
					}
				}
			}

			if (InBackground->bStartWeaponSheathed)
			{
				EquipmentComp->SheatheActiveWeapon();
			}
		}

		EquipmentComp->DryAllPowder();
	}

	RecalculateMasteryAttributes();

	UE_LOG(LogFrontier1755, Log, TEXT("Applied Background '%s' (%s) onto %s."),
		*InBackground->BackgroundName.ToString(),
		*InBackground->GetName(),
		*GetNameSafe(OwnerActor));

	return true;
}

float UFrontierMasteryComponent::AddSkillProficiency(EFrontierMasterySkill InSkill, float InDeltaPoints)
{
	const float CurrentLevel = GetSkillLevel(InSkill);
	const float NewLevel = FMath::Clamp(CurrentLevel + InDeltaPoints, 0.0f, MaxSkillLevel);
	SetSkillLevel(InSkill, NewLevel);
	return NewLevel;
}

void UFrontierMasteryComponent::SetSkillLevel(EFrontierMasterySkill InSkill, float InNewLevel)
{
	const float ClampedLevel = FMath::Clamp(InNewLevel, 0.0f, MaxSkillLevel);
	SkillLevels.Add(InSkill, ClampedLevel);

	EvaluateTechniqueUnlocks();
	RecalculateMasteryAttributes();

	OnMasteryUpdated.Broadcast(InSkill, ClampedLevel);
}

float UFrontierMasteryComponent::GetSkillLevel(EFrontierMasterySkill InSkill) const
{
	if (const float* FoundLevel = SkillLevels.Find(InSkill))
	{
		return *FoundLevel;
	}

	return 0.0f;
}

void UFrontierMasteryComponent::GrantTechniqueTag(const FGameplayTag& InTechniqueTag)
{
	if (!InTechniqueTag.IsValid())
	{
		return;
	}

	GrantedTechniqueTags.AddTag(InTechniqueTag);

	if (UAbilitySystemComponent* OwnerASC = ResolveOwnerASC())
	{
		if (!OwnerASC->HasMatchingGameplayTag(InTechniqueTag))
		{
			OwnerASC->AddLooseGameplayTag(InTechniqueTag);
		}
	}
}

bool UFrontierMasteryComponent::HasTechniqueTag(const FGameplayTag& InTechniqueTag) const
{
	if (!InTechniqueTag.IsValid())
	{
		return false;
	}

	if (GrantedTechniqueTags.HasTagExact(InTechniqueTag))
	{
		return true;
	}

	if (const UAbilitySystemComponent* OwnerASC = ResolveOwnerASC())
	{
		return OwnerASC->HasMatchingGameplayTag(InTechniqueTag);
	}

	return false;
}

void UFrontierMasteryComponent::RecalculateMasteryAttributes()
{
	UAbilitySystemComponent* OwnerASC = ResolveOwnerASC();
	if (!OwnerASC || !OwnerASC->GetSet<UFrontierAttributeSet>())
	{
		return;
	}

	// Determine governing firearm/ranged skill and melee defense skill (prefer active weapon's GoverningSkill when applicable)
	float RangedSkill = FMath::Max(
		FMath::Max(GetSkillLevel(EFrontierMasterySkill::Rifle), GetSkillLevel(EFrontierMasterySkill::Musket)),
		FMath::Max(GetSkillLevel(EFrontierMasterySkill::Bow), GetSkillLevel(EFrontierMasterySkill::Pistol)));

	float MeleeSkill = FMath::Max(
		GetSkillLevel(EFrontierMasterySkill::Blades),
		GetSkillLevel(EFrontierMasterySkill::TomahawkClub));

	if (const AActor* OwnerActor = GetOwner())
	{
		if (const UFrontierEquipmentComponent* EquipmentComp = OwnerActor->FindComponentByClass<UFrontierEquipmentComponent>())
		{
			if (const UFrontierWeaponDataAsset* ActiveWeapon = EquipmentComp->GetActiveWeaponData())
			{
				const float ActiveWeaponSkill = GetSkillLevel(ActiveWeapon->GoverningSkill);
				if (ActiveWeapon->bIsFirearm || ActiveWeapon->Category == EFrontierWeaponCategory::Bow)
				{
					RangedSkill = ActiveWeaponSkill;
				}
				else
				{
					MeleeSkill = ActiveWeaponSkill;
				}
			}
		}
	}

	const float RangedAlpha = FMath::Clamp(RangedSkill / MaxSkillLevel, 0.0f, 1.0f);
	const float MeleeAlpha = FMath::Clamp(MeleeSkill / MaxSkillLevel, 0.0f, 1.0f);

	const float NewReloadSpeedMult = FMath::Lerp(1.0f, 1.45f, RangedAlpha);
	const float NewAimSwayMult = FMath::Lerp(1.0f, 0.35f, RangedAlpha);
	const float NewParryWindowBonus = FMath::Lerp(0.0f, 0.06f, MeleeAlpha);

	OwnerASC->SetNumericAttributeBase(UFrontierAttributeSet::GetReloadSpeedMultAttribute(), NewReloadSpeedMult);
	OwnerASC->SetNumericAttributeBase(UFrontierAttributeSet::GetAimSwayMultAttribute(), NewAimSwayMult);
	OwnerASC->SetNumericAttributeBase(UFrontierAttributeSet::GetParryWindowBonusAttribute(), NewParryWindowBonus);
}

void UFrontierMasteryComponent::HandleEquipmentSlotChanged(
	EFrontierEquipmentSlot InNewSlot,
	const FFrontierWeaponInstanceState& InWeaponState)
{
	RecalculateMasteryAttributes();
}

UAbilitySystemComponent* UFrontierMasteryComponent::ResolveOwnerASC() const
{
	if (const AActor* OwnerActor = GetOwner())
	{
		return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor);
	}

	return nullptr;
}

void UFrontierMasteryComponent::ClearGrantedTechniquesFromASC()
{
	if (UAbilitySystemComponent* OwnerASC = ResolveOwnerASC())
	{
		for (const FGameplayTag& TechTag : GrantedTechniqueTags)
		{
			if (OwnerASC->HasMatchingGameplayTag(TechTag))
			{
				OwnerASC->RemoveLooseGameplayTag(TechTag);
			}
		}
	}

	GrantedTechniqueTags.Reset();
}

void UFrontierMasteryComponent::EvaluateTechniqueUnlocks()
{
	for (const TObjectPtr<UFrontierTechniqueDataAsset>& TechAsset : UnlockableTechniques)
	{
		if (!TechAsset || !TechAsset->TechniqueTag.IsValid())
		{
			continue;
		}

		if (GetSkillLevel(TechAsset->GoverningSkill) >= TechAsset->RequiredSkillLevel)
		{
			GrantTechniqueTag(TechAsset->TechniqueTag);
		}
	}
}
