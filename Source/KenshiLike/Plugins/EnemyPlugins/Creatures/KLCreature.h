#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "../Base/EnemyBase.h"
#include "KLCreature.generated.h"

class UAnimSequence;
class UKLCreatureAnimInstance;
class AKLCreatureAIController;

/**
 * Créature sauvage modélisée (Brouteur, Faucheur, Ver des sables).
 * Mesh squelettique + animations jouées en C++ (UKLCreatureAnimInstance), sans Blueprint.
 * Chaque espèce écrit son comportement dans TickBrain(), appelé par AKLCreatureAIController.
 */
UCLASS(Abstract)
class KENSHILIKE_API AKLCreature : public AEnemyBase
{
	GENERATED_BODY()

public:
	AKLCreature();

	/** Comportement de l'espèce, appelé ~10 fois par seconde par le contrôleur. */
	virtual void TickBrain(AKLCreatureAIController* AI, float DeltaSeconds) {}

	virtual void PerformAttack(AActor* Target) override;
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	                         AController* EventInstigator, AActor* DamageCauser) override;

	/** Territoire : la créature erre autour de ce point. */
	void SetHome(const FVector& Location, float Radius) { Home = Location; HomeRadius = Radius; bHomeSet = true; }
	const FVector& GetHome() const { return Home; }

	bool IsAttacking() const;

	/** Vrai si la cible est encore en vie (joueur ou ennemi). */
	static bool IsTargetAlive(const AActor* Target);

	/** Vrai si ce point est dans une ville (les créatures n'y entrent pas). */
	bool IsInTown(const FVector& Location) const;

protected:
	virtual void BeginPlay() override;
	virtual void Die(AController* Killer) override;

	UKLCreatureAnimInstance* GetCreatureAnim() const;
	float PlayAction(UAnimSequence* Seq, float Rate = 1.f, bool bLoop = false, bool bHold = false,
	                 float BlendIn = 0.2f, float BlendOut = 0.25f);
	void StopAction(float BlendOut = 0.3f);

	void SetMoveSpeed(float Speed);
	/** Tourne l'acteur vers un point (lacet seulement). */
	void FaceTowards(const FVector& Target, float DeltaSeconds, float DegreesPerSecond);
	/** Point navigable au hasard autour de Center, hors des villes. */
	bool FindNavPoint(const FVector& Center, float Radius, FVector& OutPoint) const;
	AActor* GetRecentAttacker(float WithinSeconds) const;

	void ResolveAttackHit();

	// ---------- Animations ----------
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Animation") TObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Animation") TObjectPtr<UAnimSequence> AnimWalk;
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Animation") TObjectPtr<UAnimSequence> AnimRun;
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Animation") TObjectPtr<UAnimSequence> AnimAttack;
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Animation") TObjectPtr<UAnimSequence> AnimDeath;

	/** Vitesse (cm/s) à laquelle la marche / la course avancent sans glisser. */
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Animation") float WalkAnimSpeed = 100.f;
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Animation") float RunAnimSpeed = 300.f;
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Animation") float MaxAnimRate = 3.f;

	// ---------- Attaque ----------
	/** Moment du coup dans l'animation d'attaque (0-1). */
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Attack") float AttackHitTime = 0.45f;
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Attack") float AttackAnimRate = 1.f;
	/** Le coup frappe un disque de ce rayon, à cette distance devant la créature. */
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Attack") float StrikeDistance = 150.f;
	UPROPERTY(EditDefaultsOnly, Category = "Creature|Attack") float StrikeRadius = 140.f;

	/** Durée pendant laquelle le cadavre reste au sol. */
	UPROPERTY(EditDefaultsOnly, Category = "Creature") float CorpseLifeSpan = 45.f;

	UPROPERTY(EditAnywhere, Category = "Creature") float HomeRadius = 3000.f;
	FVector Home = FVector::ZeroVector;
	bool bHomeSet = false;

	TWeakObjectPtr<AActor> LastAttacker;
	float LastDamageTime = -1000.f;

	FTimerHandle AttackHitTimer;
	TWeakObjectPtr<AActor> PendingAttackTarget;
	float AttackBusyUntil = -1.f;
};

/** Contrôleur commun : il ne fait que déléguer à TickBrain() de la créature. */
UCLASS()
class KENSHILIKE_API AKLCreatureAIController : public AAIController
{
	GENERATED_BODY()

public:
	AKLCreatureAIController();

	virtual void Tick(float DeltaSeconds) override;

	/** Demande un déplacement. Faux si aucun chemin. */
	bool MoveToPoint(const FVector& Dest, float Acceptance = 80.f);
	bool IsMoving() const;
};
