// Copyright Frontier1755. All Rights Reserved.

#include "Core/FrontierGameInstance.h"

#include "AbilitySystemComponent.h"
#include "Character/FrontierCharacterBase.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Frontier1755.h"
#include "GAS/FrontierAttributeSet.h"
#include "Kismet/GameplayStatics.h"
#include "Progression/FrontierBackgroundDataAsset.h"
#include "Progression/FrontierMasteryComponent.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FrontierPlayerCharacter.h"
#include "Core/FrontierGameMode.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#endif

UFrontierSaveGame* UFrontierGameInstance::CreateSaveGameFromCharacter(const AFrontierCharacterBase* InCharacter) const
{
	if (!IsValid(InCharacter))
	{
		return nullptr;
	}

	UFrontierSaveGame* SaveObj = Cast<UFrontierSaveGame>(UGameplayStatics::CreateSaveGameObject(UFrontierSaveGame::StaticClass()));
	if (!SaveObj)
	{
		return nullptr;
	}

	SaveObj->SavedFaction = InCharacter->Faction;

	if (const UFrontierMasteryComponent* MasteryComp = InCharacter->GetMasteryComponent())
	{
		if (const UFrontierBackgroundDataAsset* ActiveBg = MasteryComp->GetActiveBackground())
		{
			SaveObj->ActiveBackgroundPath = FSoftObjectPath(ActiveBg);
		}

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
			SaveObj->SavedSkillLevels.Add(Skill, MasteryComp->GetSkillLevel(Skill));
		}

		SaveObj->UnlockedTechniqueTags = MasteryComp->GetGrantedTechniqueTags();
	}

	if (const UFrontierEquipmentComponent* EquipComp = InCharacter->GetEquipmentComponent())
	{
		const EFrontierEquipmentSlot AllSlots[] = {
			EFrontierEquipmentSlot::LongArm,
			EFrontierEquipmentSlot::Sidearm,
			EFrontierEquipmentSlot::PrimaryMelee,
			EFrontierEquipmentSlot::Utility
		};

		for (const EFrontierEquipmentSlot Slot : AllSlots)
		{
			FFrontierWeaponInstanceState LiveState;
			if (EquipComp->GetSlotInstanceState(Slot, LiveState) && LiveState.WeaponData)
			{
				FFrontierSavedWeaponSlot SavedSlot;
				SavedSlot.WeaponDataPath = FSoftObjectPath(LiveState.WeaponData.Get());
				SavedSlot.CurrentReloadStage = LiveState.CurrentReloadStage;
				SavedSlot.PowderDampness = LiveState.PowderDampness;
				SavedSlot.SteelCondition = LiveState.SteelCondition;
				SaveObj->SavedWeaponSlots.Add(Slot, SavedSlot);
			}
		}

		SaveObj->ActiveEquipmentSlot = EquipComp->GetActiveSlot();
		SaveObj->bIsWeaponDrawn = EquipComp->IsWeaponDrawn();
	}

	if (const UFrontierAttributeSet* AttrSet = InCharacter->GetFrontierAttributeSet())
	{
		SaveObj->SavedHealth = FMath::Clamp(AttrSet->GetHealth(), 1.0f, AttrSet->GetMaxHealth());
		SaveObj->SavedStamina = FMath::Clamp(AttrSet->GetStamina(), 0.0f, AttrSet->GetMaxStamina());
		SaveObj->SavedPosture = FMath::Clamp(AttrSet->GetPosture(), 1.0f, AttrSet->GetMaxPosture());
	}

	return SaveObj;
}

