// Copyright Frontier1755. All Rights Reserved.

#include "Combat/FrontierEquipmentComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Combat/FrontierWeaponActor.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "Frontier1755.h"
#include "GameFramework/Character.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "GAS/FrontierAbilitySystemComponent.h"
#include "GAS/FrontierAttributeSet.h"
#include "GameplayEffect.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#endif

UFrontierEquipmentComponent::UFrontierEquipmentComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UFrontierEquipmentComponent::BeginPlay()
{
	Super::BeginPlay();

	for (TPair<EFrontierEquipmentSlot, FFrontierWeaponInstanceState>& Pair : SlotStates)
	{
		Pair.Value.CurrentReloadStage = FMath::Clamp(Pair.Value.CurrentReloadStage, 0, 4);
		Pair.Value.PowderDampness = FMath::Clamp(Pair.Value.PowderDampness, 0.0f, 1.0f);
		Pair.Value.SteelCondition = FMath::Clamp(Pair.Value.SteelCondition, 0.0f, 1.0f);

		EnsureWeaponActorForSlot(Pair.Key);
		UpdateWeaponAttachmentForSlot(Pair.Key, false);
	}

	if (SlotStates.Contains(ActiveSlot))
	{
		EquipSlot(ActiveSlot);
	}
	else if (SlotStates.Num() > 0)
	{
		TMap<EFrontierEquipmentSlot, FFrontierWeaponInstanceState>::TConstIterator FirstSlotIt = SlotStates.CreateConstIterator();
		if (FirstSlotIt)
		{
			EquipSlot(FirstSlotIt.Key());
		}
	}

	SyncPowderDampnessGameplayTag();
}

void UFrontierEquipmentComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (TPair<EFrontierEquipmentSlot, TObjectPtr<AFrontierWeaponActor>>& Pair : SpawnedWeaponActors)
	{
		if (IsValid(Pair.Value))
		{
			Pair.Value->Destroy();
		}
	}
	SpawnedWeaponActors.Empty();

	Super::EndPlay(EndPlayReason);
}

void UFrontierEquipmentComponent::AssignWeaponToSlot(
	EFrontierEquipmentSlot InSlot,
	UFrontierWeaponDataAsset* InWeaponData,
	int32 InInitialReloadStage)
{
	if (TObjectPtr<AFrontierWeaponActor>* ExistingActorPtr = SpawnedWeaponActors.Find(InSlot))
	{
		if (IsValid(*ExistingActorPtr))
		{
			(*ExistingActorPtr)->Destroy();
		}
		SpawnedWeaponActors.Remove(InSlot);
	}

	FFrontierWeaponInstanceState NewState;
	NewState.WeaponData = InWeaponData;
	NewState.CurrentReloadStage = FMath::Clamp(InInitialReloadStage, 0, 4);
	NewState.PowderDampness = 0.0f;
	NewState.SteelCondition = 1.0f;

	SlotStates.Add(InSlot, NewState);

	const bool bIsCurrentlyActive = bHasActiveSlotEquipped && (ActiveSlot == InSlot) && bIsWeaponDrawn;
	EnsureWeaponActorForSlot(InSlot);
	UpdateWeaponAttachmentForSlot(InSlot, bIsCurrentlyActive);

	UE_LOG(LogFrontier1755, Log, TEXT("Assigned weapon '%s' to slot %d at CurrentReloadStage=%d."),
		InWeaponData ? *InWeaponData->DisplayName.ToString() : TEXT("None"),
		static_cast<int32>(InSlot),
		NewState.CurrentReloadStage);
}

void UFrontierEquipmentComponent::ClearAllSlots()
{
	for (TPair<EFrontierEquipmentSlot, TObjectPtr<AFrontierWeaponActor>>& Pair : SpawnedWeaponActors)
	{
		if (IsValid(Pair.Value))
		{
			Pair.Value->Destroy();
		}
	}

	SpawnedWeaponActors.Empty();
	SlotStates.Empty();
	bHasActiveSlotEquipped = false;
	bIsWeaponDrawn = false;
	SyncPowderDampnessGameplayTag();
}

