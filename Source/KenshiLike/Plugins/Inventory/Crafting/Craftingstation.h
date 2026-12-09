#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "../../Core/Interactable.h"
#include "CraftingStation.generated.h"

class UDataTable;
class UCraftingWidget;

UCLASS()
class KENSHILIKE_API ACraftingStation : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	virtual void Interact(APawn* Player) override { InteractBehavior(Player); }

	UFUNCTION(BlueprintCallable, Category = "Crafting")
	void InteractBehavior(APawn* Interactor);

protected:
	UPROPERTY(EditAnywhere, Category = "Crafting")
	TObjectPtr<UDataTable> RecipeTable; // row type = FCraftingRecipe

	UPROPERTY(EditAnywhere, Category = "Crafting")
	FGameplayTag StationTag;

	UPROPERTY(EditAnywhere, Category = "Crafting")
	TSubclassOf<UCraftingWidget> WidgetClass;

private:
	UPROPERTY() TObjectPtr<UCraftingWidget> ActiveWidget;
};