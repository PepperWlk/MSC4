#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StatTypes.h"
#include "ProgressionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnProgressionEvent);

/**
 * Niveau, expérience, vie et stats dérivées du joueur (remplace la logique de BP_ProgressionComponent).
 * Les bonus d'équipement arrivent sous forme de FStatModifier (valeur fixe ou pourcentage).
 */
UCLASS(ClassGroup = (Stats), Blueprintable, BlueprintType, meta = (BlueprintSpawnableComponent))
class KENSHILIKE_API UProgressionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// ------------------------------------------------------------------ Niveau
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression", meta = (ClampMin = "1"))
	int32 Level = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression", meta = (ClampMin = "1"))
	int32 MaxLevel = 50;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression")
	float CurrentXP = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression")
	float XPToNext = 100.f;

	// XP du niveau suivant = 80 x Niveau ^ XPCurve
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression")
	float XPCurve = 1.45f;

	// ------------------------------------------------------------------ Croissance par niveau
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression|Croissance")
	float BaseMaxHealth = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression|Croissance")
	float HealthPerLevel = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression|Croissance")
	float BaseMaxStamina = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression|Croissance")
	float StaminaPerLevel = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression|Croissance")
	float DamagePercentPerLevel = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression|Croissance")
	float DefensePercentPerLevel = 1.5f;

	// ------------------------------------------------------------------ Stats calculées
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression|Stats")
	float CurrentHealth = 100.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression|Stats")
	float MaxHealth = 100.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression|Stats")
	float MaxStamina = 100.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression|Stats")
	float DamageMultiplier = 1.f;

	// Réduction des dégâts reçus, en %, plafonnée à 80
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression|Stats")
	float DefensePercent = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression|Stats")
	float XPGainMultiplier = 1.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression|Stats")
	float MoveSpeedMultiplier = 1.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Progression|Stats")
	TArray<FStatModifier> StatModifiers;

	UPROPERTY(BlueprintAssignable, Category = "Progression")
	FOnProgressionEvent OnLevelUp;

	UPROPERTY(BlueprintAssignable, Category = "Progression")
	FOnProgressionEvent OnDied;

	// ------------------------------------------------------------------ API
	UFUNCTION(BlueprintCallable, Category = "Progression")
	void AddXP(float Amount);

	// Applique la défense puis retire la vie. Retourne les dégâts réellement subis (au moins 1).
	UFUNCTION(BlueprintCallable, Category = "Progression")
	float TakeDamageAmount(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void Heal(float Amount);

	// Dégâts de base + bonus fixes, multipliés par DamageMultiplier
	UFUNCTION(BlueprintPure, Category = "Progression")
	float GetOutgoingDamage(float BaseDamage) const;

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void AddModifier(const FStatModifier& Modifier);

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void RemoveModifiersBySource(FName SourceId);

	UFUNCTION(BlueprintPure, Category = "Progression")
	float GetModifierTotal(EKLStat Stat, bool bPercent) const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	bool IsDead() const { return CurrentHealth <= 0.f; }

protected:
	virtual void BeginPlay() override;

private:
	void RecalculateStats();
	void CheckLevelUp();
	// Recopie MaxStamina dans le PlayerStatsComponent ; bRefill = remet l'endurance au max
	void SyncStamina(bool bRefill);
};
