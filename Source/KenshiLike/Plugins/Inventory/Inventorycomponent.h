#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InventoryComponent.generated.h"

class UItemDefinitionBase;

// Remplace le struct BP ST_InventoryItem
USTRUCT(BlueprintType)
struct FInventoryItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
	TObjectPtr<UItemDefinitionBase> ItemDefinition = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory", meta = (ClampMin = "0"))
	int32 Quantity = 0;

	bool IsEmpty() const { return ItemDefinition == nullptr || Quantity <= 0; }
	void Clear() { ItemDefinition = nullptr; Quantity = 0; }
};

// Broadcast à chaque modification : à binder dans l'UI pour se rafraîchir
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnGoldChanged, int32, NewAmount, int32, Delta);

// Remplace BP_InventoryComponent. Inventaire à slots fixes avec stacks.
UCLASS(ClassGroup = (Inventory), Blueprintable, BlueprintType, meta = (BlueprintSpawnableComponent))
class UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// --- Réglages (reprends les valeurs de ton ancien BP) ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory", meta = (ClampMin = "1"))
	int32 MaxSlots = 20;

	// Taille max d'un stack, pour les objets qui ne définissent pas la leur (MaxStack = 0)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory", meta = (ClampMin = "1"))
	int32 MaxStack = 99;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
	bool bAutoInitialize = true;

	// SwapItems fusionne les stacks si les deux slots contiennent le même item
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
	bool bMergeStacksOnSwap = true;

	// Lecture seule en BP : modifie-le via les fonctions ci-dessous
	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category = "Inventory")
	TArray<FInventoryItem> Inventory;

	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnInventoryChanged OnInventoryChanged;

	// --- Bourse : la monnaie (items bIsCurrency, ex. PDA_Gold) est comptée à part, sans prendre de case ---
	// Uniquement pour l'inventaire du joueur : un coffre / cadavre garde son or en case pour qu'on puisse le looter.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory|Bourse")
	bool bUseWallet = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory|Bourse")
	int32 Gold = 0;

	UPROPERTY(BlueprintAssignable, Category = "Inventory|Bourse")
	FOnGoldChanged OnGoldChanged;

	UFUNCTION(BlueprintPure, Category = "Inventory|Bourse")
	bool UsesWallet() const;

	UFUNCTION(BlueprintCallable, Category = "Inventory|Bourse")
	void AddGold(int32 Amount);

	// Tout ou rien : false si pas assez d'or
	UFUNCTION(BlueprintCallable, Category = "Inventory|Bourse")
	bool SpendGold(int32 Amount);

	// Déplace l'or rangé dans des cases vers la bourse (si la bourse est active)
	UFUNCTION(BlueprintCallable, Category = "Inventory|Bourse")
	void MigrateCurrencyToWallet();

	// --- Poids (affiché dans l'inventaire, pas bloquant) ---
	UFUNCTION(BlueprintPure, Category = "Inventory")
	float GetTotalWeight() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory", meta = (ClampMin = "0"))
	float MaxWeight = 150.f;

	// --- API (mêmes noms que l'ancien BP) ---
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void InitializeInventory();

	// Ajoute autant que possible (stacks existants puis slots vides).
	// bSuccess = tout a été ajouté. RemainingQuantity = ce qui n'a pas tenu.
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void AddItem(UItemDefinitionBase* Item, int32 Quantity, bool& bSuccess, int32& RemainingQuantity);

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void CanAddItemInventory(UItemDefinitionBase* Item, int32 Quantity, bool& CanAdd) const;

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void SwapItems(int32 IndexA, int32 IndexB);

	// --- Nouveau (utilisé par le crafting) ---
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetItemCount(const UItemDefinitionBase* Item) const;

	// Tout ou rien : retourne false sans rien retirer si la quantité n'est pas disponible
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool RemoveItem(UItemDefinitionBase* Item, int32 Quantity);

	// Vide une case (ex. transfert vers un autre inventaire)
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ClearSlot(int32 SlotIndex);

	// --- C++ uniquement ---
	bool CanAddItem(const UItemDefinitionBase* Item, int32 Quantity) const;
	const TArray<FInventoryItem>& GetSlots() const { return Inventory; }
	void RestoreSlots(const TArray<FInventoryItem>& Snapshot);
	void RestoreGold(int32 Amount);

protected:
	virtual void BeginPlay() override;

private:
	int32 GetStackLimit(const UItemDefinitionBase* Item) const;
	int32 GetFreeSpaceFor(const UItemDefinitionBase* Item) const;
	bool GoesToWallet(const UItemDefinitionBase* Item) const;
};