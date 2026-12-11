// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/FrontierCharacterBase.h"
#include "FrontierAICharacter.generated.h"

class UFrontierWeaponDataAsset;

/**
 * Base AI combatant character class for Frontier1755 (parent of BP_AI_BritishRegular and BP_AI_WoodlandSkirmisher).
 * Auto-possessed by AFrontierAIController, initializes default ranged/melee equipment slots,
 * and registers with UFrontierCombatDirectorSubsystem.
 */
UCLASS(BlueprintType, Blueprintable)
class FRONTIER1755_API AFrontierAICharacter : public AFrontierCharacterBase
{
	GENERATED_BODY()

public:
	explicit AFrontierAICharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Configures and equips DefaultLongArmWeapon / DefaultMeleeWeapon onto EquipmentComponent. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|AI")
	void InitializeDefaultAILoadout();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Loadout")
	TObjectPtr<UFrontierWeaponDataAsset> DefaultLongArmWeapon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Loadout")
	TObjectPtr<UFrontierWeaponDataAsset> DefaultSidearmWeapon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Loadout")
	TObjectPtr<UFrontierWeaponDataAsset> DefaultMeleeWeapon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Loadout")
	EFrontierEquipmentSlot InitialEquippedSlot = EFrontierEquipmentSlot::LongArm;

	/** If true, instructs the possessing AFrontierAIController to seek melee rush engagement via CombatDirector tokens. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|AI|Combat")
	bool bPreferMeleeRush = false;
};