bool UFrontierGameInstance::ApplySaveGameToCharacter(
	const UFrontierSaveGame* InSaveGame,
	AFrontierCharacterBase* TargetCharacter) const
{
	if (!InSaveGame || !IsValid(TargetCharacter))
	{
		return false;
	}

	TargetCharacter->InitializeAbilitySystem();
	TargetCharacter->Faction = InSaveGame->SavedFaction;

	if (UFrontierMasteryComponent* MasteryComp = TargetCharacter->GetMasteryComponent())
	{
		if (InSaveGame->ActiveBackgroundPath.IsValid())
		{
			if (UFrontierBackgroundDataAsset* LoadedBg = Cast<UFrontierBackgroundDataAsset>(InSaveGame->ActiveBackgroundPath.TryLoad()))
			{
				MasteryComp->ApplyBackgroundPreset(LoadedBg, false);
			}
		}

		for (const TPair<EFrontierMasterySkill, float>& SkillPair : InSaveGame->SavedSkillLevels)
		{
			MasteryComp->SetSkillLevel(SkillPair.Key, SkillPair.Value);
		}

		for (const FGameplayTag& TechTag : InSaveGame->UnlockedTechniqueTags)
		{
			MasteryComp->GrantTechniqueTag(TechTag);
		}
	}

	if (UFrontierEquipmentComponent* EquipComp = TargetCharacter->GetEquipmentComponent())
	{
		if (InSaveGame->SavedWeaponSlots.Num() > 0)
		{
			EquipComp->ClearAllSlots();

			for (const TPair<EFrontierEquipmentSlot, FFrontierSavedWeaponSlot>& SlotPair : InSaveGame->SavedWeaponSlots)
			{
				UFrontierWeaponDataAsset* LoadedWeapon = Cast<UFrontierWeaponDataAsset>(SlotPair.Value.WeaponDataPath.TryLoad());
				if (LoadedWeapon)
				{
					FFrontierWeaponInstanceState RestoredState;
					RestoredState.WeaponData = LoadedWeapon;
					RestoredState.CurrentReloadStage = FMath::Clamp(SlotPair.Value.CurrentReloadStage, 0, 4);
					RestoredState.PowderDampness = FMath::Clamp(SlotPair.Value.PowderDampness, 0.0f, 1.0f);
					RestoredState.SteelCondition = FMath::Clamp(SlotPair.Value.SteelCondition, 0.0f, 1.0f);
					EquipComp->SetSlotInstanceState(SlotPair.Key, RestoredState);
				}
			}

			if (EquipComp->HasWeaponInSlot(InSaveGame->ActiveEquipmentSlot))
			{
				EquipComp->EquipSlot(InSaveGame->ActiveEquipmentSlot);
			}

			if (!InSaveGame->bIsWeaponDrawn)
			{
				EquipComp->SheatheActiveWeapon();
			}
		}
	}

	if (UFrontierMasteryComponent* MasteryComp = TargetCharacter->GetMasteryComponent())
	{
		MasteryComp->RecalculateMasteryAttributes();
	}

	if (UAbilitySystemComponent* ASC = TargetCharacter->GetAbilitySystemComponent())
	{
		if (const UFrontierAttributeSet* AttrSet = TargetCharacter->GetFrontierAttributeSet())
		{
			ASC->SetNumericAttributeBase(UFrontierAttributeSet::GetHealthAttribute(), FMath::Clamp(InSaveGame->SavedHealth, 1.0f, AttrSet->GetMaxHealth()));
			ASC->SetNumericAttributeBase(UFrontierAttributeSet::GetStaminaAttribute(), FMath::Clamp(InSaveGame->SavedStamina, 0.0f, AttrSet->GetMaxStamina()));
			ASC->SetNumericAttributeBase(UFrontierAttributeSet::GetPostureAttribute(), FMath::Clamp(InSaveGame->SavedPosture, 1.0f, AttrSet->GetMaxPosture()));
		}
	}

	return true;
}

