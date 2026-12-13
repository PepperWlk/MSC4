#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "EnemyAIController.generated.h"

class AEnemyBase;
class ABanditCamp;
class AKLCampfire;

/** Ce que fait un bandit quand son camp est au calme. */
enum class ECampLife : uint8
{
	Idle,       // attend sur place
	Wandering,  // marche vers un point du camp
	ToSpot,     // va à un poste (garde, caisses, tente, véhicule)
	AtSpot,     // s'occupe à son poste
	ToFire,     // va s'asseoir au feu (nuit)
	AtFire,     // assis au feu
	Returning   // rentre au camp après une poursuite
};

UCLASS()
class KENSHILIKE_API AEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	AEnemyAIController();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

	void TickCombat(AEnemyBase* Enemy, AActor* Player);
	void TickMelee(AEnemyBase* Enemy, AActor* Player, float Dist);
	void TickRanged(AEnemyBase* Enemy, AActor* Player, float Dist);
	bool HasLineOfSight(AActor* Target) const;

	// ---------- Vie au camp (bandits) ----------
	void TickCampLife(AEnemyBase* Enemy, ABanditCamp* Camp, float Now);
	void StartCampIdle(float Now, float MinTime, float MaxTime);
	/** Demande un déplacement ; faux si aucun chemin. bMoveDone passe à vrai à l'arrivée. */
	bool StartMove(const FVector& Dest, float Acceptance);
	void LeaveCampActivity(AEnemyBase* Enemy, ABanditCamp* Camp);
	void SetCalmSpeed(AEnemyBase* Enemy, bool bCalm);

	/** Vitesse de marche des bandits au calme. */
	UPROPERTY(EditAnywhere, Category = "Enemy|Camp")
	float CampWalkSpeed = 170.f;

	// Léger décalage aléatoire pour que le groupe ne se superpose pas
	float StrafeSign = 1.f;

	ECampLife CampState = ECampLife::Idle;
	float StateUntil = 0.f;
	FRotator SpotFacing = FRotator::ZeroRotator;
	bool bMoveDone = false;
	bool bWasInCombat = false;
	bool bCalmSpeed = false;
	float NextFireSearch = 0.f;
	TWeakObjectPtr<AKLCampfire> Fire;
};