void UFrontierEquipmentComponent::SetSlotInstanceState(EFrontierEquipmentSlot InSlot, const FFrontierWeaponInstanceState& InState)
{
	FFrontierWeaponInstanceState SanitizedState = InState;
	SanitizedState.CurrentReloadStage = FMath::Clamp(SanitizedState.CurrentReloadStage, 0, 4);
	SanitizedState.PowderDampness = FMath::Clamp(SanitizedState.PowderDampness, 0.0f, 1.0f);
	SanitizedState.SteelCondition = FMath::Clamp(SanitizedState.SteelCondition, 0.0f, 1.0f);

	SlotStates.Add(InSlot, SanitizedState);

	const bool bIsCurrentlyActive = bHasActiveSlotEquipped && (ActiveSlot == InSlot) && bIsWeaponDrawn;
	EnsureWeaponActorForSlot(InSlot);
	UpdateWeaponAttachmentForSlot(InSlot, bIsCurrentlyActive);
	SyncPowderDampnessGameplayTag();
}

bool UFrontierEquipmentComponent::GetSlotInstanceState(EFrontierEquipmentSlot InSlot, FFrontierWeaponInstanceState& OutState) const
{
	if (const FFrontierWeaponInstanceState* FoundState = SlotStates.Find(InSlot))
	{
		OutState = *FoundState;
		return true;
	}

	return false;
}

bool UFrontierEquipmentComponent::HasWeaponInSlot(EFrontierEquipmentSlot InSlot) const
{
	return SlotStates.Contains(InSlot);
}

bool UFrontierEquipmentComponent::EquipSlot(EFrontierEquipmentSlot TargetSlot)
{
	const FFrontierWeaponInstanceState* TargetState = SlotStates.Find(TargetSlot);
	if (!TargetState)
	{
		UE_LOG(LogFrontier1755, Warning, TEXT("EquipSlot failed: Slot %d has no assigned weapon state."),
			static_cast<int32>(TargetSlot));
		return false;
	}

	if (bHasActiveSlotEquipped && ActiveSlot != TargetSlot)
	{
		PreviousSlot = ActiveSlot;
		UpdateWeaponAttachmentForSlot(ActiveSlot, false);
	}

	ActiveSlot = TargetSlot;
	bHasActiveSlotEquipped = true;
	bIsWeaponDrawn = true;

	EnsureWeaponActorForSlot(ActiveSlot);
	UpdateWeaponAttachmentForSlot(ActiveSlot, true);
	SyncWeaponDrawnGameplayTags(true);

	UE_LOG(LogFrontier1755, Log, TEXT("Equipped slot %d ('%s') | CurrentReloadStage=%d | PowderDampness=%.2f | SteelCondition=%.2f"),
		static_cast<int32>(ActiveSlot),
		TargetState->WeaponData ? *TargetState->WeaponData->DisplayName.ToString() : TEXT("None"),
		TargetState->CurrentReloadStage,
		TargetState->PowderDampness,
		TargetState->SteelCondition);

	OnEquipmentSlotChanged.Broadcast(ActiveSlot, *TargetState);
	return true;
}

bool UFrontierEquipmentComponent::EquipSlotByNumber(int32 InSlotNumber)
{
	switch (InSlotNumber)
	{
	case 1:
		return EquipSlot(EFrontierEquipmentSlot::LongArm);
	case 2:
		return EquipSlot(EFrontierEquipmentSlot::Sidearm);
	case 3:
		return EquipSlot(EFrontierEquipmentSlot::PrimaryMelee);
	case 4:
		return EquipSlot(EFrontierEquipmentSlot::Utility);
	default:
		UE_LOG(LogFrontier1755, Warning, TEXT("EquipSlotByNumber received out-of-range slot number %d (expected 1..4)."), InSlotNumber);
		return false;
	}
}

bool UFrontierEquipmentComponent::QuickSwapToPreviousSlot()
{
	if (SlotStates.Contains(PreviousSlot) && PreviousSlot != ActiveSlot)
	{
		return EquipSlot(PreviousSlot);
	}

	const EFrontierEquipmentSlot FallbackOrder[] = {
		EFrontierEquipmentSlot::PrimaryMelee,
		EFrontierEquipmentSlot::Sidearm,
		EFrontierEquipmentSlot::LongArm,
		EFrontierEquipmentSlot::Utility
	};

	for (const EFrontierEquipmentSlot CandidateSlot : FallbackOrder)
	{
		if (CandidateSlot != ActiveSlot && SlotStates.Contains(CandidateSlot))
		{
			return EquipSlot(CandidateSlot);
		}
	}

	return false;
}

void UFrontierEquipmentComponent::SheatheActiveWeapon()
{
	if (!bHasActiveSlotEquipped)
	{
		return;
	}

	bIsWeaponDrawn = false;
	UpdateWeaponAttachmentForSlot(ActiveSlot, false);
	SyncWeaponDrawnGameplayTags(false);
}

