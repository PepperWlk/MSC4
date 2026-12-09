#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "../../Stats/StatTypes.h"
#include "ItemDefinitionBase.generated.h"

// Remplace l'enum BP E_ItemType
UENUM(BlueprintType)
enum class EItemType : uint8
{
	Weapon     UMETA(DisplayName = "Arme"),
	Armor      UMETA(DisplayName = "Armure"),
	Consumable UMETA(DisplayName = "Consommable"),
	Material   UMETA(DisplayName = "Matériau"),
	Quest      UMETA(DisplayName = "Quête"),
	Misc       UMETA(DisplayName = "Divers")
};

// Remplace l'enum BP E_ItemRarity
UENUM(BlueprintType)
enum class EItemRarity : uint8
{
	Common    UMETA(DisplayName = "Commun"),
	Uncommon  UMETA(DisplayName = "Peu commun"),
	Rare      UMETA(DisplayName = "Rare"),
	Epic      UMETA(DisplayName = "Épique"),
	Legendary UMETA(DisplayName = "Légendaire"),
	Dev       UMETA(DisplayName = "Dev")
};

// Définition d'un objet (PDA_ItemDefinition n'est plus qu'un Blueprint vide qui en hérite).
UCLASS(Abstract, BlueprintType)
class KENSHILIKE_API UItemDefinitionBase : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FName ItemID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	TObjectPtr<UTexture2D> Icon;

	// Taille max d'un stack. 0 = utiliser MaxStack du composant d'inventaire.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0"))
	int32 MaxStack = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0"))
	float Weight = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	EItemType ItemType = EItemType::Misc;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	EItemRarity Rarity = EItemRarity::Common;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Équipement")
	EEquipSlot EquipSlot = EEquipSlot::None;

	// Bonus appliqués à la progression quand l'objet est équipé (SourceId est rempli automatiquement)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Équipement")
	TArray<FStatModifier> StatModifiers;

	// Monnaie (ex. PDA_Gold) : le joueur ne la range pas dans une case, elle est comptée dans sa bourse.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	bool bIsCurrency = false;

	UFUNCTION(BlueprintPure, Category = "Item")
	FText GetDisplayName() const { return DisplayName; }

	UFUNCTION(BlueprintPure, Category = "Item")
	UTexture2D* GetIcon() const { return Icon; }

	// Texte affiché dans le panneau de stats de l'établi / de l'inventaire
	UFUNCTION(BlueprintPure, Category = "Item")
	FText GetStatsText() const;

	// --- Accès par index, utilisés par l'écran d'inventaire ---
	float GetItemWeight() const { return Weight; }
	int32 GetEquipSlotIndex() const { return static_cast<int32>(EquipSlot); }
	int32 GetItemTypeIndex() const { return static_cast<int32>(ItemType); }
	int32 GetRarityIndex() const { return static_cast<int32>(Rarity); }
	FText GetDescriptionText() const { return Description; }
};
