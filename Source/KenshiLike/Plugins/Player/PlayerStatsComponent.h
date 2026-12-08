#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PlayerStatsComponent.generated.h"

/** États (statuts) du joueur affichés sous forme d'icônes à côté de la vie. */
UENUM(BlueprintType)
enum class EPlayerStatus : uint8
{
    Hungry      UMETA(DisplayName = "Faim"),
    Tired       UMETA(DisplayName = "Fatigue"),
    Thirsty     UMETA(DisplayName = "Soif"),
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerStatusChanged, EPlayerStatus, Status, bool, bActive);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class KENSHILIKE_API UPlayerStatsComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UPlayerStatsComponent();

protected:
    virtual void BeginPlay() override;

public:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    // --- SOIF ---
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Thirst")
    float MaxThirst = 100.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats|Thirst")
    float CurrentThirst;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Thirst")
    float ThirstDecreaseRate = 0.3f; // Points perdus par seconde

    /** En dessous de ce pourcentage (0-1), le joueur a soif (icône affichée). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Thirst", meta = (ClampMin = "0", ClampMax = "1"))
    float ThirstyThreshold = 0.3f;

    /** Vrai quand la soif est à 0. */
    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Stats|Thirst")
    bool isDehydrated = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats|Thirst")
    bool isThirsty = false;

    // --- FAIM ---
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Hunger")
    float MaxHunger = 100.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats|Hunger")
    float CurrentHunger;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Hunger")
    float HungerDecreaseRate = 0.25f; // Points perdus par seconde

    /** En dessous de ce pourcentage (0-1), le joueur a faim (icône affichée). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Hunger", meta = (ClampMin = "0", ClampMax = "1"))
    float HungryThreshold = 0.3f;

    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Stats|Hunger")
    bool isHungry = false;

    /** Vrai quand la faim est à 0. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats|Hunger")
    bool isStarving = false;

    // --- FATIGUE (0 = reposé, Max = épuisé) ---
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Fatigue")
    float MaxFatigue = 100.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats|Fatigue")
    float CurrentFatigue = 0.0f;

    /** Fatigue gagnée par seconde, en permanence. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Fatigue")
    float FatigueIncreaseRate = 0.12f;

    /** Fatigue gagnée par point d'endurance dépensé (sprint, attaques, esquives). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Fatigue")
    float FatiguePerStaminaSpent = 0.04f;

    /** Fatigue récupérée par seconde quand le joueur est immobile. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Fatigue")
    float FatigueRecoveryWhenIdle = 0.6f;

    /** Au-dessus de ce pourcentage (0-1), le joueur est fatigué (icône affichée). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Fatigue", meta = (ClampMin = "0", ClampMax = "1"))
    float TiredThreshold = 0.7f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats|Fatigue")
    bool isTired = false;

    // --- ENDURANCE (STAMINA) ---
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Stamina")
    float MaxStamina = 100.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats|Stamina")
    float CurrentStamina;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Stamina")
    float StaminaDrainRate = 20.0f; // Consommation par seconde en sprint

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Stamina")
    float StaminaRegenRate = 15.0f; // Régénération par seconde au repos

    /** Délai (s) après une dépense d'endurance avant que la régénération reprenne. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Stamina")
    float StaminaRegenDelay = 1.0f;

    // --- EFFETS DES ÉTATS ---

    /** Multiplicateur de régénération d'endurance quand le joueur est fatigué. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Effects", meta = (ClampMin = "0", ClampMax = "1"))
    float TiredStaminaRegenMultiplier = 0.5f;

    /** Multiplicateur de vitesse quand le joueur est fatigué. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Effects", meta = (ClampMin = "0", ClampMax = "1"))
    float TiredSpeedMultiplier = 0.9f;

    /** Multiplicateur de vitesse quand le joueur meurt de faim (faim à 0). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Effects", meta = (ClampMin = "0", ClampMax = "1"))
    float StarvingSpeedMultiplier = 0.9f;

    // --- ÉVÉNEMENTS ---

    /** Appelé quand un état apparaît ou disparaît (faim, fatigue, soif). */
    UPROPERTY(BlueprintAssignable, Category = "Stats|Status")
    FOnPlayerStatusChanged OnStatusChanged;

    // --- FONCTIONS DE MODIFICATION ---
    UFUNCTION(BlueprintCallable, Category = "Stats|Actions")
    void ModifyThirst(float Amount);

    UFUNCTION(BlueprintCallable, Category = "Stats|Actions")
    void ModifyHunger(float Amount);

    /** Valeur négative = dépense (bloque la régénération un court instant et fatigue un peu). */
    UFUNCTION(BlueprintCallable, Category = "Stats|Actions")
    void ModifyStamina(float Amount);

    /** Valeur négative = repos. */
    UFUNCTION(BlueprintCallable, Category = "Stats|Actions")
    void ModifyFatigue(float Amount);

    // --- LECTURE ---
    UFUNCTION(BlueprintPure, Category = "Stats|Status")
    bool HasStatus(EPlayerStatus Status) const;

    /** Multiplicateur de vitesse de déplacement dû aux états (1 = normal). */
    UFUNCTION(BlueprintPure, Category = "Stats|Status")
    float GetMovementSpeedMultiplier() const;

    UFUNCTION(BlueprintPure, Category = "Stats|Status")
    float GetHungerPercent() const { return MaxHunger > 0.f ? CurrentHunger / MaxHunger : 0.f; }

    UFUNCTION(BlueprintPure, Category = "Stats|Status")
    float GetThirstPercent() const { return MaxThirst > 0.f ? CurrentThirst / MaxThirst : 0.f; }

    UFUNCTION(BlueprintPure, Category = "Stats|Status")
    float GetFatiguePercent() const { return MaxFatigue > 0.f ? CurrentFatigue / MaxFatigue : 0.f; }

    UFUNCTION(BlueprintPure, Category = "Stats|Status")
    float GetStaminaPercent() const { return MaxStamina > 0.f ? CurrentStamina / MaxStamina : 0.f; }

private:
    void UpdateStatusFlags();
    void SetStatusFlag(bool& Flag, bool bNewValue, EPlayerStatus Status);

    float LastStaminaSpendTime = -100.f;
};