void UFrontierEquipmentComponent::DrawActiveWeapon()
{
	if (!bHasActiveSlotEquipped)
	{
		return;
	}

	bIsWeaponDrawn = true;
	UpdateWeaponAttachmentForSlot(ActiveSlot, true);
	SyncWeaponDrawnGameplayTags(true);
}

void UFrontierEquipmentComponent::CommitReloadStage(int32 CompletedStageIndex)
{
	if (!bHasActiveSlotEquipped && !SlotStates.Contains(ActiveSlot))
	{
		return;
	}

	SetReloadStageForSlot(ActiveSlot, CompletedStageIndex);
}

void UFrontierEquipmentComponent::SetReloadStageForSlot(EFrontierEquipmentSlot InSlot, int32 InNewStage)
{
	FFrontierWeaponInstanceState* FoundState = SlotStates.Find(InSlot);
	if (!FoundState)
	{
		return;
	}

	const int32 ClampedStage = FMath::Clamp(InNewStage, 0, 4);
	FoundState->CurrentReloadStage = ClampedStage;

	UE_LOG(LogFrontier1755, Log, TEXT("Slot %d reload stage updated -> %d."),
		static_cast<int32>(InSlot), ClampedStage);

	OnReloadStageChanged.Broadcast(InSlot, ClampedStage);
}

void UFrontierEquipmentComponent::ConsumeChargeOnFire()
{
	SetReloadStageForSlot(ActiveSlot, 0);
}

void UFrontierEquipmentComponent::SetPowderDampnessForAllSlots(float InNewDampness)
{
	const float ClampedDampness = FMath::Clamp(InNewDampness, 0.0f, 1.0f);
	for (TPair<EFrontierEquipmentSlot, FFrontierWeaponInstanceState>& Pair : SlotStates)
	{
		Pair.Value.PowderDampness = ClampedDampness;
	}

	SyncPowderDampnessGameplayTag();
}

void UFrontierEquipmentComponent::DryAllPowder()
{
	SetPowderDampnessForAllSlots(0.0f);
}

void UFrontierEquipmentComponent::SetSteelConditionForSlot(EFrontierEquipmentSlot InSlot, float InNewCondition)
{
	if (FFrontierWeaponInstanceState* FoundState = SlotStates.Find(InSlot))
	{
		FoundState->SteelCondition = FMath::Clamp(InNewCondition, 0.0f, 1.0f);
	}
}

AFrontierWeaponActor* UFrontierEquipmentComponent::GetActiveWeaponActor() const
{
	return GetWeaponActorForSlot(ActiveSlot);
}

AFrontierWeaponActor* UFrontierEquipmentComponent::GetWeaponActorForSlot(EFrontierEquipmentSlot InSlot) const
{
	if (const TObjectPtr<AFrontierWeaponActor>* FoundActor = SpawnedWeaponActors.Find(InSlot))
	{
		return FoundActor->Get();
	}

	return nullptr;
}

UFrontierWeaponDataAsset* UFrontierEquipmentComponent::GetActiveWeaponData() const
{
	if (const FFrontierWeaponInstanceState* FoundState = SlotStates.Find(ActiveSlot))
	{
		return FoundState->WeaponData;
	}

	return nullptr;
}

FFrontierWeaponInstanceState UFrontierEquipmentComponent::GetActiveWeaponState() const
{
	if (const FFrontierWeaponInstanceState* FoundState = SlotStates.Find(ActiveSlot))
	{
		return *FoundState;
	}

	return FFrontierWeaponInstanceState();
}

int32 UFrontierEquipmentComponent::GetCurrentReloadStage() const
{
	return GetReloadStageForSlot(ActiveSlot);
}

int32 UFrontierEquipmentComponent::GetReloadStageForSlot(EFrontierEquipmentSlot InSlot) const
{
	if (const FFrontierWeaponInstanceState* FoundState = SlotStates.Find(InSlot))
	{
		return FoundState->CurrentReloadStage;
	}

	return 0;
}

bool UFrontierEquipmentComponent::IsActiveWeaponReadyToFire() const
{
	if (const FFrontierWeaponInstanceState* FoundState = SlotStates.Find(ActiveSlot))
	{
		return FoundState->IsReadyToFire();
	}

	return false;
}

const FFrontierWeaponInstanceState* UFrontierEquipmentComponent::FindSlotInstanceState(EFrontierEquipmentSlot InSlot) const
{
	return SlotStates.Find(InSlot);
}

