#pragma once

#include "CoreMinimal.h"
#include "StatTypes.generated.h"

// Remplace l'enum BP E_StatType
UENUM(BlueprintType)
enum class EKLStat : uint8
{
	MaxHealth,
	MaxStamina,
	Damage,
	Defense,
	MoveSpeed,
	XPGain
};

// Remplace l'enum BP E_EquipSlot
UENUM(BlueprintType)
enum class EEquipSlot : uint8
{
	None       UMETA(DisplayName = "Aucun"),
	Head       UMETA(DisplayName = "Tête"),
	Body       UMETA(DisplayName = "Torse"),
	Weapon     UMETA(DisplayName = "Arme"),
	Accessory1 UMETA(DisplayName = "Accessoire 1"),
	Accessory2 UMETA(DisplayName = "Accessoire 2"),
	Count      UMETA(Hidden)
};

// Remplace le struct BP ST_StatModifier
USTRUCT(BlueprintType)
struct FStatModifier
{
	GENERATED_BODY()

	// Origine du bonus (nom de l'objet équipé) : permet de retirer tous ses bonus d'un coup
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	FName SourceId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	EKLStat Stat = EKLStat::MaxHealth;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	float Value = 0.f;

	// true = pourcentage, false = valeur fixe
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	bool bPercent = false;
};
