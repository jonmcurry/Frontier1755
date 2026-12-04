# 03 — Weapon Schemas, Ballistics & Progression Data

## 1. `UFrontierWeaponDataAsset` Schema (`UPrimaryDataAsset`)
Every weapon in `Content/Frontier1755/Data/Weapons/` derives from `UFrontierWeaponDataAsset`:

```cpp
UCLASS(BlueprintType)
class FRONTIER1755_API UFrontierWeaponDataAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    EFrontierEquipmentSlot AllowedSlot;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    EFrontierWeaponCategory Category;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    EFrontierMasterySkill GoverningSkill;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    TSubclassOf<class AFrontierWeaponActor> WeaponActorClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    FName EquippedSocketName; // e.g., "hand_r"

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    FName HolsteredSocketName; // e.g., "spine_rifle", "pelvis_l"

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
    float BaseHealthDamage = 40.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
    float PostureDamage = 30.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Defense")
    float BlockStaminaCost = 22.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Ranged")
    bool bIsFirearm = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Ranged", meta = (EditCondition = "bIsFirearm"))
    float EffectiveRangeCm = 8000.0f; // 80m for Long Rifle, 3500cm for Musket

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Ranged", meta = (EditCondition = "bIsFirearm"))
    float BaseSpreadDegrees = 0.8f; // 0.35 for Rifled, 2.2 for Smoothbore

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Ranged", meta = (EditCondition = "bIsFirearm"))
    float BaseMisfireChance = 0.03f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
    TObjectPtr<UAnimMontage> PrimaryActionMontage;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
    TObjectPtr<UAnimMontage> HeavyActionMontage;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
    TObjectPtr<UAnimMontage> ReloadMontage;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
    TObjectPtr<UAnimMontage> EquipMontage;
};