// Copyright Frontier1755. All Rights Reserved.

#include "Combat/FrontierBallisticsComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Combat/FrontierCombatTypes.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierSmokeVolume.h"
#include "Combat/FrontierWeaponActor.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "Frontier1755.h"
#include "GAS/FrontierAttributeSet.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameplayEffect.h"
#include "ScalableFloat.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Animation/Notifies/AnimNotify_ReloadCheckpoint.h"
#include "Character/FrontierCharacterBase.h"
#include "Character/FrontierPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GAS/Abilities/GA_IaijutsuDraw.h"
#include "GAS/Abilities/GA_MeleeHeavy.h"
#include "GAS/Abilities/GA_MeleePrimary.h"
#include "GAS/Abilities/GA_ParryBlock.h"
#include "GAS/Abilities/GA_ReloadStaged.h"
#include "GAS/FrontierAbilitySystemComponent.h"
#include "Misc/AutomationTest.h"
#include "TimerManager.h"
#endif

UFrontierBallisticsComponent::UFrontierBallisticsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SmokeVolumeClass = AFrontierSmokeVolume::StaticClass();
}

FFrontierBallisticShotResult UFrontierBallisticsComponent::ExecuteRangedShot(UFrontierWeaponDataAsset* OptionalOverrideWeapon)
{
	FFrontierBallisticShotResult Result;

	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return Result;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return Result;
	}

	UFrontierEquipmentComponent* EquipmentComp = OwnerActor->FindComponentByClass<UFrontierEquipmentComponent>();
	UFrontierWeaponDataAsset* WeaponData = OptionalOverrideWeapon
		? OptionalOverrideWeapon
		: (EquipmentComp ? EquipmentComp->GetActiveWeaponData() : nullptr);

	if (!WeaponData)
	{
		return Result;
	}

	float PowderDampness = 0.0f;
	if (EquipmentComp)
	{
		PowderDampness = EquipmentComp->GetActiveWeaponState().PowderDampness;
	}

	// 1. Flintlock misfire check for black-powder firearms
	if (WeaponData->bIsFirearm)
	{
		const float MisfireProb = CalculateMisfireProbability(WeaponData, PowderDampness);
		if (MisfireProb > 0.0f && FMath::FRand() < MisfireProb)
		{
			Result.bMisfired = true;
			if (EquipmentComp)
			{
				// Flash-in-the-pan / hangfire drops weapon back to stage 3 (requires re-priming & cocking)
				EquipmentComp->CommitReloadStage(3);
			}
			UE_LOG(LogFrontier1755, Log, TEXT("Firearm '%s' misfired on %s (prob=%.2f, dampness=%.2f)."),
				*WeaponData->DisplayName.ToString(), *GetNameSafe(OwnerActor), MisfireProb, PowderDampness);
			return Result;
		}
	}

	// 2. Discharge charge -> CurrentReloadStage = 0
	if (EquipmentComp)
	{
		EquipmentComp->ConsumeChargeOnFire();
	}

	// 3. Spawn 350 cm AFrontierSmokeVolume for black-powder firearms
	if (WeaponData->bIsFirearm)
	{
		TSubclassOf<AFrontierSmokeVolume> ClassToSpawn = SmokeVolumeClass ? SmokeVolumeClass : TSubclassOf<AFrontierSmokeVolume>(AFrontierSmokeVolume::StaticClass());
		const FVector MuzzleLoc = ResolveMuzzleSpawnLocation();

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = OwnerActor;
		SpawnParams.Instigator = Cast<APawn>(OwnerActor);
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		AFrontierSmokeVolume* SmokeVolume = World->SpawnActor<AFrontierSmokeVolume>(ClassToSpawn, MuzzleLoc, OwnerActor->GetActorRotation(), SpawnParams);
		if (SmokeVolume)
		{
			SmokeVolume->SetSmokeRadiusCm(GunsmokeRadiusCm);
			Result.SpawnedSmokeVolume = SmokeVolume;
		}
	}

	// 4. Compute spread cone and fire trace on ECC_Trace_Ballistics
	FVector AimOrigin = FVector::ZeroVector;
	FVector AimDirection = FVector::ForwardVector;
	ResolveAimRay(AimOrigin, AimDirection);

	const float SpreadDegrees = CalculateEffectiveSpreadDegrees(WeaponData);
	const float ConeHalfRad = FMath::DegreesToRadians(SpreadDegrees);
	const FVector ShotDirection = (ConeHalfRad > KINDA_SMALL_NUMBER)
		? FMath::VRandCone(AimDirection, ConeHalfRad)
		: AimDirection;

	const float EffectiveRange = FMath::Max(WeaponData->EffectiveRangeCm, 500.0f);
	const float MaxTraceRange = EffectiveRange * 2.0f;
	const FVector TraceEnd = AimOrigin + ShotDirection * MaxTraceRange;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FrontierBallisticTrace), true, OwnerActor);
	if (EquipmentComp)
	{
		if (const AFrontierWeaponActor* ActiveWepActor = EquipmentComp->GetActiveWeaponActor())
		{
			QueryParams.AddIgnoredActor(ActiveWepActor);
		}
	}

	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, AimOrigin, TraceEnd, ECC_Trace_Ballistics, QueryParams);
	Result.bBlockingHit = bHit;
	Result.HitResult = Hit;

	if (bHit && IsValid(Hit.GetActor()) && Hit.GetActor() != OwnerActor)
	{
		const float HitDistance = Hit.Distance;
		float RangeMultiplier = 1.0f;
		if (HitDistance > EffectiveRange)
		{
			const float OverRangeAlpha = FMath::Clamp((HitDistance - EffectiveRange) / EffectiveRange, 0.0f, 1.0f);
			RangeMultiplier = FMath::Lerp(1.0f, MinFalloffDamageRatio, OverRangeAlpha);
		}

		// Headshot bone bonus if hitting head/neck skeletal bone
		const FString BoneNameStr = Hit.BoneName.ToString().ToLower();
		const float CritMultiplier = (BoneNameStr.Contains(TEXT("head")) || BoneNameStr.Contains(TEXT("neck"))) ? 1.75f : 1.0f;

		Result.AppliedHealthDamage = WeaponData->BaseHealthDamage * RangeMultiplier * CritMultiplier;
		Result.AppliedPostureDamage = WeaponData->PostureDamage * RangeMultiplier;

		ApplyCombatDamageToTarget(
			OwnerActor,
			Hit.GetActor(),
			Result.AppliedHealthDamage,
			Result.AppliedPostureDamage,
			0.0f,
			HealthDamageEffectClass,
			PostureDamageEffectClass);
	}

	UE_LOG(LogFrontier1755, Log, TEXT("Ranged shot fired ('%s') | Smoke=%s | Hit=%s | HealthDmg=%.1f"),
		*WeaponData->DisplayName.ToString(),
		*GetNameSafe(Result.SpawnedSmokeVolume),
		bHit ? *GetNameSafe(Hit.GetActor()) : TEXT("None"),
		Result.AppliedHealthDamage);

	return Result;
}

