// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "AnimNotifyState_MeleeHitTrace.generated.h"

class AActor;
class UAnimMontage;
class UNiagaraSystem;

UENUM(BlueprintType)
enum class EFrontierMeleeHitOutcome : uint8
{
	None,
	Parried,
	Blocked,
	DirectHit
};

/**
 * Sweeps active AFrontierWeaponActor sockets TraceStart -> TraceEnd every tick using
 * UKismetSystemLibrary::SphereTraceMulti (Radius = 12.0f, channel Trace_WeaponMelee)
 * and resolves Parry Deflection, Guard Block, or Direct Health/Posture damage.
 */
UCLASS(meta = (DisplayName = "Frontier Melee Hit Trace"))
class FRONTIER1755_API UAnimNotifyState_MeleeHitTrace : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	static constexpr float DefaultTraceRadiusCm = 12.0f;
	static constexpr float FrontalParryArcMinDot = 0.35f; // Frontal ~140 degree arc
	static constexpr float ParryAttackerPostureDamage = 45.0f;
	static constexpr float BlockedPostureDamageRatio = 0.60f;

	virtual FString GetNotifyName_Implementation() const override;

	virtual void NotifyBegin(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		float TotalDuration,
		const FAnimNotifyEventReference& EventReference) override;

	virtual void NotifyTick(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		float FrameDeltaTime,
		const FAnimNotifyEventReference& EventReference) override;

	virtual void NotifyEnd(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	/**
	 * Reusable sweep & hit resolution shared by NotifyTick and procedural greybox melee swings.
	 * Updates InOutHitActorsThisWindow so each struck target is resolved at most once per swing.
	 */
	static int32 PerformSweepAndResolveHits(
		AActor* AttackerActor,
		TSet<TWeakObjectPtr<AActor>>& InOutHitActorsThisWindow,
		float InTraceRadiusCm = DefaultTraceRadiusCm,
		float InDamageScale = 1.0f,
		UNiagaraSystem* OptionalParrySparkVFX = nullptr,
		UAnimMontage* OptionalAttackerDeflectMontage = nullptr);

	/** Resolves Parry / Block / DirectHit against a single struck TargetActor. */
	static EFrontierMeleeHitOutcome ResolveSingleMeleeImpact(
		AActor* AttackerActor,
		AActor* TargetActor,
		const FVector& ImpactLocation,
		float InDamageScale = 1.0f,
		UNiagaraSystem* OptionalParrySparkVFX = nullptr,
		UAnimMontage* OptionalAttackerDeflectMontage = nullptr);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "1.0"))
	float TraceRadiusCm = DefaultTraceRadiusCm;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Melee", meta = (ClampMin = "0.1"))
	float DamageScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frontier|Melee")
	TObjectPtr<UNiagaraSystem> ParrySparkVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frontier|Melee")
	TObjectPtr<UAnimMontage> AttackerDeflectMontage = nullptr;

private:
	/** Per-mesh hit tracking so simultaneous characters sharing a montage asset never collide. */
	TMap<TWeakObjectPtr<USkeletalMeshComponent>, TSet<TWeakObjectPtr<AActor>>> HitActorsByMesh;
};
