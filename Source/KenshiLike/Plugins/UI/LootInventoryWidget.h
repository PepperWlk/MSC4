#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LootInventoryWidget.generated.h"

class UInventoryComponent;
class UInventorySlotWidget;
class UUniformGridPanel;

/**
 * Fenêtre de butin : l'inventaire du joueur à gauche, celui du conteneur à droite (parent de WBP_LootInventory).
 * Cliquer une case transfère tout son contenu dans l'autre inventaire. Échap ferme la fenêtre.
 */
UCLASS()
class KENSHILIKE_API ULootInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Crée les cases, affiche la fenêtre et donne la souris au joueur. */
	void Open(UInventoryComponent* PlayerInventory, UInventoryComponent* LootInventory);

	void Close();

	/** Diffusé quand la fenêtre quitte l'écran (Échap, Close ou RemoveFromParent). */
	FSimpleMulticastDelegate OnLootClosed;

protected:
	virtual void NativeDestruct() override;
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UPROPERTY(EditAnywhere, Category = "Loot")
	TSubclassOf<UInventorySlotWidget> SlotWidgetClass;

	/** Nombre de cases affichées par inventaire. */
	UPROPERTY(EditAnywhere, Category = "Loot", meta = (ClampMin = "1"))
	int32 SlotsPerInventory = 20;

	UPROPERTY(EditAnywhere, Category = "Loot", meta = (ClampMin = "1"))
	int32 Columns = 5;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUniformGridPanel> PlayerInventoryGrid;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUniformGridPanel> LootInventoryGrid;

private:
	void CreateSlots(UUniformGridPanel* Grid, TArray<TObjectPtr<UInventorySlotWidget>>& OutSlots, bool bLoot);
	void Refresh();
	void HandleSlotClicked(int32 SlotIndex, bool bIsLootSlot);
	void TransferItem(UInventoryComponent* Source, UInventoryComponent* Target, int32 SlotIndex);

	UPROPERTY(Transient) TObjectPtr<UInventoryComponent> PlayerInventoryComponent;
	UPROPERTY(Transient) TObjectPtr<UInventoryComponent> LootInventoryComponent;
	UPROPERTY(Transient) TArray<TObjectPtr<UInventorySlotWidget>> PlayerSlots;
	UPROPERTY(Transient) TArray<TObjectPtr<UInventorySlotWidget>> LootSlots;
};
