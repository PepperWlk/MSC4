#include "LootableItem.h"
#include "InventoryComponent.h"
#include "../UI/LootInventoryWidget.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

void ALootableItem::BeginPlay()
{
	Super::BeginPlay();

	CachedInventory = FindComponentByClass<UInventoryComponent>();
	if (!CachedInventory) return;

	CachedInventory->InitializeInventory();
	GenerateLoot();
}

void ALootableItem::GenerateLoot()
{
	for (const FLootEntry& Entry : LootTable)
	{
		if (!Entry.ItemDefinition || FMath::FRandRange(0.f, 100.f) > Entry.Chance) continue;

		bool bSuccess = false;
		int32 Remaining = 0;
		CachedInventory->AddItem(Entry.ItemDefinition, FMath::RandRange(Entry.MinQuantity, Entry.MaxQuantity), bSuccess, Remaining);
	}
}

void ALootableItem::Interact(APawn* Player)
{
	APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	UInventoryComponent* PlayerInventory = Player ? Player->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!PC || !PlayerInventory || !CachedInventory || !LootWidgetClass) return;

	if (ULootInventoryWidget* Widget = CreateWidget<ULootInventoryWidget>(PC, LootWidgetClass))
	{
		Widget->Open(PlayerInventory, CachedInventory);
	}
}