float UFrontierBallisticsComponent::CalculateMisfireProbability(
	const UFrontierWeaponDataAsset* InWeaponData,
	float InPowderDampness) const
{
	if (!InWeaponData || !InWeaponData->bIsFirearm)
	{
		return 0.0f;
	}

	const float ClampedDampness = FMath::Clamp(InPowderDampness, 0.0f, 1.0f);
	const float RawChance = InWeaponData->BaseMisfireChance + (ClampedDampness * SoakedPowderMisfireBonus);
	return FMath::Clamp(RawChance, 0.0f, 0.95f);
}

float UFrontierBallisticsComponent::CalculateEffectiveSpreadDegrees(const UFrontierWeaponDataAsset* InWeaponData) const
{
	if (!InWeaponData)
	{
		return 0.0f;
	}

	float SwayMult = 1.0f;
	bool bIsAiming = false;

	if (const AActor* OwnerActor = GetOwner())
	{
		if (const UAbilitySystemComponent* OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor))
		{
			bIsAiming = OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Aiming);
			if (const UFrontierAttributeSet* AttrSet = OwnerASC->GetSet<UFrontierAttributeSet>())
			{
				SwayMult = AttrSet->GetAimSwayMult();
			}
		}
	}

	const float StanceMult = bIsAiming ? 1.0f : HipfireSpreadMultiplier;
	return FMath::Max(0.0f, InWeaponData->BaseSpreadDegrees * SwayMult * StanceMult);
}

