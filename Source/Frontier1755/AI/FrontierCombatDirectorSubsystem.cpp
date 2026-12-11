// Copyright Frontier1755. All Rights Reserved.

#include "AI/FrontierCombatDirectorSubsystem.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "Frontier1755.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "AI/FrontierAICharacter.h"
#include "AI/FrontierAIController.h"
#include "Character/FrontierPlayerCharacter.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponActor.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GAS/FrontierAbilitySystemComponent.h"
#include "GAS/FrontierAttributeSet.h"
#include "Misc/AutomationTest.h"
#include "Progression/FrontierBackgroundDataAsset.h"
#include "Progression/FrontierCampfireActor.h"
#include "Progression/FrontierMasteryComponent.h"
#include "UObject/Package.h"
#endif

void UFrontierCombatDirectorSubsystem::RegisterCombatant(AActor* CombatantActor)
{
	if (!IsValid(CombatantActor))
	{
		return;
	}

	RegisteredCombatants.RemoveAll([](const TWeakObjectPtr<AActor>& Entry)
	{
		return !Entry.IsValid();
	});

	RegisteredCombatants.AddUnique(CombatantActor);
}

void UFrontierCombatDirectorSubsystem::UnregisterCombatant(AActor* CombatantActor)
{
	if (!CombatantActor)
	{
		return;
	}

	ReleaseMeleeAttackToken(CombatantActor);
	RegisteredCombatants.Remove(CombatantActor);
}

bool UFrontierCombatDirectorSubsystem::RequestMeleeAttackToken(AActor* RequesterActor, AActor* TargetActor)
{
	PruneInvalidTokenHolders();

	if (!IsCombatantEligibleForMeleeToken(RequesterActor))
	{
		ReleaseMeleeAttackToken(RequesterActor);
		return false;
	}

	if (TargetActor)
	{
		if (const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor))
		{
			if (TargetASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
			{
				ReleaseMeleeAttackToken(RequesterActor);
				return false;
			}
		}
	}

	RegisterCombatant(RequesterActor);
	const double CurrentTime = GetWorldTimeSeconds();

	if (double* ExistingTimestamp = ActiveMeleeTokenTimestamps.Find(RequesterActor))
	{
		*ExistingTimestamp = CurrentTime;
		return true;
	}

	const int32 ClampedMaxTokens = FMath::Max(MaxSimultaneousMeleeTokens, 1);
	if (ActiveMeleeTokenTimestamps.Num() < ClampedMaxTokens)
	{
		ActiveMeleeTokenTimestamps.Add(RequesterActor, CurrentTime);
		UE_LOG(LogFrontier1755, Log, TEXT("CombatDirector granted melee token to %s (%d/%d active)."),
			*GetNameSafe(RequesterActor),
			ActiveMeleeTokenTimestamps.Num(),
			ClampedMaxTokens);
		return true;
	}

	return false;
}

void UFrontierCombatDirectorSubsystem::ReleaseMeleeAttackToken(AActor* HolderActor)
{
	if (!HolderActor)
	{
		return;
	}

	if (ActiveMeleeTokenTimestamps.Remove(HolderActor) > 0)
	{
		UE_LOG(LogFrontier1755, Log, TEXT("CombatDirector released melee token from %s (%d/%d active)."),
			*GetNameSafe(HolderActor),
			ActiveMeleeTokenTimestamps.Num(),
			FMath::Max(MaxSimultaneousMeleeTokens, 1));
	}
}

bool UFrontierCombatDirectorSubsystem::HasMeleeAttackToken(const AActor* CombatantActor) const
{
	if (!IsCombatantEligibleForMeleeToken(CombatantActor))
	{
		return false;
	}

	const TWeakObjectPtr<AActor> WeakKey(const_cast<AActor*>(CombatantActor));
	if (const double* GrantTimestamp = ActiveMeleeTokenTimestamps.Find(WeakKey))
	{
		const double Elapsed = GetWorldTimeSeconds() - *GrantTimestamp;
		return Elapsed <= static_cast<double>(TokenLeaseDurationSeconds);
	}

	return false;
}

int32 UFrontierCombatDirectorSubsystem::GetActiveMeleeTokenCount()
{
	PruneInvalidTokenHolders();
	return ActiveMeleeTokenTimestamps.Num();
}

