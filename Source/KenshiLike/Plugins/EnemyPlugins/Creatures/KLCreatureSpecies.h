#pragma once

#include "CoreMinimal.h"
#include "KLCreature.h"
#include "KLCreatureSpecies.generated.h"

class UAnimSequence;

// =====================================================================================
//  Brouteur : grand herbivore paisible qui vit en troupeau
// =====================================================================================

UENUM()
enum class EKLGrazerState : uint8 { Idle, Wander, Graze, Flee };

/**
 * Erre et broute autour de son territoire. Fuit le joueur s'il approche trop (de plus loin
 * s'il court), fuit les Faucheurs, et prévient le reste du troupeau quand il prend peur.
 */
UCLASS()
class KENSHILIKE_API AKLGrazer : public AKLCreature
{
	GENERATED_BODY()

public:
	AKLGrazer();

	virtual void TickBrain(AKLCreatureAIController* AI, float DeltaSeconds) override;

	/** Un membre du troupeau a vu un danger. */
	void OnHerdAlarm(AActor* Threat);

	UPROPERTY(EditAnywhere, Category = "Grazer") float WanderSpeed = 90.f;
	UPROPERTY(EditAnywhere, Category = "Grazer") float FleeSpeed = 520.f;
	/** Distance à laquelle le joueur fait fuir le troupeau (marche / course). */
	UPROPERTY(EditAnywhere, Category = "Grazer") float PlayerFearRadius = 1000.f;
	UPROPERTY(EditAnywhere, Category = "Grazer") float PlayerFearRadiusRunning = 1800.f;
	UPROPERTY(EditAnywhere, Category = "Grazer") float PredatorFearRadius = 2400.f;
	UPROPERTY(EditAnywhere, Category = "Grazer") float HerdAlarmRadius = 3000.f;

protected:
	virtual void BeginPlay() override;

	AActor* FindThreat() const;
	void StartFlee(AKLCreatureAIController* AI, AActor* Threat, bool bWarnHerd);
	void StartIdle(float MinTime, float MaxTime);

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimGraze;

	EKLGrazerState State = EKLGrazerState::Idle;
	float StateUntil = 0.f;
	float NextFleeRepath = 0.f;
	TWeakObjectPtr<AActor> FleeFrom;
	bool bPendingAlarm = false;
};

// =====================================================================================
//  Faucheur : prédateur solitaire
// =====================================================================================

UENUM()
enum class EKLReaperState : uint8 { Idle, Patrol, Hunt, Return, Feed };

/**
 * Patrouille son territoire, traque le joueur ou les Brouteurs qu'il aperçoit, approche
 * lentement puis charge et frappe de ses faux. N'entre jamais en ville. Après une proie,
 * il reste un moment à se nourrir sur la carcasse.
 */
UCLASS()
class KENSHILIKE_API AKLReaper : public AKLCreature
{
	GENERATED_BODY()

public:
	AKLReaper();

	virtual void TickBrain(AKLCreatureAIController* AI, float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Reaper") float PatrolSpeed = 90.f;
	UPROPERTY(EditAnywhere, Category = "Reaper") float StalkSpeed = 130.f;
	UPROPERTY(EditAnywhere, Category = "Reaper") float ChargeSpeed = 360.f;
	UPROPERTY(EditAnywhere, Category = "Reaper") float SightRadius = 2200.f;
	UPROPERTY(EditAnywhere, Category = "Reaper") float ChargeDistance = 1100.f;
	UPROPERTY(EditAnywhere, Category = "Reaper") float LoseRadius = 4500.f;

protected:
	AActor* FindPrey() const;
	bool CanSee(const AActor* Target) const;
	void StartIdle(float MinTime, float MaxTime);

	EKLReaperState State = EKLReaperState::Idle;
	float StateUntil = 0.f;
	float NextPreySearch = 0.f;
	float NextFeedBite = 0.f;
	TWeakObjectPtr<AActor> Prey;
	TWeakObjectPtr<AActor> Carcass;
};

// =====================================================================================
//  Ver des sables : chasseur souterrain
// =====================================================================================

UENUM()
enum class EKLWormState : uint8 { Dormant, Hunting, Emerging, Surfaced, Burrowing, Cooldown };

/**
 * Invisible sous le sable. Sent les vibrations : il détecte le joueur qui marche dans son
 * territoire (de bien plus près si le joueur reste immobile), file sous la surface en
 * soulevant le sable, jaillit devant lui et frappe. Il replonge après quelques secondes.
 * Invulnérable sous terre.
 */
UCLASS()
class KENSHILIKE_API AKLSandWorm : public AKLCreature
{
	GENERATED_BODY()

public:
	AKLSandWorm();

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	                         AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(EditAnywhere, Category = "Worm") float DetectRadius = 3500.f;
	/** Rayon de détection si le joueur ne bouge pas. */
	UPROPERTY(EditAnywhere, Category = "Worm") float StillDetectRadius = 1000.f;
	UPROPERTY(EditAnywhere, Category = "Worm") float TunnelSpeed = 750.f;
	UPROPERTY(EditAnywhere, Category = "Worm") float EmergeDistance = 330.f;
	UPROPERTY(EditAnywhere, Category = "Worm") float SurfaceDuration = 9.f;
	UPROPERTY(EditAnywhere, Category = "Worm") float CooldownDuration = 6.f;

protected:
	virtual void BeginPlay() override;
	virtual void Die(AController* Killer) override;

	void SetUnderground(bool bUnder);
	bool TraceGround(const FVector& XY, FVector& OutGround) const;
	void MoveUnderground(const FVector& Dest, float Speed, float DeltaSeconds);
	AActor* DetectPlayer() const;
	void Emerge(AActor* Target);
	void Burrow();

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimEmerge;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimBurrow;

	EKLWormState State = EKLWormState::Dormant;
	float StateUntil = 0.f;
	float NextTrailPuff = 0.f;
	float NextRumble = 0.f;
	bool bUnderground = true;
	TWeakObjectPtr<AActor> Target;
};