USceneComponent* UFrontierEquipmentComponent::ResolveOwnerAttachComponent() const
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return nullptr;
	}

	if (const ACharacter* OwnerCharacter = Cast<ACharacter>(OwnerActor))
	{
		if (USkeletalMeshComponent* CharacterMesh = OwnerCharacter->GetMesh())
		{
			if (CharacterMesh->GetSkeletalMeshAsset() != nullptr)
			{
				return CharacterMesh;
			}
		}
	}

	if (USkeletalMeshComponent* SkeletalMesh = OwnerActor->FindComponentByClass<USkeletalMeshComponent>())
	{
		if (SkeletalMesh->GetSkeletalMeshAsset() != nullptr)
		{
			return SkeletalMesh;
		}
	}

	return OwnerActor->GetRootComponent();
}

AFrontierWeaponActor* UFrontierEquipmentComponent::EnsureWeaponActorForSlot(EFrontierEquipmentSlot InSlot)
{
	if (TObjectPtr<AFrontierWeaponActor>* ExistingActor = SpawnedWeaponActors.Find(InSlot))
	{
		if (IsValid(*ExistingActor))
		{
			return ExistingActor->Get();
		}
	}

	const FFrontierWeaponInstanceState* FoundState = SlotStates.Find(InSlot);
	if (!FoundState || !FoundState->WeaponData || !FoundState->WeaponData->WeaponActorClass)
	{
		return nullptr;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	AActor* OwnerActor = GetOwner();
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = OwnerActor;
	SpawnParams.Instigator = Cast<APawn>(OwnerActor);
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AFrontierWeaponActor* NewWeaponActor = World->SpawnActor<AFrontierWeaponActor>(
		FoundState->WeaponData->WeaponActorClass,
		OwnerActor ? OwnerActor->GetActorTransform() : FTransform::Identity,
		SpawnParams);

	if (NewWeaponActor)
	{
		NewWeaponActor->InitializeWeapon(FoundState->WeaponData);
		SpawnedWeaponActors.Add(InSlot, NewWeaponActor);
	}

	return NewWeaponActor;
}

void UFrontierEquipmentComponent::UpdateWeaponAttachmentForSlot(EFrontierEquipmentSlot InSlot, bool bAttachEquipped)
{
	AFrontierWeaponActor* WeaponActor = GetWeaponActorForSlot(InSlot);
	if (!WeaponActor)
	{
		return;
	}

	USceneComponent* AttachParent = ResolveOwnerAttachComponent();
	if (!AttachParent)
	{
		return;
	}

	const FFrontierWeaponInstanceState* FoundState = SlotStates.Find(InSlot);
	const UFrontierWeaponDataAsset* WeaponData = FoundState ? FoundState->WeaponData.Get() : nullptr;

	const FName TargetSocket = bAttachEquipped
		? (WeaponData ? WeaponData->EquippedSocketName : FName(TEXT("hand_r")))
		: (WeaponData ? WeaponData->HolsteredSocketName : NAME_None);

	WeaponActor->AttachToCharacterSocket(AttachParent, TargetSocket);
}

void UFrontierEquipmentComponent::SyncWeaponDrawnGameplayTags(bool bNewDrawnState)
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return;
	}

	UAbilitySystemComponent* OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor);
	if (!OwnerASC)
	{
		return;
	}

	if (bNewDrawnState)
	{
		OwnerASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Weapon_Sheathed);
		if (!OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Weapon_Drawn))
		{
			OwnerASC->AddLooseGameplayTag(FrontierGameplayTags::State_Weapon_Drawn);
		}
	}
	else
	{
		OwnerASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Weapon_Drawn);
		if (!OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Weapon_Sheathed))
		{
			OwnerASC->AddLooseGameplayTag(FrontierGameplayTags::State_Weapon_Sheathed);
		}
	}
}

