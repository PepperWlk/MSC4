#include "InventoryComponent.h"
#include "Crafting/ItemDefinitionBase.h"
#include "GameFramework/Pawn.h"

void UInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	if (bAutoInitialize && Inventory.IsEmpty())
		InitializeInventory();
	MigrateCurrencyToWallet();
}

// ---------------------------------------------------------------------------
// Bourse
// ---------------------------------------------------------------------------
bool UInventoryComponent::UsesWallet() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return bUseWallet && Pawn && Pawn->IsPlayerControlled();
}

bool UInventoryComponent::GoesToWallet(const UItemDefinitionBase* Item) const
{
	return Item && Item->bIsCurrency && UsesWallet();
}

void UInventoryComponent::AddGold(int32 Amount)
{
	if (Amount <= 0) return;
	Gold += Amount;
	OnGoldChanged.Broadcast(Gold, Amount);
	OnInventoryChanged.Broadcast();
}

bool UInventoryComponent::SpendGold(int32 Amount)
{
	if (Amount <= 0) return true;
	if (Gold < Amount) return false;
	Gold -= Amount;
	OnGoldChanged.Broadcast(Gold, -Amount);
	OnInventoryChanged.Broadcast();
	return true;
}

void UInventoryComponent::RestoreGold(int32 Amount)
{
	if (Amount == Gold) return;
	const int32 Delta = Amount - Gold;
	Gold = FMath::Max(0, Amount);
	OnGoldChanged.Broadcast(Gold, Delta);
	OnInventoryChanged.Broadcast();
}

void UInventoryComponent::MigrateCurrencyToWallet()
{
	if (!UsesWallet()) return;
	int32 Moved = 0;
	for (FInventoryItem& Slot : Inventory)
	{
		if (!Slot.IsEmpty() && Slot.ItemDefinition->bIsCurrency)
		{
			Moved += Slot.Quantity;
			Slot.Clear();
		}
	}
	if (Moved > 0) AddGold(Moved);
}

float UInventoryComponent::GetTotalWeight() const
{
	float Total = 0.f;
	for (const FInventoryItem& Slot : Inventory)
	{
		if (!Slot.IsEmpty()) Total += Slot.ItemDefinition->GetItemWeight() * Slot.Quantity;
	}
	return Total;
}

void UInventoryComponent::InitializeInventory()
{
	Inventory.Reset();
	Inventory.SetNum(FMath::Max(1, MaxSlots));
	OnInventoryChanged.Broadcast();
}

int32 UInventoryComponent::GetStackLimit(const UItemDefinitionBase* Item) const
{
	return (Item && Item->MaxStack > 0) ? Item->MaxStack : FMath::Max(1, MaxStack);
}

int32 UInventoryComponent::GetFreeSpaceFor(const UItemDefinitionBase* Item) const
{
	const int32 Stack = GetStackLimit(Item);
	int32 Space = 0;
	for (const FInventoryItem& Slot : Inventory)
	{
		if (Slot.IsEmpty())
			Space += Stack;
		else if (Slot.ItemDefinition == Item && Slot.Quantity < Stack)
			Space += Stack - Slot.Quantity;
	}
	return Space;
}

bool UInventoryComponent::CanAddItem(const UItemDefinitionBase* Item, int32 Quantity) const
{
	if (GoesToWallet(Item)) return Quantity > 0;
	return Item && Quantity > 0 && GetFreeSpaceFor(Item) >= Quantity;
}

void UInventoryComponent::CanAddItemInventory(UItemDefinitionBase* Item, int32 Quantity, bool& CanAdd) const
{
	CanAdd = CanAddItem(Item, Quantity);
}

