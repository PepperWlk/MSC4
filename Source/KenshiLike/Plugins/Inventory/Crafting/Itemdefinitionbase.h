#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "ItemDefinitionBase.generated.h"

// Classe de base C++ pour PDA_ItemDefinition (Blueprint).
// Aucune variable ici : tes données BP existantes restent intactes.
// Le BP surcharge simplement ces 3 fonctions (Override > ...).
UCLASS(Abstract, BlueprintType)
class UItemDefinitionBase : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Item")
	FText GetDisplayName() const;
	virtual FText GetDisplayName_Implementation() const { return FText::GetEmpty(); }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Item")
	UTexture2D* GetIcon() const;
	virtual UTexture2D* GetIcon_Implementation() const { return nullptr; }

	// Texte multi-lignes affiché dans le panneau de stats de l'établi
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Item")
	FText GetStatsText() const;
	virtual FText GetStatsText_Implementation() const { return FText::GetEmpty(); }

	// Taille max d'un stack pour cet item. 0 = utiliser MaxStack du composant d'inventaire.
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Item")
	int32 GetMaxStack() const;
	virtual int32 GetMaxStack_Implementation() const { return 0; }

	// Monnaie (ex. PDA_Gold) : le joueur ne la range pas dans une case, elle est comptée dans sa bourse.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	bool bIsCurrency = false;

	// --- Lecture des variables du PDA Blueprint (par nom), pour l'interface ---
	UFUNCTION(BlueprintPure, Category = "Item")
	float GetItemWeight() const;          // variable "Weight"

	UFUNCTION(BlueprintPure, Category = "Item")
	int32 GetEquipSlotIndex() const;      // E_EquipSlot : 0 = aucun, 1 Tête, 2 Torse, 3 Arme, 4-5 Accessoires

	UFUNCTION(BlueprintPure, Category = "Item")
	int32 GetItemTypeIndex() const;       // E_ItemType : 0 Arme, 1 Armure, 2 Consommable, 3 Matériau, 4 Quête, 5 Divers

	UFUNCTION(BlueprintPure, Category = "Item")
	int32 GetRarityIndex() const;         // E_ItemRarity : 0 Commun ... 4 Légendaire, 5 Dev

	UFUNCTION(BlueprintPure, Category = "Item")
	FText GetDescriptionText() const;     // variable "Description"

private:
	int32 ReadIntVariable(FName Name, int32 Default) const;
};