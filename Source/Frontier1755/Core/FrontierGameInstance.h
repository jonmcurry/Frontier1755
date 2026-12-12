// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Core/FrontierSaveGame.h"
#include "Engine/GameInstance.h"
#include "FrontierGameInstance.generated.h"

class AFrontierCharacterBase;

/**
 * Canonical GameInstance for Frontier1755 (01_SYSTEM_ARCHITECTURE.md Core/).
 * Coordinates cross-platform SaveGame serialization of mastery skills, unlocked techniques,
 * active DA_BG_* background, and persistent 4-slot FFrontierWeaponInstanceState checkpoints.
 */
UCLASS()
class FRONTIER1755_API UFrontierGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	/** Captures InCharacter's mastery, background, vitals, and 4-slot weapon states into a new UFrontierSaveGame object. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Persistence")
	UFrontierSaveGame* CreateSaveGameFromCharacter(const AFrontierCharacterBase* InCharacter) const;

	/** Restores mastery, background, unlocked Tech.* tags, 4-slot weapon states, and vitals from InSaveGame onto TargetCharacter. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Persistence")
	bool ApplySaveGameToCharacter(const UFrontierSaveGame* InSaveGame, AFrontierCharacterBase* TargetCharacter) const;

	/** Serializes InCharacter's current progress to disk using UE5 cross-platform SaveGameToSlot. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Persistence")
	bool SaveCharacterProgressToSlot(
		const AFrontierCharacterBase* InCharacter,
		const FString& InSlotName = TEXT("Frontier1755_Slot0"),
		int32 InUserIndex = 0);

	/** Loads saved progress from disk and applies it onto TargetCharacter. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Persistence")
	bool LoadCharacterProgressFromSlot(
		AFrontierCharacterBase* TargetCharacter,
		const FString& InSlotName = TEXT("Frontier1755_Slot0"),
		int32 InUserIndex = 0);

	/** Deletes an existing save slot from disk if present. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Persistence")
	bool DeleteSaveSlot(const FString& InSlotName = TEXT("Frontier1755_Slot0"), int32 InUserIndex = 0);

	UFUNCTION(BlueprintPure, Category = "Frontier|Persistence")
	UFrontierSaveGame* GetLastLoadedSaveGame() const { return LastActiveSaveGame; }

protected:
	UPROPERTY(Transient)
	TObjectPtr<UFrontierSaveGame> LastActiveSaveGame = nullptr;
};
