#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StatTypes.h"
#include "EquipmentComponent.generated.h"

class UItemDefinitionBase;
class UProgressionComponent;

/**
 * Objets équipés, un par emplacement (remplace la logique de BP_EquipmentComponent).
 * Équiper un objet remplace l'ancien et transfère ses bonus de stats au UProgressionComponent du propriétaire.
 */
UCLASS(ClassGroup = (Stats), Blueprintable, BlueprintType, meta = (BlueprintSpawnableComponent))
class KENSHILIKE_API UEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Equipment")
	void EquipItem(UItemDefinitionBase* Item);

	UFUNCTION(BlueprintPure, Category = "Equipment")
	UItemDefinitionBase* GetEquipped(EEquipSlot EquipSlot) const;

protected:
	virtual void BeginPlay() override;

	// Indexé par EEquipSlot
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Equipment")
	TArray<TObjectPtr<UItemDefinitionBase>> Equipped;

private:
	UPROPERTY(Transient)
	TObjectPtr<UProgressionComponent> Progression;
};
