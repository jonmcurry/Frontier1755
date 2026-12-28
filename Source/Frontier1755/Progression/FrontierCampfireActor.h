// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierCampfireActor.generated.h"

class UBoxComponent;
class UFrontierBackgroundDataAsset;
class UPointLightComponent;
class UPrimitiveComponent;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;
struct FHitResult;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnCampfireInteracted,
	AActor*,
	InteractingActor,
	UFrontierBackgroundDataAsset*,
	AppliedBackground);

/**
 * Interactive frontier Campfire placed in Map_CombatGym.
 * Interacting with the Campfire dries soaked black powder (PowderDampness = 0.0f across all slots),
 * restores combat vitals, and supports hot-swapping between all 5 DA_BG_* background presets.
 */
UCLASS(BlueprintType, Blueprintable)
class FRONTIER1755_API AFrontierCampfireActor : public AActor
{
	GENERATED_BODY()

public:
	AFrontierCampfireActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Dries all black powder on InteractingActor (PowderDampness = 0.0f), restores vitals,
	 * and optionally applies AvailableBackgroundPresets[OptionalBackgroundIndex].
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Campfire")
	bool InteractWithCampfire(AActor* InteractingActor, int32 OptionalBackgroundIndex = -1);

	/** Hot-swaps InteractingActor to AvailableBackgroundPresets[PresetIndex] and dries all powder. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Campfire")
	bool HotSwapBackgroundByIndex(AActor* InteractingActor, int32 PresetIndex);

	/** Hot-swaps InteractingActor to an explicit UFrontierBackgroundDataAsset and dries all powder. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Campfire")
	bool HotSwapBackgroundPreset(AActor* InteractingActor, UFrontierBackgroundDataAsset* NewBackground);

	/** Cycles to the next preset in AvailableBackgroundPresets, applies it to InteractingActor, and dries powder. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Campfire")
	UFrontierBackgroundDataAsset* CycleAndApplyNextBackground(AActor* InteractingActor);

	UFUNCTION(BlueprintPure, Category = "Frontier|Campfire")
	int32 GetBackgroundPresetCount() const { return AvailableBackgroundPresets.Num(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Campfire")
	UFrontierBackgroundDataAsset* GetBackgroundPresetAt(int32 PresetIndex) const;

	/** Auto-populates AvailableBackgroundPresets from /Game/Frontier1755/Data/Backgrounds if empty. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Campfire")
	void EnsureDefaultBackgroundPresetsLoaded();

	UPROPERTY(BlueprintAssignable, Category = "Frontier|Campfire")
	FOnCampfireInteracted OnCampfireInteracted;

	/** All hot-swappable DA_BG_* presets available at this campfire (5 canonical backgrounds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Campfire")
	TArray<TObjectPtr<UFrontierBackgroundDataAsset>> AvailableBackgroundPresets;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Campfire", meta = (ClampMin = "80.0"))
	float InteractionRadiusCm = 280.0f;

	/** Base point-light intensity (lumens/unitless) before organic campfire flicker modulation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Campfire|Visuals", meta = (ClampMin = "0.0"))
	float BaseFireLightIntensity = 5200.0f;

	/** Fractional flicker amplitude (0.22 = +/- 22% organic firelight warmth). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Campfire|Visuals", meta = (ClampMin = "0.0", ClampMax = "0.8"))
	float FireFlickerAmplitude = 0.22f;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<USceneComponent> SceneRoot = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UStaticMeshComponent> HearthBaseMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UPointLightComponent> FireWarmLight = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<USphereComponent> InteractionSphere = nullptr;

private:
	int32 CurrentCycleIndex = -1;
	float FlickerElapsedSeconds = 0.0f;
};

/**
 * Shallow frontier creek water zone placed in Map_CombatGym.
 * Wading through the creek dampens flintlock pan powder (PowderDampness -> Status.Powder.Damp)
 * until dried at an AFrontierCampfireActor.
 */
UCLASS(BlueprintType, Blueprintable)
class FRONTIER1755_API AFrontierCreekWaterActor : public AActor
{
	GENERATED_BODY()

public:
	AFrontierCreekWaterActor();

	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Environment", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AppliedPowderDampness = 0.75f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UBoxComponent> WaterOverlapBox = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UStaticMeshComponent> WaterVisualMesh = nullptr;

protected:
	UFUNCTION()
	void OnWaterBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);
};