void UFrontierBallisticsComponent::ApplyCombatDamageToTarget(
	AActor* SourceActor,
	AActor* TargetActor,
	float InHealthDamage,
	float InPostureDamage,
	float InStaminaDamage,
	TSubclassOf<UGameplayEffect> OptionalHealthGE,
	TSubclassOf<UGameplayEffect> OptionalPostureGE)
{
	if (!TargetActor)
	{
		return;
	}

	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor);
	if (!TargetASC)
	{
		return;
	}

	UAbilitySystemComponent* SourceASC = SourceActor ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(SourceActor) : nullptr;
	FGameplayEffectContextHandle Context = SourceASC ? SourceASC->MakeEffectContext() : TargetASC->MakeEffectContext();
	if (SourceActor)
	{
		Context.AddSourceObject(SourceActor);
		Context.AddInstigator(SourceActor, SourceActor);
	}

	TSubclassOf<UGameplayEffect> ResolvedHealthGE = OptionalHealthGE;
	TSubclassOf<UGameplayEffect> ResolvedPostureGE = OptionalPostureGE;
	TSubclassOf<UGameplayEffect> ResolvedStaminaGE = nullptr;
	if (SourceActor)
	{
		if (const UFrontierBallisticsComponent* SourceBallistics = SourceActor->FindComponentByClass<UFrontierBallisticsComponent>())
		{
			if (!ResolvedHealthGE)
			{
				ResolvedHealthGE = SourceBallistics->HealthDamageEffectClass;
			}
			if (!ResolvedPostureGE)
			{
				ResolvedPostureGE = SourceBallistics->PostureDamageEffectClass;
			}
			ResolvedStaminaGE = SourceBallistics->StaminaCostEffectClass;
		}
	}

	auto ApplySingleInstantMod = [&](TSubclassOf<UGameplayEffect> OptionalClass, const FGameplayAttribute& Attribute, float Magnitude)
	{
		if (FMath::IsNearlyZero(Magnitude))
		{
			return;
		}

		if (OptionalClass)
		{
			FGameplayEffectSpec Spec(OptionalClass->GetDefaultObject<UGameplayEffect>(), Context, 1.0f);
			Spec.SetSetByCallerMagnitude(FrontierGameplayTags::Data_Magnitude, Magnitude);
			TargetASC->ApplyGameplayEffectSpecToSelf(Spec);
			return;
		}

		UGameplayEffect* InstantGE = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
		InstantGE->DurationPolicy = EGameplayEffectDurationType::Instant;

		FGameplayModifierInfo& ModInfo = InstantGE->Modifiers.AddDefaulted_GetRef();
		ModInfo.Attribute = Attribute;
		ModInfo.ModifierOp = EGameplayModOp::Additive;
		ModInfo.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Magnitude));

		FGameplayEffectSpec Spec(InstantGE, Context, 1.0f);
		TargetASC->ApplyGameplayEffectSpecToSelf(Spec);
	};

	if (InHealthDamage > 0.0f)
	{
		ApplySingleInstantMod(ResolvedHealthGE, UFrontierAttributeSet::GetIncomingHealthDamageAttribute(), InHealthDamage);
	}

	if (InPostureDamage > 0.0f)
	{
		ApplySingleInstantMod(ResolvedPostureGE, UFrontierAttributeSet::GetIncomingPostureDamageAttribute(), InPostureDamage);
	}

	if (InStaminaDamage > 0.0f)
	{
		ApplySingleInstantMod(ResolvedStaminaGE, UFrontierAttributeSet::GetStaminaAttribute(), -InStaminaDamage);
	}
}

void UFrontierBallisticsComponent::ResolveAimRay(FVector& OutOrigin, FVector& OutDirection) const
{
	const AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		OutOrigin = FVector::ZeroVector;
		OutDirection = FVector::ForwardVector;
		return;
	}

	if (const APawn* OwnerPawn = Cast<APawn>(OwnerActor))
	{
		if (const AController* PawnController = OwnerPawn->GetController())
		{
			FRotator ViewRot = FRotator::ZeroRotator;
			PawnController->GetPlayerViewPoint(OutOrigin, ViewRot);
			OutDirection = ViewRot.Vector().GetSafeNormal();
			return;
		}
	}

	OutOrigin = ResolveMuzzleSpawnLocation();
	OutDirection = OwnerActor->GetActorForwardVector().GetSafeNormal();
}