bool UFrontierGameInstance::SaveCharacterProgressToSlot(
	const AFrontierCharacterBase* InCharacter,
	const FString& InSlotName,
	int32 InUserIndex)
{
	if (InSlotName.IsEmpty())
	{
		return false;
	}

	UFrontierSaveGame* SaveObj = CreateSaveGameFromCharacter(InCharacter);
	if (!SaveObj)
	{
		return false;
	}

	const bool bSaved = UGameplayStatics::SaveGameToSlot(SaveObj, InSlotName, InUserIndex);
	if (bSaved)
	{
		LastActiveSaveGame = SaveObj;
		UE_LOG(LogFrontier1755, Log, TEXT("Saved character progress for %s to slot '%s' (UserIndex=%d)."),
			*GetNameSafe(InCharacter), *InSlotName, InUserIndex);
	}

	return bSaved;
}

bool UFrontierGameInstance::LoadCharacterProgressFromSlot(
	AFrontierCharacterBase* TargetCharacter,
	const FString& InSlotName,
	int32 InUserIndex)
{
	if (InSlotName.IsEmpty() || !IsValid(TargetCharacter))
	{
		return false;
	}

	if (!UGameplayStatics::DoesSaveGameExist(InSlotName, InUserIndex))
	{
		return false;
	}

	UFrontierSaveGame* LoadedSave = Cast<UFrontierSaveGame>(UGameplayStatics::LoadGameFromSlot(InSlotName, InUserIndex));
	if (!LoadedSave)
	{
		return false;
	}

	LastActiveSaveGame = LoadedSave;
	const bool bApplied = ApplySaveGameToCharacter(LoadedSave, TargetCharacter);
	if (bApplied)
	{
		UE_LOG(LogFrontier1755, Log, TEXT("Loaded character progress onto %s from slot '%s' (UserIndex=%d)."),
			*GetNameSafe(TargetCharacter), *InSlotName, InUserIndex);
	}

	return bApplied;
}

