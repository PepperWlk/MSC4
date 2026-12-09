#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Interactable.generated.h"

class APawn;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Objet avec lequel le joueur peut interagir (remplace BPI_Interactable).
 * Le joueur lance un trace devant lui et appelle Interact sur l'acteur touché.
 */
class KENSHILIKE_API IInteractable
{
	GENERATED_BODY()

public:
	virtual void Interact(APawn* Player) = 0;
};