FVector UFrontierBallisticsComponent::ResolveMuzzleSpawnLocation() const
{
	const AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return FVector::ZeroVector;
	}

	if (const UFrontierEquipmentComponent* EquipmentComp = OwnerActor->FindComponentByClass<UFrontierEquipmentComponent>())
	{
		if (const AFrontierWeaponActor* WeaponActor = EquipmentComp->GetActiveWeaponActor())
		{
			return WeaponActor->GetMuzzleTransform().GetLocation();
		}
	}

	return OwnerActor->GetActorLocation() + OwnerActor->GetActorForwardVector() * 95.0f + FVector(0.0f, 0.0f, 45.0f);
}

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	void StepTransientWorldTimers(UWorld* InWorld, int32 NumSteps, float StepDeltaSeconds)
	{
		if (!InWorld)
		{
			return;
		}

		for (int32 StepIdx = 0; StepIdx < NumSteps; ++StepIdx)
		{
			++GFrameCounter;
			InWorld->TimeSeconds += StepDeltaSeconds;
			InWorld->GetTimerManager().Tick(StepDeltaSeconds);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierM3FireLongRifleSmokeAndDischargeTest,
	"Frontier1755.Milestone3.FireLongRifleSpawnsSmokeAndDischarges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierM3FireLongRifleSmokeAndDischargeTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierM3FireLongRifleTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	AFrontierPlayerCharacter* Shooter = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector(0.0f, 0.0f, 88.0f), FRotator::ZeroRotator);
	AFrontierCharacterBase* DownrangeTarget = TempWorld->SpawnActor<AFrontierCharacterBase>(FVector(1200.0f, 0.0f, 88.0f), FRotator(0.0f, 180.0f, 0.0f));
	Shooter->InitializeAbilitySystem();
	DownrangeTarget->InitializeAbilitySystem();

	// Place a FoliageStealth brush volume directly between shooter and target to verify musket ball penetration
	AActor* FernBrushActor = TempWorld->SpawnActor<AActor>(FVector(500.0f, 0.0f, 88.0f), FRotator::ZeroRotator);
	UBoxComponent* FernBox = NewObject<UBoxComponent>(FernBrushActor, TEXT("FernStealthBox"));
	FernBox->InitBoxExtent(FVector(80.0f, 120.0f, 90.0f));
	FernBox->SetCollisionProfileName(TEXT("FoliageStealth"));
	FernBrushActor->SetRootComponent(FernBox);
	FernBox->RegisterComponent();
	FernBrushActor->SetActorLocation(FVector(500.0f, 0.0f, 88.0f));

	UFrontierWeaponDataAsset* DA_Wep_LongRifle = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage(), TEXT("DA_Wep_LongRifle"));
	DA_Wep_LongRifle->DisplayName = FText::FromString(TEXT("Pennsylvania Long Rifle"));
	DA_Wep_LongRifle->AllowedSlot = EFrontierEquipmentSlot::LongArm;
	DA_Wep_LongRifle->Category = EFrontierWeaponCategory::LongRifle;
	DA_Wep_LongRifle->GoverningSkill = EFrontierMasterySkill::Rifle;
	DA_Wep_LongRifle->bIsFirearm = true;
	DA_Wep_LongRifle->EffectiveRangeCm = 8000.0f;
	DA_Wep_LongRifle->BaseSpreadDegrees = 0.0f;
	DA_Wep_LongRifle->BaseMisfireChance = 0.0f;
	DA_Wep_LongRifle->BaseHealthDamage = 75.0f;
	DA_Wep_LongRifle->PostureDamage = 40.0f;

	UFrontierEquipmentComponent* ShooterEquip = Shooter->GetEquipmentComponent();
	ShooterEquip->AssignWeaponToSlot(EFrontierEquipmentSlot::LongArm, DA_Wep_LongRifle, 4);
	ShooterEquip->EquipSlot(EFrontierEquipmentSlot::LongArm);
	Shooter->SetAiming(true);

	TestEqual(TEXT("Long Rifle starts loaded at CurrentReloadStage == 4"), ShooterEquip->GetCurrentReloadStage(), 4);

	// Fire DA_Wep_LongRifle via Input.Action.Primary (GA_FireRanged)
	const bool bFired = Shooter->GetFrontierAbilitySystemComponent()->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_Primary);
	TestTrue(TEXT("GA_FireRanged activated for DA_Wep_LongRifle"), bFired);
	TestEqual(TEXT("Firing DA_Wep_LongRifle sets CurrentReloadStage == 0"), ShooterEquip->GetCurrentReloadStage(), 0);

	// Verify AFrontierSmokeVolume spawned with 350 cm radius and obscures sightline
	AFrontierSmokeVolume* FoundSmokeVolume = nullptr;
	int32 SmokeVolumeCount = 0;
	for (TActorIterator<AFrontierSmokeVolume> It(TempWorld); It; ++It)
	{
		if (!FoundSmokeVolume)
		{
			FoundSmokeVolume = *It;
		}
		++SmokeVolumeCount;
	}

	TestEqual(TEXT("Exactly 1 AFrontierSmokeVolume spawned on rifle discharge"), SmokeVolumeCount, 1);

	if (TestNotNull(TEXT("Firing DA_Wep_LongRifle spawned AFrontierSmokeVolume"), FoundSmokeVolume))
	{
		TestEqual(TEXT("AFrontierSmokeVolume radius == 350 cm"), FoundSmokeVolume->GetSmokeRadiusCm(), 350.0f);
		TestTrue(
			TEXT("Sightline between shooter and target is obscured by 350 cm gunsmoke cloud"),
			AFrontierSmokeVolume::IsSightlineObscuredBySmoke(TempWorld, Shooter->GetActorLocation(), DownrangeTarget->GetActorLocation()));
	}

	// Verify ballistic trace passed through FoliageStealth volume and damaged DownrangeTarget
	TestEqual(TEXT("Ballistic shot passed through FoliageStealth and dealt 75 Health damage"), DownrangeTarget->GetFrontierAttributeSet()->GetHealth(), 25.0f);

	TempWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierM3StagedReloadQuickSwapResumeTest,
	"Frontier1755.Milestone3.StagedReloadQuickSwapTomahawkAndResumeStage3",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierM3StagedReloadQuickSwapResumeTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierM3StagedReloadTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	AFrontierPlayerCharacter* PlayerChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector(0.0f, 0.0f, 88.0f), FRotator::ZeroRotator);
	AFrontierCharacterBase* RushTarget = TempWorld->SpawnActor<AFrontierCharacterBase>(FVector(120.0f, 0.0f, 88.0f), FRotator(0.0f, 180.0f, 0.0f));
	PlayerChar->InitializeAbilitySystem();
	RushTarget->InitializeAbilitySystem();

	UFrontierWeaponDataAsset* LongRifleData = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage(), TEXT("M3Test_LongRifle"));
	LongRifleData->DisplayName = FText::FromString(TEXT("Pennsylvania Long Rifle"));
	LongRifleData->AllowedSlot = EFrontierEquipmentSlot::LongArm;
	LongRifleData->Category = EFrontierWeaponCategory::LongRifle;
	LongRifleData->bIsFirearm = true;

	UFrontierWeaponDataAsset* TomahawkData = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage(), TEXT("M3Test_Tomahawk"));
	TomahawkData->DisplayName = FText::FromString(TEXT("Frontier Tomahawk"));
	TomahawkData->AllowedSlot = EFrontierEquipmentSlot::PrimaryMelee;
	TomahawkData->Category = EFrontierWeaponCategory::TomahawkClub;
	TomahawkData->bIsFirearm = false;
	TomahawkData->BaseHealthDamage = 35.0f;
	TomahawkData->PostureDamage = 25.0f;

	UFrontierEquipmentComponent* EquipComp = PlayerChar->GetEquipmentComponent();
	UFrontierAbilitySystemComponent* ASC = PlayerChar->GetFrontierAbilitySystemComponent();

	EquipComp->AssignWeaponToSlot(EFrontierEquipmentSlot::LongArm, LongRifleData, 0);
	EquipComp->AssignWeaponToSlot(EFrontierEquipmentSlot::PrimaryMelee, TomahawkData, 4);
	EquipComp->EquipSlot(EFrontierEquipmentSlot::PrimaryMelee);
	EquipComp->EquipSlot(EFrontierEquipmentSlot::LongArm);

	// 1. Start reload from stage 0 -> Reload_Stage1
	TestTrue(TEXT("GA_ReloadStaged activated from stage 0"), ASC->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_Reload));
	TestTrue(TEXT("State.Combat.Reloading active during reload"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading));

	UGA_ReloadStaged* ReloadAbilityInstance = nullptr;
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.Ability->IsA<UGA_ReloadStaged>())
		{
			ReloadAbilityInstance = Cast<UGA_ReloadStaged>(Spec.GetPrimaryInstance());
			break;
		}
	}
	if (!TestNotNull(TEXT("Located instanced UGA_ReloadStaged"), ReloadAbilityInstance))
	{
		TempWorld->DestroyWorld(false);
		return false;
	}
	TestEqual(TEXT("Initial reload started at Reload_Stage1"), ReloadAbilityInstance->GetLastResumedSectionName(), FName(TEXT("Reload_Stage1")));

	// 2. Hit reload checkpoint 1 and checkpoint 2 via UAnimNotify_ReloadCheckpoint
	UAnimNotify_ReloadCheckpoint* CheckpointNotify = NewObject<UAnimNotify_ReloadCheckpoint>(GetTransientPackage());
	FAnimNotifyEventReference DummyEventRef;
	CheckpointNotify->CompletedStageIndex = 1;
	CheckpointNotify->Notify(PlayerChar->GetMesh(), nullptr, DummyEventRef);
	CheckpointNotify->CompletedStageIndex = 2;
	CheckpointNotify->Notify(PlayerChar->GetMesh(), nullptr, DummyEventRef);

	TestEqual(TEXT("Checkpoint 2 committed CurrentReloadStage == 2"), EquipComp->GetCurrentReloadStage(), 2);

	// 3. Activate GA_QuickSwap to Tomahawk (cancelling State.Combat.Reloading while preserving checkpoint 2)
	TestTrue(TEXT("GA_QuickSwap activated mid-reload"), ASC->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_QuickSwap));
	TestFalse(TEXT("GA_QuickSwap cancelled State.Combat.Reloading"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading));
	TestFalse(TEXT("GA_ReloadStaged instance cleanly terminated"), ReloadAbilityInstance->IsActive());
	TestEqual(TEXT("Equipped slot switched to Tomahawk (PrimaryMelee)"), EquipComp->GetActiveSlot(), EFrontierEquipmentSlot::PrimaryMelee);
	TestEqual(TEXT("Holstered Long Rifle preserved CurrentReloadStage == 2"), EquipComp->GetReloadStageForSlot(EFrontierEquipmentSlot::LongArm), 2);

	// 4. Swing Tomahawk with GA_MeleePrimary
	TestTrue(TEXT("GA_MeleePrimary swung Tomahawk"), ASC->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_Primary));
	TestEqual(TEXT("Tomahawk swing deducted 12 Stamina (100 -> 88)"), PlayerChar->GetFrontierAttributeSet()->GetStamina(), 88.0f);
	TestEqual(TEXT("Tomahawk swing struck RushTarget for 35 Health damage"), RushTarget->GetFrontierAttributeSet()->GetHealth(), 65.0f);

	// Step past Tomahawk swing & recovery frames
	StepTransientWorldTimers(TempWorld, 14, 0.05f);

	// 5. Swap back to Long Rifle and press Reload -> must resume at Reload_Stage3
	TestTrue(TEXT("GA_QuickSwap returned to Long Rifle"), ASC->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_QuickSwap));
	TestEqual(TEXT("Active slot returned to LongArm"), EquipComp->GetActiveSlot(), EFrontierEquipmentSlot::LongArm);
	TestEqual(TEXT("Long Rifle still at CurrentReloadStage == 2"), EquipComp->GetCurrentReloadStage(), 2);

	TestTrue(TEXT("Pressing Reload re-activates GA_ReloadStaged"), ASC->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_Reload));
	TestTrue(TEXT("State.Combat.Reloading re-applied"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading));
	TestEqual(TEXT("GA_ReloadStaged resumed montage at Reload_Stage3"), ReloadAbilityInstance->GetLastResumedSectionName(), FName(TEXT("Reload_Stage3")));

	TempWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierM3ParryDeflectionTest,
	"Frontier1755.Milestone3.ParryDeflectionZeroDefenderDamage45AttackerPosture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierM3ParryDeflectionTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierM3ParryTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	// Defender at origin facing +X; Attacker 120 cm in front facing -X (frontal 140-deg parry arc: dot == 1.0 > 0.35)
	AFrontierPlayerCharacter* Defender = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector(0.0f, 0.0f, 88.0f), FRotator::ZeroRotator);
	AFrontierCharacterBase* Attacker = TempWorld->SpawnActor<AFrontierCharacterBase>(FVector(120.0f, 0.0f, 88.0f), FRotator(0.0f, 180.0f, 0.0f));
	Defender->InitializeAbilitySystem();
	Attacker->InitializeAbilitySystem();

	UFrontierWeaponDataAsset* SaberData = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage(), TEXT("M3Test_OfficerSaber"));
	SaberData->DisplayName = FText::FromString(TEXT("Officer Saber"));
	SaberData->AllowedSlot = EFrontierEquipmentSlot::PrimaryMelee;
	SaberData->Category = EFrontierWeaponCategory::Blade;
	SaberData->bIsFirearm = false;
	SaberData->BaseHealthDamage = 45.0f;
	SaberData->PostureDamage = 32.0f;
	SaberData->BlockStaminaCost = 20.0f;

	Defender->GetEquipmentComponent()->AssignWeaponToSlot(EFrontierEquipmentSlot::PrimaryMelee, SaberData, 4);
	Defender->GetEquipmentComponent()->EquipSlot(EFrontierEquipmentSlot::PrimaryMelee);

	Attacker->GetEquipmentComponent()->AssignWeaponToSlot(EFrontierEquipmentSlot::PrimaryMelee, SaberData, 4);
	Attacker->GetEquipmentComponent()->EquipSlot(EFrontierEquipmentSlot::PrimaryMelee);

	UFrontierAbilitySystemComponent* DefenderASC = Defender->GetFrontierAbilitySystemComponent();
	UFrontierAbilitySystemComponent* AttackerASC = Attacker->GetFrontierAbilitySystemComponent();

	// 1. Defender triggers GA_ParryBlock 0.15s before incoming melee trace (within 0.22s parry window)
	DefenderASC->AbilityInputTagPressed(FrontierGameplayTags::Input_Action_ParryBlock);
	TestTrue(TEXT("State.Combat.ParryWindow active on defender"), DefenderASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow));
	TestTrue(TEXT("State.Combat.Blocking active on defender"), DefenderASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking));

	StepTransientWorldTimers(TempWorld, 3, 0.05f);
	TestTrue(TEXT("State.Combat.ParryWindow still active at 0.15s (< 0.22s)"), DefenderASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow));

	// 2. Attacker executes incoming melee trace via GA_MeleePrimary
	TestTrue(TEXT("Attacker activated GA_MeleePrimary"), AttackerASC->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_Primary));

	// 3. Verify Parry Deflection: 0 Health/Stamina/Posture damage to Defender, 45 Posture damage to Attacker
	TestEqual(TEXT("Parrying defender took 0 Health damage (100.0)"), Defender->GetFrontierAttributeSet()->GetHealth(), 100.0f);
	TestEqual(TEXT("Parrying defender took 0 Stamina damage (100.0)"), Defender->GetFrontierAttributeSet()->GetStamina(), 100.0f);
	TestEqual(TEXT("Parrying defender took 0 Posture damage (100.0)"), Defender->GetFrontierAttributeSet()->GetPosture(), 100.0f);
	TestEqual(TEXT("Parried attacker took 45.0 Posture damage (100.0 -> 55.0)"), Attacker->GetFrontierAttributeSet()->GetPosture(), 55.0f);
	TestFalse(TEXT("Parried attacker deflected out of State.Combat.Attacking"), AttackerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking));

	// 4. Advance past 0.22s parry window while still holding ParryBlock -> sustained State.Combat.Blocking
	StepTransientWorldTimers(TempWorld, 3, 0.05f);
	TestFalse(TEXT("State.Combat.ParryWindow expired after 0.22s"), DefenderASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow));
	TestTrue(TEXT("Sustained State.Combat.Blocking remains active while input held"), DefenderASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking));

	// Release ParryBlock -> ends sustained guard
	DefenderASC->AbilityInputTagReleased(FrontierGameplayTags::Input_Action_ParryBlock);
	TestFalse(TEXT("Releasing ParryBlock removes State.Combat.Blocking"), DefenderASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking));

	TempWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierM3IaijutsuDrawAndHeavyMeleeTest,
	"Frontier1755.Milestone3.IaijutsuDrawFromSheathedAndHeavyCleave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierM3IaijutsuDrawAndHeavyMeleeTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierM3IaijutsuTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	AFrontierPlayerCharacter* SamuraiChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector(0.0f, 0.0f, 88.0f), FRotator::ZeroRotator);
	AFrontierCharacterBase* EnemyChar = TempWorld->SpawnActor<AFrontierCharacterBase>(FVector(125.0f, 0.0f, 88.0f), FRotator(0.0f, 180.0f, 0.0f));
	SamuraiChar->InitializeAbilitySystem();
	EnemyChar->InitializeAbilitySystem();

	UFrontierWeaponDataAsset* KatanaData = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage(), TEXT("M3Test_Katana"));
	KatanaData->DisplayName = FText::FromString(TEXT("Heirloom Katana"));
	KatanaData->AllowedSlot = EFrontierEquipmentSlot::PrimaryMelee;
	KatanaData->Category = EFrontierWeaponCategory::Blade;
	KatanaData->bIsFirearm = false;
	KatanaData->BaseHealthDamage = 40.0f;
	KatanaData->PostureDamage = 30.0f;

	UFrontierEquipmentComponent* EquipComp = SamuraiChar->GetEquipmentComponent();
	UFrontierAbilitySystemComponent* ASC = SamuraiChar->GetFrontierAbilitySystemComponent();

	EquipComp->AssignWeaponToSlot(EFrontierEquipmentSlot::PrimaryMelee, KatanaData, 4);
	EquipComp->EquipSlot(EFrontierEquipmentSlot::PrimaryMelee);
	EquipComp->SheatheActiveWeapon();

	TestTrue(TEXT("Katana starts in State.Weapon.Sheathed"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Weapon_Sheathed));

	// 1. Hold Input.Action.Heavy while State.Weapon.Sheathed -> GA_IaijutsuDraw charges and unleashes draw slash (32 Stamina)
	ASC->AbilityInputTagPressed(FrontierGameplayTags::Input_Action_Heavy);
	StepTransientWorldTimers(TempWorld, 8, 0.04f);
	ASC->AbilityInputTagReleased(FrontierGameplayTags::Input_Action_Heavy);

	TestTrue(TEXT("GA_IaijutsuDraw transitioned Katana to State.Weapon.Drawn"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Weapon_Drawn));
	TestFalse(TEXT("State.Weapon.Sheathed removed after Iaijutsu draw"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Weapon_Sheathed));
	TestEqual(TEXT("GA_IaijutsuDraw consumed 32 Stamina (100 -> 68)"), SamuraiChar->GetFrontierAttributeSet()->GetStamina(), 68.0f);
	TestEqual(TEXT("GA_IaijutsuDraw dealt 1.85x Health damage (40 * 1.85 = 74 -> Health 26)"), EnemyChar->GetFrontierAttributeSet()->GetHealth(), 26.0f);

	// Step past recovery, restore Enemy Health, and press Input.Action.Heavy while Drawn -> GA_MeleeHeavy (28 Stamina)
	StepTransientWorldTimers(TempWorld, 14, 0.05f);
	EnemyChar->GetAbilitySystemComponent()->SetNumericAttributeBase(UFrontierAttributeSet::GetHealthAttribute(), 100.0f);

	TestTrue(TEXT("Input.Action.Heavy while Drawn activates GA_MeleeHeavy"), ASC->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_Heavy));
	TestEqual(TEXT("GA_MeleeHeavy consumed 28 Stamina (68 -> 40)"), SamuraiChar->GetFrontierAttributeSet()->GetStamina(), 40.0f);
	TestEqual(TEXT("GA_MeleeHeavy dealt 1.60x Health damage (40 * 1.60 = 64 -> Health 36)"), EnemyChar->GetFrontierAttributeSet()->GetHealth(), 36.0f);

	TempWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