bool UFrontierGameInstance::DeleteSaveSlot(const FString& InSlotName, int32 InUserIndex)
{
	if (InSlotName.IsEmpty() || !UGameplayStatics::DoesSaveGameExist(InSlotName, InUserIndex))
	{
		return false;
	}

	return UGameplayStatics::DeleteGameInSlot(InSlotName, InUserIndex);
}

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierCoreSaveLoadPersistenceAndGameModeTest,
	"Frontier1755.Core.SaveLoadRoundTripAndGameModeParity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierCoreSaveLoadPersistenceAndGameModeTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierSaveLoadTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	UFrontierGameInstance* GameInst = NewObject<UFrontierGameInstance>(GetTransientPackage());
	const FString TestSlotName = TEXT("Frontier1755_AutomationTestSlot");
	GameInst->DeleteSaveSlot(TestSlotName, 0);

	UFrontierBackgroundDataAsset* RoninBg = LoadObject<UFrontierBackgroundDataAsset>(
		nullptr,
		TEXT("/Game/Frontier1755/Data/Backgrounds/DA_BG_ExiledRonin.DA_BG_ExiledRonin"));
	if (!TestNotNull(TEXT("Loaded DA_BG_ExiledRonin from disk"), RoninBg))
	{
		TempWorld->DestroyWorld(false);
		return false;
	}

	// 1. Configure SourceChar with custom progression, partial reload checkpoint, damp powder, steel wear, and sheathed blade
	AFrontierPlayerCharacter* SourceChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	SourceChar->InitializeAbilitySystem();
	SourceChar->GetMasteryComponent()->ApplyBackgroundPreset(RoninBg, true);
	SourceChar->GetMasteryComponent()->SetSkillLevel(EFrontierMasterySkill::Blades, 78.5f);
	SourceChar->GetMasteryComponent()->GrantTechniqueTag(FrontierGameplayTags::Tech_RunningLoad);

	UFrontierEquipmentComponent* SourceEquip = SourceChar->GetEquipmentComponent();
	SourceEquip->SetReloadStageForSlot(EFrontierEquipmentSlot::LongArm, 2);
	SourceEquip->SetPowderDampnessForAllSlots(0.45f);
	SourceEquip->SetSteelConditionForSlot(EFrontierEquipmentSlot::PrimaryMelee, 0.82f);
	SourceEquip->EquipSlot(EFrontierEquipmentSlot::PrimaryMelee);
	SourceEquip->SheatheActiveWeapon();
	SourceChar->GetAbilitySystemComponent()->SetNumericAttributeBase(UFrontierAttributeSet::GetHealthAttribute(), 64.0f);

	TestTrue(TEXT("Saved SourceChar state to disk slot"), GameInst->SaveCharacterProgressToSlot(SourceChar, TestSlotName, 0));

	// 2. Spawn fresh RestoredChar and load from disk slot
	AFrontierPlayerCharacter* RestoredChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector(300.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	RestoredChar->InitializeAbilitySystem();

	TestTrue(TEXT("Loaded saved slot onto RestoredChar"), GameInst->LoadCharacterProgressFromSlot(RestoredChar, TestSlotName, 0));

	TestEqual(TEXT("Restored ActiveBackground == DA_BG_ExiledRonin"), RestoredChar->GetMasteryComponent()->GetActiveBackground(), RoninBg);
	TestTrue(TEXT("Restored Blades mastery == 78.5"), FMath::IsNearlyEqual(RestoredChar->GetMasteryComponent()->GetSkillLevel(EFrontierMasterySkill::Blades), 78.5f, 0.01f));
	TestTrue(TEXT("Restored Tech.IaijutsuDraw on ASC"), RestoredChar->GetAbilitySystemComponent()->HasMatchingGameplayTag(FrontierGameplayTags::Tech_IaijutsuDraw));
	TestTrue(TEXT("Restored Tech.RunningLoad on ASC"), RestoredChar->GetAbilitySystemComponent()->HasMatchingGameplayTag(FrontierGameplayTags::Tech_RunningLoad));
	TestEqual(TEXT("Restored LongArm reload checkpoint == 2"), RestoredChar->GetEquipmentComponent()->GetReloadStageForSlot(EFrontierEquipmentSlot::LongArm), 2);
	TestEqual(TEXT("Restored ActiveSlot == PrimaryMelee"), RestoredChar->GetEquipmentComponent()->GetActiveSlot(), EFrontierEquipmentSlot::PrimaryMelee);
	TestFalse(TEXT("Restored sheathed weapon stance"), RestoredChar->GetEquipmentComponent()->IsWeaponDrawn());
	TestTrue(TEXT("Restored State.Weapon.Sheathed tag"), RestoredChar->GetAbilitySystemComponent()->HasMatchingGameplayTag(FrontierGameplayTags::State_Weapon_Sheathed));
	TestTrue(TEXT("Restored PowderDampness == 0.45"), FMath::IsNearlyEqual(RestoredChar->GetEquipmentComponent()->GetActiveWeaponState().PowderDampness, 0.45f, 0.01f));
	TestTrue(TEXT("Restored SteelCondition == 0.82"), FMath::IsNearlyEqual(RestoredChar->GetEquipmentComponent()->GetActiveWeaponState().SteelCondition, 0.82f, 0.01f));
	TestTrue(TEXT("Restored Health == 64.0"), FMath::IsNearlyEqual(RestoredChar->GetFrontierAttributeSet()->GetHealth(), 64.0f, 0.01f));

	// Clean up test save file on disk
	TestTrue(TEXT("Cleaned up automation save slot"), GameInst->DeleteSaveSlot(TestSlotName, 0));
	TempWorld->DestroyWorld(false);

	// 3. Verify BP_FrontierGameMode derives from AFrontierGameMode
	UClass* GameModeBPClass = LoadClass<AGameModeBase>(nullptr, TEXT("/Game/Frontier1755/Blueprints/BP_FrontierGameMode.BP_FrontierGameMode_C"));
	if (TestNotNull(TEXT("Loaded BP_FrontierGameMode_C"), GameModeBPClass))
	{
		TestTrue(TEXT("BP_FrontierGameMode derives from C++ AFrontierGameMode"), GameModeBPClass->IsChildOf(AFrontierGameMode::StaticClass()));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
