#include "InventorySlotWidget.h"
#include "../Inventory/InventoryComponent.h"
#include "../Inventory/Crafting/ItemDefinitionBase.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

void UInventorySlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (SlotButton) SlotButton->OnClicked.AddDynamic(this, &UInventorySlotWidget::HandleClicked);
}

void UInventorySlotWidget::Setup(int32 InSlotIndex, bool bInIsLootSlot)
{
	SlotIndex = InSlotIndex;
	bIsLootSlot = bInIsLootSlot;
}

void UInventorySlotWidget::UpdateSlot(const FInventoryItem& Item)
{
	const bool bHasItem = Item.ItemDefinition != nullptr;
	if (ItemIcon) ItemIcon->SetBrushFromTexture(bHasItem ? Item.ItemDefinition->GetIcon() : EmptyIcon.Get());
	if (QuantityText) QuantityText->SetText(FText::AsNumber(bHasItem ? Item.Quantity : 0));
}

void UInventorySlotWidget::HandleClicked()
{
	OnSlotClicked.Broadcast(SlotIndex, bIsLootSlot);
}
