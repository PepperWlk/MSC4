#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InventorySlotWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;
class UTexture2D;
struct FInventoryItem;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnInventorySlotClicked, int32 /*SlotIndex*/, bool /*bIsLootSlot*/);

/** Case d'inventaire cliquable de la fenêtre de butin (parent de WBP_InventorySlot). */
UCLASS()
class KENSHILIKE_API UInventorySlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(int32 InSlotIndex, bool bInIsLootSlot);
	void UpdateSlot(const FInventoryItem& Item);

	FOnInventorySlotClicked OnSlotClicked;

protected:
	virtual void NativeOnInitialized() override;

	/** Icône affichée dans une case vide. */
	UPROPERTY(EditAnywhere, Category = "Slot")
	TObjectPtr<UTexture2D> EmptyIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ItemIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> SlotButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> QuantityText;

private:
	UFUNCTION()
	void HandleClicked();

	int32 SlotIndex = 0;
	bool bIsLootSlot = false;
};