void UFrontierEquipmentComponent::SyncPowderDampnessGameplayTag()
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return;
	}

	UAbilitySystemComponent* OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor);
	if (!OwnerASC)
	{
		return;
	}

	bool bAnyDampPowder = false;
	for (const TPair<EFrontierEquipmentSlot, FFrontierWeaponInstanceState>& Pair : SlotStates)
	{
		if (Pair.Value.PowderDampness > KINDA_SMALL_NUMBER)
		{
			bAnyDampPowder = true;
			break;
		}
	}

	if (bAnyDampPowder)
	{
		if (!OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::Status_Powder_Damp))
		{
			OwnerASC->AddLooseGameplayTag(FrontierGameplayTags::Status_Powder_Damp);
		}
	}
	else
	{
		OwnerASC->RemoveLooseGameplayTag(FrontierGameplayTags::Status_Powder_Damp);
	}
}

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierEquipmentReloadStagePersistenceTest,
	"Frontier1755.Milestone1.EquipmentReloadStagePersistence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierEquipmentReloadStagePersistenceTest::RunTest(const FString& Parameters)
{
	UFrontierWeaponDataAsset* LongRifleData = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage());
	LongRifleData->DisplayName = FText::FromString(TEXT("Pennsylvania Long Rifle"));
	LongRifleData->AllowedSlot = EFrontierEquipmentSlot::LongArm;
	LongRifleData->Category = EFrontierWeaponCategory::LongRifle;
	LongRifleData->GoverningSkill = EFrontierMasterySkill::Rifle;
	LongRifleData->bIsFirearm = true;

	UFrontierWeaponDataAsset* TomahawkData = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage());
	TomahawkData->DisplayName = FText::FromString(TEXT("Iron Trade Tomahawk"));
	TomahawkData->AllowedSlot = EFrontierEquipmentSlot::PrimaryMelee;
	TomahawkData->Category = EFrontierWeaponCategory::TomahawkClub;
	TomahawkData->GoverningSkill = EFrontierMasterySkill::TomahawkClub;
	TomahawkData->bIsFirearm = false;

	UFrontierEquipmentComponent* EquipmentComp = NewObject<UFrontierEquipmentComponent>(GetTransientPackage());
	EquipmentComp->AssignWeaponToSlot(EFrontierEquipmentSlot::LongArm, LongRifleData, 1);
	EquipmentComp->AssignWeaponToSlot(EFrontierEquipmentSlot::PrimaryMelee, TomahawkData, 4);

	// 1. Equip Slot 1 (LongArm) at CurrentReloadStage = 1
	TestTrue(TEXT("Equip Slot 1 (LongArm) succeeds"), EquipmentComp->EquipSlot(EFrontierEquipmentSlot::LongArm));
	TestEqual(TEXT("Active slot is Slot 1 (LongArm)"), EquipmentComp->GetActiveSlot(), EFrontierEquipmentSlot::LongArm);
	TestEqual(TEXT("Slot 1 initial CurrentReloadStage is 1"), EquipmentComp->GetCurrentReloadStage(), 1);
	TestFalse(TEXT("Slot 1 at stage 1 is not ready to fire"), EquipmentComp->IsActiveWeaponReadyToFire());

	// 2. Swap to Slot 3 (PrimaryMelee)
	TestTrue(TEXT("Swap to Slot 3 (PrimaryMelee) succeeds"), EquipmentComp->EquipSlot(EFrontierEquipmentSlot::PrimaryMelee));
	TestEqual(TEXT("Active slot is Slot 3 (PrimaryMelee)"), EquipmentComp->GetActiveSlot(), EFrontierEquipmentSlot::PrimaryMelee);
	TestEqual(TEXT("Previous slot tracks Slot 1 (LongArm)"), EquipmentComp->GetPreviousSlot(), EFrontierEquipmentSlot::LongArm);
	TestEqual(TEXT("Holstered Slot 1 retains CurrentReloadStage == 1"), EquipmentComp->GetReloadStageForSlot(EFrontierEquipmentSlot::LongArm), 1);

	// 3. Swap back to Slot 1 (LongArm) and verify CurrentReloadStage == 1 is preserved
	TestTrue(TEXT("Swap back to Slot 1 (LongArm) succeeds"), EquipmentComp->EquipSlot(EFrontierEquipmentSlot::LongArm));
	TestEqual(TEXT("Active slot returned to Slot 1 (LongArm)"), EquipmentComp->GetActiveSlot(), EFrontierEquipmentSlot::LongArm);
	TestEqual(TEXT("Slot 1 CurrentReloadStage preserved as 1 after slot round-trip"), EquipmentComp->GetCurrentReloadStage(), 1);

	// 4. Verify staged reload checkpoints and firing discharge
	EquipmentComp->CommitReloadStage(4);
	TestEqual(TEXT("Slot 1 CurrentReloadStage committed to 4"), EquipmentComp->GetCurrentReloadStage(), 4);
	TestTrue(TEXT("Slot 1 at stage 4 is ready to fire"), EquipmentComp->IsActiveWeaponReadyToFire());

	EquipmentComp->ConsumeChargeOnFire();
	TestEqual(TEXT("Firing resets CurrentReloadStage to 0"), EquipmentComp->GetCurrentReloadStage(), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierAttributeSetClampingAndMetaDamageTest,
	"Frontier1755.Milestone1.AttributeSetClampingAndMetaDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierAttributeSetClampingAndMetaDamageTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierMilestone1TestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient test world created"), TempWorld))
	{
		return false;
	}

	AActor* TestActor = TempWorld->SpawnActor<AActor>();
	UFrontierAbilitySystemComponent* ASC = NewObject<UFrontierAbilitySystemComponent>(TestActor, TEXT("TestFrontierASC"));
	ASC->RegisterComponent();

	UFrontierAttributeSet* AttrSet = NewObject<UFrontierAttributeSet>(TestActor, TEXT("TestFrontierAttrSet"));
	ASC->AddAttributeSetSubobject(AttrSet);
	ASC->InitAbilityActorInfo(TestActor, TestActor);

	// Verify defaults
	TestEqual(TEXT("Default Health == 100.0"), AttrSet->GetHealth(), 100.0f);
	TestEqual(TEXT("Default Stamina == 100.0"), AttrSet->GetStamina(), 100.0f);
	TestEqual(TEXT("Default Posture == 100.0"), AttrSet->GetPosture(), 100.0f);
	TestEqual(TEXT("Default ReloadSpeedMult == 1.0"), AttrSet->GetReloadSpeedMult(), 1.0f);
	TestEqual(TEXT("Default AimSwayMult == 1.0"), AttrSet->GetAimSwayMult(), 1.0f);
	TestEqual(TEXT("Default ParryWindowBonus == 0.0"), AttrSet->GetParryWindowBonus(), 0.0f);

	// Verify mastery clamping bounds
	ASC->SetNumericAttributeBase(UFrontierAttributeSet::GetReloadSpeedMultAttribute(), 2.5f);
	TestEqual(TEXT("ReloadSpeedMult clamped to 1.45 max"), AttrSet->GetReloadSpeedMult(), 1.45f);

	ASC->SetNumericAttributeBase(UFrontierAttributeSet::GetAimSwayMultAttribute(), 0.1f);
	TestEqual(TEXT("AimSwayMult clamped to 0.35 min"), AttrSet->GetAimSwayMult(), 0.35f);

	ASC->SetNumericAttributeBase(UFrontierAttributeSet::GetParryWindowBonusAttribute(), 0.25f);
	TestEqual(TEXT("ParryWindowBonus clamped to 0.06 max"), AttrSet->GetParryWindowBonus(), 0.06f);

	// Verify IncomingPostureDamage -> Posture break grants State.Combat.PostureBroken and resets Posture to 50%
	UGameplayEffect* PostureDamageGE = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
	PostureDamageGE->DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayModifierInfo& PostureMod = PostureDamageGE->Modifiers.AddDefaulted_GetRef();
	PostureMod.Attribute = UFrontierAttributeSet::GetIncomingPostureDamageAttribute();
	PostureMod.ModifierOp = EGameplayModOp::Additive;
	PostureMod.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(100.0f));

	FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
	ASC->ApplyGameplayEffectToSelf(PostureDamageGE, 1.0f, Context);

	TestEqual(TEXT("IncomingPostureDamage zeroed after execution"), AttrSet->GetIncomingPostureDamage(), 0.0f);
	TestTrue(TEXT("State.Combat.PostureBroken granted on posture break"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken));
	TestEqual(TEXT("Posture reset to MaxPosture * 0.5f (50.0)"), AttrSet->GetPosture(), 50.0f);

	// Verify IncomingHealthDamage -> Health <= 0 grants State.Combat.Dead
	UGameplayEffect* HealthDamageGE = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
	HealthDamageGE->DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayModifierInfo& HealthMod = HealthDamageGE->Modifiers.AddDefaulted_GetRef();
	HealthMod.Attribute = UFrontierAttributeSet::GetIncomingHealthDamageAttribute();
	HealthMod.ModifierOp = EGameplayModOp::Additive;
	HealthMod.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(125.0f));

	ASC->ApplyGameplayEffectToSelf(HealthDamageGE, 1.0f, Context);

	TestEqual(TEXT("IncomingHealthDamage zeroed after execution"), AttrSet->GetIncomingHealthDamage(), 0.0f);
	TestEqual(TEXT("Health clamped to 0.0"), AttrSet->GetHealth(), 0.0f);
	TestTrue(TEXT("State.Combat.Dead granted when Health reaches 0"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead));

	TempWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