void UInventoryComponent::AddItem(UItemDefinitionBase* Item, int32 Quantity, bool& bSuccess, int32& RemainingQuantity)
{
	RemainingQuantity = FMath::Max(0, Quantity);
	bSuccess = false;
	if (!Item || Quantity <= 0) return;

	if (GoesToWallet(Item))
	{
		MigrateCurrencyToWallet();
		AddGold(Quantity);
		RemainingQuantity = 0;
		bSuccess = true;
		return;
	}

	const int32 Stack = GetStackLimit(Item);

	// 1) Compléter les stacks existants
	for (FInventoryItem& Slot : Inventory)
	{
		if (RemainingQuantity <= 0) break;
		if (!Slot.IsEmpty() && Slot.ItemDefinition == Item && Slot.Quantity < Stack)
		{
			const int32 ToAdd = FMath::Min(Stack - Slot.Quantity, RemainingQuantity);
			Slot.Quantity += ToAdd;
			RemainingQuantity -= ToAdd;
		}
	}

	// 2) Remplir les slots vides
	for (FInventoryItem& Slot : Inventory)
	{
		if (RemainingQuantity <= 0) break;
		if (Slot.IsEmpty())
		{
			const int32 ToAdd = FMath::Min(Stack, RemainingQuantity);
			Slot.ItemDefinition = Item;
			Slot.Quantity = ToAdd;
			RemainingQuantity -= ToAdd;
		}
	}

	bSuccess = (RemainingQuantity <= 0);
	if (RemainingQuantity < Quantity)
		OnInventoryChanged.Broadcast();
}

int32 UInventoryComponent::GetItemCount(const UItemDefinitionBase* Item) const
{
	if (!Item) return 0;
	if (GoesToWallet(Item)) return Gold;
	int32 Total = 0;
	for (const FInventoryItem& Slot : Inventory)
	{
		if (!Slot.IsEmpty() && Slot.ItemDefinition == Item)
			Total += Slot.Quantity;
	}
	return Total;
}

bool UInventoryComponent::RemoveItem(UItemDefinitionBase* Item, int32 Quantity)
{
	if (!Item || Quantity <= 0 || GetItemCount(Item) < Quantity) return false;
	if (GoesToWallet(Item)) return SpendGold(Quantity);

	int32 Remaining = Quantity;
	// On vide en partant de la fin pour garder les premiers slots stables
	for (int32 i = Inventory.Num() - 1; i >= 0 && Remaining > 0; --i)
	{
		FInventoryItem& Slot = Inventory[i];
		if (Slot.IsEmpty() || Slot.ItemDefinition != Item) continue;

		const int32 ToRemove = FMath::Min(Slot.Quantity, Remaining);
		Slot.Quantity -= ToRemove;
		Remaining -= ToRemove;
		if (Slot.Quantity <= 0) Slot.Clear();
	}

	OnInventoryChanged.Broadcast();
	return true;
}

void UInventoryComponent::SwapItems(int32 IndexA, int32 IndexB)
{
	if (IndexA == IndexB || !Inventory.IsValidIndex(IndexA) || !Inventory.IsValidIndex(IndexB)) return;

	FInventoryItem& A = Inventory[IndexA];
	FInventoryItem& B = Inventory[IndexB];

	if (bMergeStacksOnSwap && !A.IsEmpty() && !B.IsEmpty() && A.ItemDefinition == B.ItemDefinition)
	{
		const int32 Move = FMath::Min(GetStackLimit(B.ItemDefinition) - B.Quantity, A.Quantity);
		if (Move > 0)
		{
			B.Quantity += Move;
			A.Quantity -= Move;
			if (A.Quantity <= 0) A.Clear();
			OnInventoryChanged.Broadcast();
			return;
		}
	}

	Swap(A, B);
	OnInventoryChanged.Broadcast();
}

void UInventoryComponent::ClearSlot(int32 SlotIndex)
{
	if (!Inventory.IsValidIndex(SlotIndex)) return;
	Inventory[SlotIndex].Clear();
	OnInventoryChanged.Broadcast();
}

void UInventoryComponent::RestoreSlots(const TArray<FInventoryItem>& Snapshot)
{
	Inventory = Snapshot;
	OnInventoryChanged.Broadcast();
}