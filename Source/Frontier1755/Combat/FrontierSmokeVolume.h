// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierSmokeVolume.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UPrimitiveComponent;
class USphereComponent;
struct FHitResult;

/**
 * Lingering black-powder gunsmoke cloud (default 350 cm radius) spawned on flintlock discharge.
 * Grants Status.ObscuredBySmoke to overlapping characters and blocks AI sightlines through the cloud.
 */
UCLASS(BlueprintType, Blueprintable)
class FRONTIER1755_API AFrontierSmokeVolume : public AActor
{
	GENERATED_BODY()

public:
	static constexpr float DefaultSmokeRadiusCm = 350.0f;

	AFrontierSmokeVolume();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintCallable, Category = "Frontier|Smoke")
	void SetSmokeRadiusCm(float InRadiusCm);

	/** Actively scans ECC_Pawn within SmokeRadiusCm and syncs Status.ObscuredBySmoke on overlapping characters. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Smoke")
	void RefreshObscuredActorsInRadius();

	UFUNCTION(BlueprintPure, Category = "Frontier|Smoke")
	float GetSmokeRadiusCm() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Smoke")
	USphereComponent* GetSmokeSphere() const { return SmokeSphere; }

	/** Returns true if the world-space line segment [Start, End] passes through any active AFrontierSmokeVolume. */
	UFUNCTION(BlueprintPure, Category = "Frontier|Smoke", meta = (WorldContext = "WorldContextObject"))
	static bool IsSightlineObscuredBySmoke(const UObject* WorldContextObject, const FVector& Start, const FVector& End);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Smoke", meta = (ClampMin = "50.0"))
	float SmokeRadiusCm = DefaultSmokeRadiusCm;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Smoke", meta = (ClampMin = "0.5"))
	float SmokeDurationSeconds = 6.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Smoke")
	TObjectPtr<UNiagaraSystem> SmokeNiagaraAsset = nullptr;

protected:
	UFUNCTION()
	void OnSmokeSphereBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void OnSmokeSphereEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<USphereComponent> SmokeSphere = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UNiagaraComponent> SmokeVFXComponent = nullptr;

private:
	void ApplySmokeTagToActor(AActor* TargetActor, bool bObscured);

	TSet<TWeakObjectPtr<AActor>> ObscuredActors;
};
