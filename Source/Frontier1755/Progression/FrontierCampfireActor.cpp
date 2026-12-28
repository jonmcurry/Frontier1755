// Copyright Frontier1755. All Rights Reserved.

#include "Progression/FrontierCampfireActor.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Frontier1755.h"
#include "GAS/FrontierAttributeSet.h"
#include "Progression/FrontierBackgroundDataAsset.h"
#include "Progression/FrontierMasteryComponent.h"

AFrontierCampfireActor::AFrontierCampfireActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.033f;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	HearthBaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HearthBaseMesh"));
	HearthBaseMesh->SetupAttachment(SceneRoot);
	HearthBaseMesh->SetCollisionProfileName(TEXT("BlockAll"));

	FireWarmLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireWarmLight"));
	FireWarmLight->SetupAttachment(SceneRoot);
	FireWarmLight->SetRelativeLocation(FVector(0.0f, 0.0f, 52.0f));
	FireWarmLight->SetIntensity(BaseFireLightIntensity);
	FireWarmLight->SetAttenuationRadius(1100.0f);
	FireWarmLight->SetSourceRadius(22.0f);
	FireWarmLight->bUseTemperature = true;
	FireWarmLight->Temperature = 2350.0f;
	FireWarmLight->SetLightColor(FLinearColor(1.0f, 0.54f, 0.18f));

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(SceneRoot);
	InteractionSphere->InitSphereRadius(InteractionRadiusCm);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionSphere->SetGenerateOverlapEvents(true);
}

void AFrontierCampfireActor::BeginPlay()
{
	Super::BeginPlay();

	if (InteractionSphere)
	{
		InteractionSphere->SetSphereRadius(InteractionRadiusCm, true);
	}

	EnsureDefaultBackgroundPresetsLoaded();
}

void AFrontierCampfireActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!FireWarmLight || FireFlickerAmplitude <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	FlickerElapsedSeconds += DeltaSeconds;
	const float WaveA = FMath::Sin(FlickerElapsedSeconds * 7.3f);
	const float WaveB = FMath::Sin(FlickerElapsedSeconds * 13.7f + 1.1f) * 0.55f;
	const float WaveC = FMath::Sin(FlickerElapsedSeconds * 23.1f + 2.4f) * 0.30f;
	const float Combined = (WaveA + WaveB + WaveC) / 1.85f;

	FireWarmLight->SetIntensity(FMath::Max(0.0f, BaseFireLightIntensity * (1.0f + Combined * FireFlickerAmplitude)));
	FireWarmLight->SetRelativeLocation(FVector(WaveB * 2.5f, WaveC * 2.5f, 52.0f + WaveA * 3.0f));
}

bool AFrontierCampfireActor::InteractWithCampfire(AActor* InteractingActor, int32 OptionalBackgroundIndex)
{
	if (!IsValid(InteractingActor))
	{
		return false;
	}

	EnsureDefaultBackgroundPresetsLoaded();

	UFrontierBackgroundDataAsset* AppliedBackground = nullptr;
	if (OptionalBackgroundIndex >= 0 && OptionalBackgroundIndex < AvailableBackgroundPresets.Num())
	{
		if (!HotSwapBackgroundByIndex(InteractingActor, OptionalBackgroundIndex))
		{
			return false;
		}
		AppliedBackground = AvailableBackgroundPresets[OptionalBackgroundIndex];
	}
	else
	{
		if (UFrontierEquipmentComponent* EquipmentComp = InteractingActor->FindComponentByClass<UFrontierEquipmentComponent>())
		{
			EquipmentComp->DryAllPowder();
		}

		if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(InteractingActor))
		{
			if (const UFrontierAttributeSet* AttrSet = TargetASC->GetSet<UFrontierAttributeSet>())
			{
				TargetASC->SetNumericAttributeBase(UFrontierAttributeSet::GetHealthAttribute(), AttrSet->GetMaxHealth());
				TargetASC->SetNumericAttributeBase(UFrontierAttributeSet::GetStaminaAttribute(), AttrSet->GetMaxStamina());
				TargetASC->SetNumericAttributeBase(UFrontierAttributeSet::GetPostureAttribute(), AttrSet->GetMaxPosture());
			}
		}

		if (const UFrontierMasteryComponent* MasteryComp = InteractingActor->FindComponentByClass<UFrontierMasteryComponent>())
		{
			AppliedBackground = MasteryComp->GetActiveBackground();
		}
	}

	UE_LOG(LogFrontier1755, Log, TEXT("Campfire interacted by %s | PowderDampness reset to 0.0 | ActiveBackground='%s'"),
		*GetNameSafe(InteractingActor),
		AppliedBackground ? *AppliedBackground->GetName() : TEXT("Unchanged"));

	OnCampfireInteracted.Broadcast(InteractingActor, AppliedBackground);
	return true;
}

bool AFrontierCampfireActor::HotSwapBackgroundByIndex(AActor* InteractingActor, int32 PresetIndex)
{
	EnsureDefaultBackgroundPresetsLoaded();

	if (!AvailableBackgroundPresets.IsValidIndex(PresetIndex))
	{
		return false;
	}

	CurrentCycleIndex = PresetIndex;
	return HotSwapBackgroundPreset(InteractingActor, AvailableBackgroundPresets[PresetIndex]);
}