FVector UFrontierCombatDirectorSubsystem::ComputeFlankingPerimeterLocation(
	const AActor* FlankerActor,
	const AActor* TargetActor) const
{
	if (!IsValid(FlankerActor))
	{
		return FVector::ZeroVector;
	}

	if (!IsValid(TargetActor))
	{
		return FlankerActor->GetActorLocation();
	}

	const FVector TargetLoc = TargetActor->GetActorLocation();
	const FVector FlankerLoc = FlankerActor->GetActorLocation();

	// Anchor flanking arc around the active melee rusher's engagement vector (or target facing fallback)
	FVector ReferenceDir = TargetActor->GetActorForwardVector().GetSafeNormal2D();
	for (const TPair<TWeakObjectPtr<AActor>, double>& ActivePair : ActiveMeleeTokenTimestamps)
	{
		if (const AActor* ActiveRusher = ActivePair.Key.Get())
		{
			const FVector DirToRusher = (ActiveRusher->GetActorLocation() - TargetLoc).GetSafeNormal2D();
			if (!DirToRusher.IsNearlyZero())
			{
				ReferenceDir = DirToRusher;
				break;
			}
		}
	}
	if (ReferenceDir.IsNearlyZero())
	{
		ReferenceDir = FVector::ForwardVector;
	}

	auto ComputeSignedAngleFromRef = [&TargetLoc, &ReferenceDir](const AActor* ActorToMeasure) -> float
	{
		const FVector Radial = (ActorToMeasure->GetActorLocation() - TargetLoc).GetSafeNormal2D();
		if (Radial.IsNearlyZero())
		{
			return 0.0f;
		}
		const float Dot = FVector::DotProduct(ReferenceDir, Radial);
		const float CrossZ = FVector::CrossProduct(ReferenceDir, Radial).Z;
		return FMath::RadiansToDegrees(FMath::Atan2(CrossZ, Dot));
	};

	// Collect and sort all waiting flankers by signed bearing so each takes its nearest flank side without crossing
	TArray<const AActor*> WaitingFlankers;
	for (const TWeakObjectPtr<AActor>& Entry : RegisteredCombatants)
	{
		const AActor* Candidate = Entry.Get();
		if (IsValid(Candidate) && !HasMeleeAttackToken(Candidate) && IsCombatantEligibleForMeleeToken(Candidate))
		{
			WaitingFlankers.AddUnique(Candidate);
		}
	}

	if (!WaitingFlankers.Contains(FlankerActor))
	{
		WaitingFlankers.Add(FlankerActor);
	}

	WaitingFlankers.Sort([&ComputeSignedAngleFromRef](const AActor& A, const AActor& B)
	{
		return ComputeSignedAngleFromRef(&A) < ComputeSignedAngleFromRef(&B);
	});

	const int32 FlankerIndex = WaitingFlankers.IndexOfByKey(FlankerActor);
	const int32 TotalFlankers = FMath::Max(WaitingFlankers.Num(), 1);

	float AngleOffsetDegrees = 0.0f;
	if (TotalFlankers == 1)
	{
		AngleOffsetDegrees = (ComputeSignedAngleFromRef(FlankerActor) >= 0.0f) ? 85.0f : -85.0f;
	}
	else
	{
		// Distribute flankers evenly across [-85 deg .. +85 deg] or wider arc relative to the active frontal rusher
		const float ArcHalfSpan = FMath::Min(85.0f + static_cast<float>(TotalFlankers - 2) * 35.0f, 150.0f);
		const float Alpha = static_cast<float>(FlankerIndex) / static_cast<float>(TotalFlankers - 1);
		AngleOffsetDegrees = FMath::Lerp(-ArcHalfSpan, ArcHalfSpan, Alpha);
	}

	const FVector RotatedDir = ReferenceDir.RotateAngleAxis(AngleOffsetDegrees, FVector::UpVector);

	const float SafeRadius = FMath::Max(PerimeterHoldRadiusCm, 180.0f);
	return FVector(
		TargetLoc.X + RotatedDir.X * SafeRadius,
		TargetLoc.Y + RotatedDir.Y * SafeRadius,
		FlankerLoc.Z);
}

