// Copyright Frontier1755. All Rights Reserved.

#include "AI/FrontierAICharacter.h"

#include "AI/FrontierAIController.h"
#include "AI/FrontierCombatDirectorSubsystem.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Engine/World.h"

AFrontierAICharacter::AFrontierAICharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Faction = EFrontierFaction::British;
	AIControllerClass = AFrontierAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void AFrontierAICharacter::BeginPlay()
{
	InitializeDefaultAILoadout();

	Super::BeginPlay();

	if (!GetController() && HasAuthority())
	{
		SpawnDefaultController();
	}

	if (AFrontierAIController* FrontierAICtrl = Cast<AFrontierAIController>(GetController()))
	{
		FrontierAICtrl->bPreferMeleeRush = bPreferMeleeRush;
	}

	if (UWorld* World = GetWorld())
	{
		if (UFrontierCombatDirectorSubsystem* Director = World->GetSubsystem<UFrontierCombatDirectorSubsystem>())
		{
			Director->RegisterCombatant(this);
		}
	}
}

void AFrontierAICharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UFrontierCombatDirectorSubsystem* Director = World->GetSubsystem<UFrontierCombatDirectorSubsystem>())
		{
			Director->UnregisterCombatant(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AFrontierAICharacter::InitializeDefaultAILoadout()
{
	if (!EquipmentComponent)
	{
		return;
	}

	if (DefaultLongArmWeapon && !EquipmentComponent->HasWeaponInSlot(EFrontierEquipmentSlot::LongArm))
	{
		EquipmentComponent->AssignWeaponToSlot(EFrontierEquipmentSlot::LongArm, DefaultLongArmWeapon, 4);
	}

	if (DefaultSidearmWeapon && !EquipmentComponent->HasWeaponInSlot(EFrontierEquipmentSlot::Sidearm))
	{
		EquipmentComponent->AssignWeaponToSlot(EFrontierEquipmentSlot::Sidearm, DefaultSidearmWeapon, 4);
	}

	if (DefaultMeleeWeapon && !EquipmentComponent->HasWeaponInSlot(EFrontierEquipmentSlot::PrimaryMelee))
	{
		EquipmentComponent->AssignWeaponToSlot(EFrontierEquipmentSlot::PrimaryMelee, DefaultMeleeWeapon, 4);
	}

	if (EquipmentComponent->HasWeaponInSlot(InitialEquippedSlot))
	{
		EquipmentComponent->EquipSlot(InitialEquippedSlot);
	}
	else if (EquipmentComponent->HasWeaponInSlot(EFrontierEquipmentSlot::LongArm))
	{
		EquipmentComponent->EquipSlot(EFrontierEquipmentSlot::LongArm);
	}
	else if (EquipmentComponent->HasWeaponInSlot(EFrontierEquipmentSlot::PrimaryMelee))
	{
		EquipmentComponent->EquipSlot(EFrontierEquipmentSlot::PrimaryMelee);
	}
}
