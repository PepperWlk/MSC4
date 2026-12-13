#include "LootInventoryWidget.h"
#include "InventorySlotWidget.h"
#include "../Inventory/InventoryComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/UniformGridPanel.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ULootInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
}

void ULootInventoryWidget::Open(UInventoryComponent* PlayerInventory, UInventoryComponent* LootInventory)
{
	PlayerInventoryComponent = PlayerInventory;
	LootInventoryComponent = LootInventory;

	AddToViewport();
	CreateSlots(PlayerInventoryGrid, PlayerSlots, false);
	CreateSlots(LootInventoryGrid, LootSlots, true);
	Refresh();

	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetShowMouseCursor(true);
		UWidgetBlueprintLibrary::SetInputMode_GameAndUIEx(PC, this, EMouseLockMode::DoNotLock, true);
	}
}

void ULootInventoryWidget::Close()
{
	RemoveFromParent();
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetShowMouseCursor(false);
		UWidgetBlueprintLibrary::SetInputMode_GameOnly(PC);
	}
}

void ULootInventoryWidget::NativeDestruct()
{
	OnLootClosed.Broadcast();
	OnLootClosed.Clear();
	Super::NativeDestruct();
}

FReply ULootInventoryWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		Close();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void ULootInventoryWidget::CreateSlots(UUniformGridPanel* Grid, TArray<TObjectPtr<UInventorySlotWidget>>& OutSlots, bool bLoot)
{
	if (!Grid || !SlotWidgetClass) return;

	for (int32 i = 0; i < SlotsPerInventory; ++i)
	{
		UInventorySlotWidget* SlotWidget = CreateWidget<UInventorySlotWidget>(this, SlotWidgetClass);
		SlotWidget->Setup(i, bLoot);
		SlotWidget->OnSlotClicked.AddUObject(this, &ULootInventoryWidget::HandleSlotClicked);
		Grid->AddChildToUniformGrid(SlotWidget, i / Columns, i % Columns);
		OutSlots.Add(SlotWidget);
	}
}

void ULootInventoryWidget::Refresh()
{
	auto Fill = [](const TArray<TObjectPtr<UInventorySlotWidget>>& Slots, const UInventoryComponent* Inventory)
	{
		if (!Inventory) return;
		const TArray<FInventoryItem>& Items = Inventory->GetSlots();
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			Slots[i]->UpdateSlot(Items.IsValidIndex(i) ? Items[i] : FInventoryItem());
		}
	};
	Fill(PlayerSlots, PlayerInventoryComponent);
	Fill(LootSlots, LootInventoryComponent);
}

void ULootInventoryWidget::HandleSlotClicked(int32 SlotIndex, bool bIsLootSlot)
{
	if (bIsLootSlot)
	{
		TransferItem(LootInventoryComponent, PlayerInventoryComponent, SlotIndex);
	}
	else
	{
		TransferItem(PlayerInventoryComponent, LootInventoryComponent, SlotIndex);
	}
}

void ULootInventoryWidget::TransferItem(UInventoryComponent* Source, UInventoryComponent* Target, int32 SlotIndex)
{
	if (!Source || !Target || !Source->GetSlots().IsValidIndex(SlotIndex)) return;

	const FInventoryItem Item = Source->GetSlots()[SlotIndex];
	if (Item.IsEmpty() || !Target->CanAddItem(Item.ItemDefinition, Item.Quantity)) return;

	bool bSuccess = false;
	int32 Remaining = 0;
	Target->AddItem(Item.ItemDefinition, Item.Quantity, bSuccess, Remaining);
	if (bSuccess)
	{
		Source->ClearSlot(SlotIndex);
		Refresh();
	}
}
