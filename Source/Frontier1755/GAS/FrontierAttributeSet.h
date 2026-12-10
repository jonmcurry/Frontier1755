// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "FrontierAttributeSet.generated.h"

#define ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/**
 * Canonical AttributeSet owned by all Player and Humanoid AI characters in Frontier1755.
 */
UCLASS()
class FRONTIER1755_API UFrontierAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UFrontierAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	// Core Attributes
	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Attributes|Core", ReplicatedUsing = OnRep_Health)
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS(UFrontierAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Attributes|Core", ReplicatedUsing = OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS(UFrontierAttributeSet, MaxHealth)

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Attributes|Core", ReplicatedUsing = OnRep_Stamina)
	FGameplayAttributeData Stamina;
	ATTRIBUTE_ACCESSORS(UFrontierAttributeSet, Stamina)

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Attributes|Core", ReplicatedUsing = OnRep_MaxStamina)
	FGameplayAttributeData MaxStamina;
	ATTRIBUTE_ACCESSORS(UFrontierAttributeSet, MaxStamina)

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Attributes|Core", ReplicatedUsing = OnRep_Posture)
	FGameplayAttributeData Posture;
	ATTRIBUTE_ACCESSORS(UFrontierAttributeSet, Posture)

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Attributes|Core", ReplicatedUsing = OnRep_MaxPosture)
	FGameplayAttributeData MaxPosture;
	ATTRIBUTE_ACCESSORS(UFrontierAttributeSet, MaxPosture)

	// Mastery-Driven Multipliers
	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Attributes|Mastery", ReplicatedUsing = OnRep_ReloadSpeedMult)
	FGameplayAttributeData ReloadSpeedMult;
	ATTRIBUTE_ACCESSORS(UFrontierAttributeSet, ReloadSpeedMult)

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Attributes|Mastery", ReplicatedUsing = OnRep_AimSwayMult)
	FGameplayAttributeData AimSwayMult;
	ATTRIBUTE_ACCESSORS(UFrontierAttributeSet, AimSwayMult)

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Attributes|Mastery", ReplicatedUsing = OnRep_ParryWindowBonus)
	FGameplayAttributeData ParryWindowBonus;
	ATTRIBUTE_ACCESSORS(UFrontierAttributeSet, ParryWindowBonus)

	// Meta-Attributes (Server/Local transient, never saved)
	UPROPERTY(BlueprintReadOnly, Transient, Category = "Frontier|Attributes|Meta")
	FGameplayAttributeData IncomingHealthDamage;
	ATTRIBUTE_ACCESSORS(UFrontierAttributeSet, IncomingHealthDamage)

	UPROPERTY(BlueprintReadOnly, Transient, Category = "Frontier|Attributes|Meta")
	FGameplayAttributeData IncomingPostureDamage;
	ATTRIBUTE_ACCESSORS(UFrontierAttributeSet, IncomingPostureDamage)

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldHealth);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth);

	UFUNCTION()
	void OnRep_Stamina(const FGameplayAttributeData& OldStamina);

	UFUNCTION()
	void OnRep_MaxStamina(const FGameplayAttributeData& OldMaxStamina);

	UFUNCTION()
	void OnRep_Posture(const FGameplayAttributeData& OldPosture);

	UFUNCTION()
	void OnRep_MaxPosture(const FGameplayAttributeData& OldMaxPosture);

	UFUNCTION()
	void OnRep_ReloadSpeedMult(const FGameplayAttributeData& OldReloadSpeedMult);

	UFUNCTION()
	void OnRep_AimSwayMult(const FGameplayAttributeData& OldAimSwayMult);

	UFUNCTION()
	void OnRep_ParryWindowBonus(const FGameplayAttributeData& OldParryWindowBonus);

private:
	void ClampAttributeValue(const FGameplayAttribute& Attribute, float& NewValue) const;
	void HandleZeroHealth(UAbilitySystemComponent& TargetASC) const;
	void HandleZeroPosture(UAbilitySystemComponent& TargetASC);
};
