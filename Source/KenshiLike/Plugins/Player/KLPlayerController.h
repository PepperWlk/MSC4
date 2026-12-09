#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "KLPlayerController.generated.h"

class UInputMappingContext;

/** Contrôleur du joueur (parent de BP_ThirdPersonPlayerController) : active les contextes d'entrée. */
UCLASS()
class KENSHILIKE_API AKLPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;

	/** Contextes ajoutés au joueur local (IMC_Default, IMC_MouseLook). */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<TObjectPtr<UInputMappingContext>> MappingContexts;
};