bool AFrontierCampfireActor::HotSwapBackgroundPreset(AActor* InteractingActor, UFrontierBackgroundDataAsset* NewBackground)
{
	if (!IsValid(InteractingActor) || !NewBackground)
	{
		return false;
	}

	UFrontierMasteryComponent* MasteryComp = InteractingActor->FindComponentByClass<UFrontierMasteryComponent>();
	if (!MasteryComp)
	{
		return false;
	}

	const bool bApplied = MasteryComp->ApplyBackgroundPreset(NewBackground, true);
	if (UFrontierEquipmentComponent* EquipmentComp = InteractingActor->FindComponentByClass<UFrontierEquipmentComponent>())
	{
		EquipmentComp->DryAllPowder();
	}

	return bApplied;
}

UFrontierBackgroundDataAsset* AFrontierCampfireActor::CycleAndApplyNextBackground(AActor* InteractingActor)
{
	EnsureDefaultBackgroundPresetsLoaded();

	if (!IsValid(InteractingActor) || AvailableBackgroundPresets.IsEmpty())
	{
		return nullptr;
	}

	CurrentCycleIndex = (CurrentCycleIndex + 1) % AvailableBackgroundPresets.Num();
	UFrontierBackgroundDataAsset* SelectedPreset = AvailableBackgroundPresets[CurrentCycleIndex];
	if (HotSwapBackgroundPreset(InteractingActor, SelectedPreset))
	{
		OnCampfireInteracted.Broadcast(InteractingActor, SelectedPreset);
		return SelectedPreset;
	}

	return nullptr;
}

UFrontierBackgroundDataAsset* AFrontierCampfireActor::GetBackgroundPresetAt(int32 PresetIndex) const
{
	return AvailableBackgroundPresets.IsValidIndex(PresetIndex) ? AvailableBackgroundPresets[PresetIndex].Get() : nullptr;
}

void AFrontierCampfireActor::EnsureDefaultBackgroundPresetsLoaded()
{
	AvailableBackgroundPresets.RemoveAll([](const TObjectPtr<UFrontierBackgroundDataAsset>& Entry)
	{
		return Entry == nullptr;
	});

	if (!AvailableBackgroundPresets.IsEmpty())
	{
		return;
	}

	static const TCHAR* CanonicalBackgroundPaths[] = {
		TEXT("/Game/Frontier1755/Data/Backgrounds/DA_BG_FrontierLonghunter.DA_BG_FrontierLonghunter"),
		TEXT("/Game/Frontier1755/Data/Backgrounds/DA_BG_ExiledRonin.DA_BG_ExiledRonin"),
		TEXT("/Game/Frontier1755/Data/Backgrounds/DA_BG_RedcoatDeserter.DA_BG_RedcoatDeserter"),
		TEXT("/Game/Frontier1755/Data/Backgrounds/DA_BG_WoodlandScout.DA_BG_WoodlandScout"),
		TEXT("/Game/Frontier1755/Data/Backgrounds/DA_BG_FrenchVoyageur.DA_BG_FrenchVoyageur")
	};

	for (const TCHAR* AssetPath : CanonicalBackgroundPaths)
	{
		if (UFrontierBackgroundDataAsset* LoadedPreset = LoadObject<UFrontierBackgroundDataAsset>(nullptr, AssetPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			AvailableBackgroundPresets.AddUnique(LoadedPreset);
		}
	}
}

AFrontierCreekWaterActor::AFrontierCreekWaterActor()
{
	PrimaryActorTick.bCanEverTick = false;

	WaterOverlapBox = CreateDefaultSubobject<UBoxComponent>(TEXT("WaterOverlapBox"));
	SetRootComponent(WaterOverlapBox);
	WaterOverlapBox->InitBoxExtent(FVector(9000.0f, 350.0f, 35.0f));
	WaterOverlapBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	WaterOverlapBox->SetCollisionObjectType(ECC_WorldDynamic);
	WaterOverlapBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	WaterOverlapBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	WaterOverlapBox->SetGenerateOverlapEvents(true);

	WaterVisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WaterVisualMesh"));
	WaterVisualMesh->SetupAttachment(WaterOverlapBox);
	WaterVisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AFrontierCreekWaterActor::BeginPlay()
{
	Super::BeginPlay();

	if (WaterOverlapBox)
	{
		WaterOverlapBox->OnComponentBeginOverlap.AddDynamic(this, &AFrontierCreekWaterActor::OnWaterBeginOverlap);
	}
}

void AFrontierCreekWaterActor::OnWaterBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!IsValid(OtherActor) || OtherActor == this)
	{
		return;
	}

	if (UFrontierEquipmentComponent* EquipmentComp = OtherActor->FindComponentByClass<UFrontierEquipmentComponent>())
	{
		EquipmentComp->SetPowderDampnessForAllSlots(AppliedPowderDampness);
		UE_LOG(LogFrontier1755, Log, TEXT("Creek water dampened powder on %s -> PowderDampness=%.2f"),
			*GetNameSafe(OtherActor), AppliedPowderDampness);
	}
}
