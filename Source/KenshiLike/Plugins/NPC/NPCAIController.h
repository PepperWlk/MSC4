#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "NPCAIController.generated.h"

class ANPCBase;

/**
 * IA des habitants (sans Behavior Tree) :
 *  - Habitant : pause, puis marche vers un point au hasard de sa ville (ou un lieu d'intérêt), puis pause...
 *  - Marchand : reste à son poste et y retourne si on l'a poussé.
 *  - Pendant un dialogue : ne bouge plus.
 */
UCLASS()
class KENSHILIKE_API ANPCAIController : public AAIController
{
	GENERATED_BODY()

public:
	ANPCAIController();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

	void TickVillager(ANPCBase* NPC, float Now);
	void TickMerchant(ANPCBase* NPC, float Now);
	void StartIdle(ANPCBase* NPC, float Now);

	bool bMoving = false;
	bool bWasInDialogue = false;
	float IdleUntil = 0.f;
	int32 FailedMoves = 0;
};
