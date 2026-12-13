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
	ALootableItem();

	virtual void Interact(APawn* Player) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Ouvre / referme le couvercle (composant nommé « Lid »). Sans couvercle, ne fait rien. */
	UFUNCTION(BlueprintCallable, Category = "Loot|Lid")
	void OpenLid();

	UFUNCTION(BlueprintCallable, Category = "Loot|Lid")
	void CloseLid();

	/** Angle d'ouverture du couvercle, en degrés, autour de l'axe des charnières. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Lid", meta = (ClampMin = "0", ClampMax = "180"))
	float LidOpenAngle = 100.f;

	/** Durée de l'ouverture (s). Plus long = couvercle plus lourd. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Lid", meta = (ClampMin = "0.05"))
	float LidOpenTime = 0.55f;

	/** Durée de la fermeture (s), avant le petit rebond d'impact. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Lid", meta = (ClampMin = "0.05"))
	float LidCloseTime = 0.35f;

	/** Dépassement en fin d'ouverture (0 = aucun) : le couvercle va un peu trop loin puis revient. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Lid", meta = (ClampMin = "0", ClampMax = "1"))
	float LidOvershoot = 0.6f;

	/** Amplitude du rebond quand le couvercle retombe (degrés). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Lid", meta = (ClampMin = "0"))
	float LidCloseBounce = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	TArray<FLootEntry> LootTable;

	UPROPERTY(EditAnywhere, Category = "Loot")
	TSubclassOf<ULootInventoryWidget> LootWidgetClass;

protected:
	virtual void BeginPlay() override;

private:
	void GenerateLoot();
	void ApplyLidAngle(float Angle);

	TWeakObjectPtr<USceneComponent> Lid;
	FQuat LidClosedRotation = FQuat::Identity;
	float LidAngle = 0.f;      // angle courant
	float LidFromAngle = 0.f;  // angle au début du mouvement
	float LidTime = 0.f;
	bool bLidOpening = false;
	bool bLidMoving = false;

	UPROPERTY(Transient)
	TObjectPtr<UInventoryComponent> CachedInventory;
};
