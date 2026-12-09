#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../Core/Interactable.h"
#include "LootableItem.generated.h"

class UInventoryComponent;
class UItemDefinitionBase;
class ULootInventoryWidget;

// Remplace le struct BP ST_LootEntry
USTRUCT(BlueprintType)
struct FLootEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	TObjectPtr<UItemDefinitionBase> ItemDefinition;

	/** Chance d'apparition, en % (0-100). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot", meta = (ClampMin = "0", ClampMax = "100"))
	float Chance = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot", meta = (ClampMin = "0"))
	int32 MinQuantity = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot", meta = (ClampMin = "0"))
	int32 MaxQuantity = 1;
};

/**
 * Conteneur dont le contenu est tiré au hasard au lancement (parent de BP_LootableItem).
 * L'inventaire est le UInventoryComponent ajouté par le Blueprint. Interagir ouvre la fenêtre de butin.
 */
UCLASS()
class KENSHILIKE_API ALootableItem : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	virtual void Interact(APawn* Player) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	TArray<FLootEntry> LootTable;

	UPROPERTY(EditAnywhere, Category = "Loot")
	TSubclassOf<ULootInventoryWidget> LootWidgetClass;

protected:
	virtual void BeginPlay() override;

private:
	void GenerateLoot();

	UPROPERTY(Transient)
	TObjectPtr<UInventoryComponent> CachedInventory;
};