void UFrontierCombatDirectorSubsystem::PruneInvalidTokenHolders()
{
	const double CurrentTime = GetWorldTimeSeconds();
	for (TMap<TWeakObjectPtr<AActor>, double>::TIterator It = ActiveMeleeTokenTimestamps.CreateIterator(); It; ++It)
	{
		const AActor* Holder = It.Key().Get();
		const bool bLeaseExpired = (CurrentTime - It.Value()) > static_cast<double>(TokenLeaseDurationSeconds);
		if (bLeaseExpired || !IsCombatantEligibleForMeleeToken(Holder))
		{
			It.RemoveCurrent();
		}
	}
}

bool UFrontierCombatDirectorSubsystem::IsCombatantEligibleForMeleeToken(const AActor* CandidateActor)
{
	if (!IsValid(CandidateActor))
	{
		return false;
	}

	if (const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(CandidateActor))
	{
		if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead) ||
			ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken))
		{
			return false;
		}
	}

	return true;
}

double UFrontierCombatDirectorSubsystem::GetWorldTimeSeconds() const
{
	if (const UWorld* World = GetWorld())
	{
		return World->GetTimeSeconds();
	}

	return 0.0;
}

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierM4RifleSmokeBreaksAISightlineTest,
	"Frontier1755.Milestone4.RifleSmokeVolumeBreaksAISightline",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierM4RifleSmokeBreaksAISightlineTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierM4SmokeSightTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	AFrontierPlayerCharacter* PlayerChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector(0.0f, 0.0f, 88.0f), FRotator::ZeroRotator);
	AFrontierAICharacter* BritishRegular = TempWorld->SpawnActor<AFrontierAICharacter>(FVector(1500.0f, 0.0f, 88.0f), FRotator(0.0f, 180.0f, 0.0f));
	AFrontierAIController* AIController = TempWorld->SpawnActor<AFrontierAIController>(FVector::ZeroVector, FRotator::ZeroRotator);

	PlayerChar->InitializeAbilitySystem();
	BritishRegular->InitializeAbilitySystem();
	AIController->Possess(BritishRegular);

	UFrontierWeaponDataAsset* LongRifle = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage(), TEXT("M4Test_LongRifle"));
	LongRifle->DisplayName = FText::FromString(TEXT("Pennsylvania Long Rifle"));
	LongRifle->AllowedSlot = EFrontierEquipmentSlot::LongArm;
	LongRifle->Category = EFrontierWeaponCategory::LongRifle;
	LongRifle->GoverningSkill = EFrontierMasterySkill::Rifle;
	LongRifle->bIsFirearm = true;
	LongRifle->EffectiveRangeCm = 8000.0f;
	LongRifle->BaseSpreadDegrees = 0.0f;
	LongRifle->BaseMisfireChance = 0.0f;
	LongRifle->BaseHealthDamage = 40.0f;

	PlayerChar->GetEquipmentComponent()->AssignWeaponToSlot(EFrontierEquipmentSlot::LongArm, LongRifle, 4);
	PlayerChar->GetEquipmentComponent()->EquipSlot(EFrontierEquipmentSlot::LongArm);

	// 1. Before rifle discharge: clear unobstructed sightline
	TestTrue(TEXT("AI initially has clear sightline to Player"), AIController->HasClearSightlineToTarget(PlayerChar));
	AIController->SetCombatTarget(PlayerChar);
	AIController->EvaluateTacticalCombatStep(0.05f);
	TestTrue(TEXT("AI controller tracks active line of sight before gunsmoke"), AIController->HasLineOfSightToCombatTarget());

	// 2. Fire Long Rifle -> spawns 350 cm AFrontierSmokeVolume around shooter, granting Status.ObscuredBySmoke
	TestTrue(TEXT("Player fired Long Rifle"), PlayerChar->GetFrontierAbilitySystemComponent()->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_Primary));
	TestTrue(
		TEXT("Firing rifle inside 350 cm gunsmoke grants Status.ObscuredBySmoke"),
		PlayerChar->GetAbilitySystemComponent()->HasMatchingGameplayTag(FrontierGameplayTags::Status_ObscuredBySmoke));

	// 3. Verify AI sightline is broken by Status.ObscuredBySmoke & AFrontierSmokeVolume
	TestFalse(TEXT("AFrontierSmokeVolume breaks AI sightline"), AIController->HasClearSightlineToTarget(PlayerChar));
	AIController->EvaluateTacticalCombatStep(0.05f);
	TestFalse(TEXT("AI loses active line-of-sight lock on smoke-obscured player"), AIController->HasLineOfSightToCombatTarget());
	TestEqual(TEXT("AI transitions to SightObscuredSearching"), AIController->GetCurrentCombatRole(), EFrontierAICombatRole::SightObscuredSearching);

	TempWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierM4CampfirePowderResetAndHotSwapTest,
	"Frontier1755.Milestone4.CampfireResetsPowderDampnessAndHotSwaps5Backgrounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierM4CampfirePowderResetAndHotSwapTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierM4CampfireTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	AFrontierPlayerCharacter* PlayerChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector(0.0f, 0.0f, 88.0f), FRotator::ZeroRotator);
	AFrontierCampfireActor* Campfire = TempWorld->SpawnActor<AFrontierCampfireActor>(FVector(120.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	PlayerChar->InitializeAbilitySystem();

	auto MakeWeapon = [](const TCHAR* Name, EFrontierEquipmentSlot Slot, EFrontierWeaponCategory Cat, EFrontierMasterySkill Skill, bool bFirearm)
	{
		UFrontierWeaponDataAsset* Wep = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage(), Name);
		Wep->DisplayName = FText::FromString(Name);
		Wep->AllowedSlot = Slot;
		Wep->Category = Cat;
		Wep->GoverningSkill = Skill;
		Wep->bIsFirearm = bFirearm;
		return Wep;
	};

	UFrontierWeaponDataAsset* LongRifle = MakeWeapon(TEXT("M4_Wep_LongRifle"), EFrontierEquipmentSlot::LongArm, EFrontierWeaponCategory::LongRifle, EFrontierMasterySkill::Rifle, true);
	UFrontierWeaponDataAsset* BrownBess = MakeWeapon(TEXT("M4_Wep_BrownBess"), EFrontierEquipmentSlot::LongArm, EFrontierWeaponCategory::SmoothboreMusket, EFrontierMasterySkill::Musket, true);
	UFrontierWeaponDataAsset* Longbow = MakeWeapon(TEXT("M4_Wep_AshLongbow"), EFrontierEquipmentSlot::LongArm, EFrontierWeaponCategory::Bow, EFrontierMasterySkill::Bow, false);
	UFrontierWeaponDataAsset* Pistol = MakeWeapon(TEXT("M4_Wep_FlintlockPistol"), EFrontierEquipmentSlot::Sidearm, EFrontierWeaponCategory::FlintlockPistol, EFrontierMasterySkill::Pistol, true);
	UFrontierWeaponDataAsset* Katana = MakeWeapon(TEXT("M4_Wep_Katana"), EFrontierEquipmentSlot::PrimaryMelee, EFrontierWeaponCategory::Blade, EFrontierMasterySkill::Blades, false);
	UFrontierWeaponDataAsset* Saber = MakeWeapon(TEXT("M4_Wep_OfficerSaber"), EFrontierEquipmentSlot::PrimaryMelee, EFrontierWeaponCategory::Blade, EFrontierMasterySkill::Blades, false);
	UFrontierWeaponDataAsset* Tomahawk = MakeWeapon(TEXT("M4_Wep_Tomahawk"), EFrontierEquipmentSlot::PrimaryMelee, EFrontierWeaponCategory::TomahawkClub, EFrontierMasterySkill::TomahawkClub, false);

	struct FBgSpec
	{
		const TCHAR* AssetName;
		EFrontierMasterySkill PrimarySkill;
		float PrimaryLevel;
		FGameplayTag InnateTech;
		UFrontierWeaponDataAsset* LongArmWep;
		UFrontierWeaponDataAsset* SidearmWep;
		UFrontierWeaponDataAsset* MeleeWep;
		EFrontierEquipmentSlot InitialSlot;
	};

	const FBgSpec BgSpecs[5] = {
		{ TEXT("DA_BG_FrontierLonghunter"), EFrontierMasterySkill::Rifle, 50.0f, FrontierGameplayTags::Tech_RunningLoad.GetTag(), LongRifle, nullptr, Tomahawk, EFrontierEquipmentSlot::LongArm },
		{ TEXT("DA_BG_ExiledRonin"), EFrontierMasterySkill::Blades, 60.0f, FrontierGameplayTags::Tech_IaijutsuDraw.GetTag(), Longbow, nullptr, Katana, EFrontierEquipmentSlot::PrimaryMelee },
		{ TEXT("DA_BG_RedcoatDeserter"), EFrontierMasterySkill::Musket, 45.0f, FrontierGameplayTags::Tech_BayonetHook.GetTag(), BrownBess, Pistol, Saber, EFrontierEquipmentSlot::LongArm },
		{ TEXT("DA_BG_WoodlandScout"), EFrontierMasterySkill::Bow, 55.0f, FrontierGameplayTags::Tech_RunningLoad.GetTag(), Longbow, nullptr, Tomahawk, EFrontierEquipmentSlot::LongArm },
		{ TEXT("DA_BG_FrenchVoyageur"), EFrontierMasterySkill::Pistol, 50.0f, FrontierGameplayTags::Tech_OffHandPistolShot.GetTag(), BrownBess, Pistol, Tomahawk, EFrontierEquipmentSlot::Sidearm }
	};

	Campfire->AvailableBackgroundPresets.Empty();
	for (int32 Idx = 0; Idx < 5; ++Idx)
	{
		UFrontierBackgroundDataAsset* Bg = NewObject<UFrontierBackgroundDataAsset>(GetTransientPackage(), BgSpecs[Idx].AssetName);
		Bg->BackgroundName = FText::FromString(BgSpecs[Idx].AssetName);
		Bg->StartingSkillLevels.Add(BgSpecs[Idx].PrimarySkill, BgSpecs[Idx].PrimaryLevel);
		Bg->InnateTechniqueTags.AddTag(BgSpecs[Idx].InnateTech);
		if (BgSpecs[Idx].LongArmWep)
		{
			Bg->StartingLoadout.Add(EFrontierEquipmentSlot::LongArm, BgSpecs[Idx].LongArmWep);
		}
		if (BgSpecs[Idx].SidearmWep)
		{
			Bg->StartingLoadout.Add(EFrontierEquipmentSlot::Sidearm, BgSpecs[Idx].SidearmWep);
		}
		if (BgSpecs[Idx].MeleeWep)
		{
			Bg->StartingLoadout.Add(EFrontierEquipmentSlot::PrimaryMelee, BgSpecs[Idx].MeleeWep);
		}
		Bg->InitialEquippedSlot = BgSpecs[Idx].InitialSlot;
		Campfire->AvailableBackgroundPresets.Add(Bg);
	}

	TestEqual(TEXT("Campfire configured with all 5 DA_BG_* presets"), Campfire->GetBackgroundPresetCount(), 5);

	UFrontierEquipmentComponent* EquipComp = PlayerChar->GetEquipmentComponent();
	UFrontierMasteryComponent* MasteryComp = PlayerChar->GetMasteryComponent();
	UAbilitySystemComponent* ASC = PlayerChar->GetAbilitySystemComponent();

	// Apply initial preset, soak powder via creek dampness, then interact with Campfire to verify PowderDampness -> 0.0f
	TestTrue(TEXT("Applied preset 0"), Campfire->HotSwapBackgroundByIndex(PlayerChar, 0));
	EquipComp->SetPowderDampnessForAllSlots(0.80f);
	TestEqual(TEXT("Powder soaked to 0.80"), EquipComp->GetActiveWeaponState().PowderDampness, 0.80f);
	TestTrue(TEXT("Status.Powder.Damp granted while powder soaked"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::Status_Powder_Damp));

	TestTrue(TEXT("Campfire interaction succeeded"), Campfire->InteractWithCampfire(PlayerChar));
	TestEqual(TEXT("Campfire reset PowderDampness == 0.0f"), EquipComp->GetActiveWeaponState().PowderDampness, 0.0f);
	TestFalse(TEXT("Campfire cleared Status.Powder.Damp"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::Status_Powder_Damp));

	// Hot-swap sequentially across all 5 DA_BG_* presets and verify loadout, innate Tech.*, skill levels, and dry powder
	for (int32 Idx = 0; Idx < 5; ++Idx)
	{
		EquipComp->SetPowderDampnessForAllSlots(0.65f);
		TestTrue(TEXT("Hot-swapped background preset at Campfire"), Campfire->HotSwapBackgroundByIndex(PlayerChar, Idx));

		UFrontierBackgroundDataAsset* ExpectedBg = Campfire->GetBackgroundPresetAt(Idx);
		TestEqual(TEXT("Active background matches selected DA_BG_* preset"), MasteryComp->GetActiveBackground(), ExpectedBg);
		TestEqual(TEXT("PowderDampness reset to 0.0f on background hot-swap"), EquipComp->GetActiveWeaponState().PowderDampness, 0.0f);
		TestEqual(TEXT("Primary mastery skill applied"), MasteryComp->GetSkillLevel(BgSpecs[Idx].PrimarySkill), BgSpecs[Idx].PrimaryLevel);
		TestTrue(TEXT("Innate Tech.* tag active on ASC"), ASC->HasMatchingGameplayTag(BgSpecs[Idx].InnateTech));
		TestEqual(TEXT("InitialEquippedSlot drawn"), EquipComp->GetActiveSlot(), BgSpecs[Idx].InitialSlot);
	}

	TempWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierM4CombatDirectorSingleTokenAndPerimeterTest,
	"Frontier1755.Milestone4.CombatDirectorSingleMeleeTokenAndFlankPerimeter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierM4CombatDirectorSingleTokenAndPerimeterTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierM4DirectorTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	UFrontierCombatDirectorSubsystem* Director = TempWorld->GetSubsystem<UFrontierCombatDirectorSubsystem>();
	if (!TestNotNull(TEXT("UFrontierCombatDirectorSubsystem active on world"), Director))
	{
		TempWorld->DestroyWorld(false);
		return false;
	}

	AFrontierPlayerCharacter* PlayerTarget = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector(0.0f, 0.0f, 88.0f), FRotator::ZeroRotator);
	PlayerTarget->InitializeAbilitySystem();

	UFrontierWeaponDataAsset* Saber = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage(), TEXT("M4Dir_Saber"));
	Saber->AllowedSlot = EFrontierEquipmentSlot::PrimaryMelee;
	Saber->Category = EFrontierWeaponCategory::Blade;
	Saber->bIsFirearm = false;

	const FVector SpawnOffsets[3] = {
		FVector(480.0f, 0.0f, 88.0f),
		FVector(340.0f, 340.0f, 88.0f),
		FVector(340.0f, -340.0f, 88.0f)
	};

	AFrontierAICharacter* SquadPawns[3] = { nullptr, nullptr, nullptr };
	AFrontierAIController* SquadControllers[3] = { nullptr, nullptr, nullptr };

	for (int32 Idx = 0; Idx < 3; ++Idx)
	{
		const FRotator FacingPlayer = (PlayerTarget->GetActorLocation() - SpawnOffsets[Idx]).Rotation();
		SquadPawns[Idx] = TempWorld->SpawnActor<AFrontierAICharacter>(SpawnOffsets[Idx], FacingPlayer);
		SquadPawns[Idx]->Faction = (Idx < 2) ? EFrontierFaction::British : EFrontierFaction::Indigenous;
		SquadPawns[Idx]->bPreferMeleeRush = true;
		SquadPawns[Idx]->InitializeAbilitySystem();
		SquadPawns[Idx]->GetEquipmentComponent()->AssignWeaponToSlot(EFrontierEquipmentSlot::PrimaryMelee, Saber, 4);
		SquadPawns[Idx]->GetEquipmentComponent()->EquipSlot(EFrontierEquipmentSlot::PrimaryMelee);

		SquadControllers[Idx] = TempWorld->SpawnActor<AFrontierAIController>(FVector::ZeroVector, FRotator::ZeroRotator);
		SquadControllers[Idx]->bPreferMeleeRush = true;
		SquadControllers[Idx]->Possess(SquadPawns[Idx]);
		SquadControllers[Idx]->SetCombatTarget(PlayerTarget);
	}

	// Step all 3 AI controllers simultaneously
	for (int32 Idx = 0; Idx < 3; ++Idx)
	{
		SquadControllers[Idx]->EvaluateTacticalCombatStep(0.05f);
	}

	TestEqual(TEXT("CombatDirector limits active melee tokens strictly to 1"), Director->GetActiveMeleeTokenCount(), 1);

	int32 MeleeRusherCount = 0;
	int32 PerimeterFlankerCount = 0;
	AFrontierAICharacter* ActiveRusherPawn = nullptr;
	TArray<FVector> PerimeterTargets;

	for (int32 Idx = 0; Idx < 3; ++Idx)
	{
		if (SquadControllers[Idx]->GetCurrentCombatRole() == EFrontierAICombatRole::MeleeRusher)
		{
			++MeleeRusherCount;
			ActiveRusherPawn = SquadPawns[Idx];
			TestTrue(TEXT("MeleeRusher holds active CombatDirector token"), Director->HasMeleeAttackToken(SquadPawns[Idx]));
		}
		else if (SquadControllers[Idx]->GetCurrentCombatRole() == EFrontierAICombatRole::HoldingFlankPerimeter)
		{
			++PerimeterFlankerCount;
			TestFalse(TEXT("Flanking AI does not hold melee token"), Director->HasMeleeAttackToken(SquadPawns[Idx]));

			const FVector PerimeterLoc = SquadControllers[Idx]->GetAssignedPerimeterLocation();
			const float PerimeterRadius2D = FVector::Dist2D(PlayerTarget->GetActorLocation(), PerimeterLoc);
			TestTrue(
				TEXT("Flanker assigned perimeter hold position at ~420 cm standoff radius"),
				FMath::IsNearlyEqual(PerimeterRadius2D, Director->PerimeterHoldRadiusCm, 2.0f));
			PerimeterTargets.Add(PerimeterLoc);
		}
	}

	TestEqual(TEXT("Exactly 1 active MeleeRusher"), MeleeRusherCount, 1);
	TestEqual(TEXT("Remaining 2 flanking AI hold perimeter"), PerimeterFlankerCount, 2);
	if (PerimeterTargets.Num() == 2)
	{
		TestTrue(TEXT("Flanking AI fan out to distinct perimeter positions (> 200 cm apart)"),
			FVector::Dist2D(PerimeterTargets[0], PerimeterTargets[1]) > 200.0f);
	}

	// Break posture on the active melee rusher -> token automatically recycles to exactly 1 waiting flanker
	if (TestNotNull(TEXT("Active melee rusher identified"), ActiveRusherPawn))
	{
		ActiveRusherPawn->GetFrontierAbilitySystemComponent()->TriggerPostureBreak();
		for (int32 Idx = 0; Idx < 3; ++Idx)
		{
			SquadControllers[Idx]->EvaluateTacticalCombatStep(0.05f);
		}

		TestFalse(TEXT("Posture-broken rusher lost melee token"), Director->HasMeleeAttackToken(ActiveRusherPawn));
		TestEqual(TEXT("CombatDirector promoted exactly 1 new melee rusher"), Director->GetActiveMeleeTokenCount(), 1);
	}

	TempWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierM4CombatGymAssetsAndLevelReadBackTest,
	"Frontier1755.Milestone4.CombatGymDiskAssetsAndLevelReadBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierM4CombatGymAssetsAndLevelReadBackTest::RunTest(const FString& Parameters)
{
	// 1. Verify all 7 canonical DA_Wep_* assets load from disk with valid schemas
	static const TCHAR* WeaponPaths[7] = {
		TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_LongRifle.DA_Wep_LongRifle"),
		TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_BrownBess.DA_Wep_BrownBess"),
		TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_AshLongbow.DA_Wep_AshLongbow"),
		TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_FlintlockPistol.DA_Wep_FlintlockPistol"),
		TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_Katana.DA_Wep_Katana"),
		TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_OfficerSaber.DA_Wep_OfficerSaber"),
		TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_Tomahawk.DA_Wep_Tomahawk")
	};

	for (const TCHAR* WepPath : WeaponPaths)
	{
		UFrontierWeaponDataAsset* LoadedWep = LoadObject<UFrontierWeaponDataAsset>(nullptr, WepPath);
		if (TestNotNull(FString::Printf(TEXT("Loaded weapon asset %s"), WepPath), LoadedWep))
		{
			TestFalse(TEXT("Weapon DisplayName is non-empty"), LoadedWep->DisplayName.IsEmpty());
			TestNotNull(TEXT("WeaponActorClass assigned"), LoadedWep->WeaponActorClass.Get());
		}
	}

	// 2. Verify all 5 canonical DA_BG_* assets load from disk with skills, loadouts, and innate Tech.* tags
	static const TCHAR* BackgroundPaths[5] = {
		TEXT("/Game/Frontier1755/Data/Backgrounds/DA_BG_FrontierLonghunter.DA_BG_FrontierLonghunter"),
		TEXT("/Game/Frontier1755/Data/Backgrounds/DA_BG_ExiledRonin.DA_BG_ExiledRonin"),
		TEXT("/Game/Frontier1755/Data/Backgrounds/DA_BG_RedcoatDeserter.DA_BG_RedcoatDeserter"),
		TEXT("/Game/Frontier1755/Data/Backgrounds/DA_BG_WoodlandScout.DA_BG_WoodlandScout"),
		TEXT("/Game/Frontier1755/Data/Backgrounds/DA_BG_FrenchVoyageur.DA_BG_FrenchVoyageur")
	};

	for (const TCHAR* BgPath : BackgroundPaths)
	{
		UFrontierBackgroundDataAsset* LoadedBg = LoadObject<UFrontierBackgroundDataAsset>(nullptr, BgPath);
		if (TestNotNull(FString::Printf(TEXT("Loaded background asset %s"), BgPath), LoadedBg))
		{
			TestFalse(TEXT("BackgroundName is non-empty"), LoadedBg->BackgroundName.IsEmpty());
			TestTrue(TEXT("Background has starting skill levels"), LoadedBg->StartingSkillLevels.Num() > 0);
			TestTrue(TEXT("Background has starting weapon loadout"), LoadedBg->StartingLoadout.Num() > 0);
			TestTrue(TEXT("Background grants innate Tech.* tag"), LoadedBg->InnateTechniqueTags.Num() > 0);
		}
	}

	// 3. Verify AI Blueprint classes and Map_CombatGym world composition on disk
	UClass* BritAIClass = LoadClass<AFrontierAICharacter>(nullptr, TEXT("/Game/Frontier1755/Blueprints/Characters/BP_AI_BritishRegular.BP_AI_BritishRegular_C"));
	UClass* SkirmAIClass = LoadClass<AFrontierAICharacter>(nullptr, TEXT("/Game/Frontier1755/Blueprints/Characters/BP_AI_WoodlandSkirmisher.BP_AI_WoodlandSkirmisher_C"));
	TestNotNull(TEXT("Loaded BP_AI_BritishRegular_C"), BritAIClass);
	TestNotNull(TEXT("Loaded BP_AI_WoodlandSkirmisher_C"), SkirmAIClass);

	UWorld* GymWorld = LoadObject<UWorld>(nullptr, TEXT("/Game/Frontier1755/Maps/Map_CombatGym.Map_CombatGym"));
	if (!TestNotNull(TEXT("Loaded Map_CombatGym from disk"), GymWorld))
	{
		return false;
	}

	int32 CampfireCount = 0;
	int32 CreekCount = 0;
	int32 FoliageStealthCount = 0;
	int32 BritishRegularCount = 0;
	int32 WoodlandSkirmisherCount = 0;

	for (TActorIterator<AActor> It(GymWorld); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsValid(Actor))
		{
			continue;
		}

		if (const AFrontierCampfireActor* Campfire = Cast<AFrontierCampfireActor>(Actor))
		{
			++CampfireCount;
			TestEqual(TEXT("Map_CombatGym Campfire holds all 5 DA_BG_* presets"), Campfire->GetBackgroundPresetCount(), 5);
		}
		else if (Actor->IsA<AFrontierCreekWaterActor>())
		{
			++CreekCount;
		}
		else if (BritAIClass && Actor->GetClass() == BritAIClass)
		{
			++BritishRegularCount;
		}
		else if (SkirmAIClass && Actor->GetClass() == SkirmAIClass)
		{
			++WoodlandSkirmisherCount;
		}

		if (const UStaticMeshComponent* StaticMesh = Actor->FindComponentByClass<UStaticMeshComponent>())
		{
			if (StaticMesh->GetCollisionProfileName() == FName(TEXT("FoliageStealth")))
			{
				++FoliageStealthCount;
			}
		}
	}

	TestEqual(TEXT("Map_CombatGym contains 1 interactive Campfire actor"), CampfireCount, 1);
	TestTrue(TEXT("Map_CombatGym contains shallow creek water actor"), CreekCount >= 1);
	TestTrue(TEXT("Map_CombatGym contains fern stealth volumes (FoliageStealth)"), FoliageStealthCount >= 3);
	TestEqual(TEXT("Map_CombatGym contains 2 BP_AI_BritishRegular combatants"), BritishRegularCount, 2);
	TestEqual(TEXT("Map_CombatGym contains 1 BP_AI_WoodlandSkirmisher combatant"), WoodlandSkirmisherCount, 1);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
