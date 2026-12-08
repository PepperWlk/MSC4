#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemySpawner.generated.h"

class AEnemyBase;
class ADayNightCycle;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWaveStarted, int32, WaveNumber, int32, EnemyCount);

/**
 * Place UN seul de ces acteurs dans le niveau (n'importe où).
 *
 * Système de vagues lié au cycle jour / nuit :
 *  - au début de chaque journée, une vague est programmée à une heure aléatoire de la journée ;
 *  - la première vague est très simple (2 ennemis au corps à corps), puis chaque vague grossit un peu ;
 *  - les ennemis apparaissent hors du champ de vision du joueur.
 *
 * S'il n'y a pas de DayNightCycle dans le niveau, le spawner en crée un.
 */
UCLASS()
class KENSHILIKE_API AEnemySpawner : public AActor
{
	GENERATED_BODY()

public:
	AEnemySpawner();

	UPROPERTY(EditAnywhere, Category = "Spawn|Classes")
	TSubclassOf<AEnemyBase> MeleeEnemyClass;

	UPROPERTY(EditAnywhere, Category = "Spawn|Classes")
	TSubclassOf<AEnemyBase> RangedEnemyClass;

	// ---------- Vagues ----------

	/** Si vrai, le premier jour est calme : la première vague arrive le jour 2. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Waves")
	bool bFirstDayIsCalm = true;

	/** Nombre d'ennemis de la première vague. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Waves", meta = (ClampMin = "1"))
	int32 FirstWaveSize = 2;

	/** Ennemis ajoutés à chaque nouvelle vague. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Waves", meta = (ClampMin = "0"))
	int32 EnemiesAddedPerWave = 1;

	UPROPERTY(EditAnywhere, Category = "Spawn|Waves", meta = (ClampMin = "1"))
	int32 MaxWaveSize = 8;

	/** À partir de cette vague, des ennemis à distance peuvent apparaître. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Waves", meta = (ClampMin = "1"))
	int32 RangedUnlockWave = 3;

	/** Proportion d'ennemis à distance une fois débloqués (0 = que de la mêlée, 1 = que du tir). */
	UPROPERTY(EditAnywhere, Category = "Spawn|Waves", meta = (ClampMin = "0", ClampMax = "1"))
	float RangedRatio = 0.35f;

	/** La vague ne tombe pas dans les X premières heures de la journée. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Waves", meta = (ClampMin = "0"))
	float WaveMarginAfterSunrise = 1.f;

	/** ... ni dans les X dernières heures avant le coucher du soleil. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Waves", meta = (ClampMin = "0"))
	float WaveMarginBeforeSunset = 1.f;

	/** Affiche un message à l'écran au début de chaque vague. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Waves")
	bool bShowWaveMessage = true;

	UPROPERTY(BlueprintAssignable, Category = "Spawn|Waves")
	FOnWaveStarted OnWaveStarted;

	/** Lance la prochaine vague tout de suite (debug). */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Spawn|Waves")
	void ForceNextWave();

	UFUNCTION(BlueprintPure, Category = "Spawn|Waves")
	int32 GetWaveNumber() const { return WaveNumber; }

	/** Si aucun point invisible n'est trouvé, on réessaie après ce délai (secondes). */
	UPROPERTY(EditAnywhere, Category = "Spawn|Timing")
	float RetryDelay = 1.5f;

	/** Rayon d'étalement du groupe autour du point d'apparition. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Group")
	float GroupRadius = 300.f;

	/** Distance minimale / maximale par rapport au joueur. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Position")
	float MinSpawnDistance = 1500.f;

	UPROPERTY(EditAnywhere, Category = "Spawn|Position")
	float MaxSpawnDistance = 2500.f;

	/** Demi-angle du cône devant le joueur (degrés), selon sa direction de déplacement. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Position")
	float SpawnConeHalfAngle = 35.f;

	// ---------- Spawn invisible ----------

	/** Si vrai, les ennemis n'apparaissent jamais dans le champ de vision du joueur. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Visibility")
	bool bSpawnInvisible = true;

	/** Marge ajoutée au demi-FOV de la caméra (évite l'apparition juste au bord de l'écran). */
	UPROPERTY(EditAnywhere, Category = "Spawn|Visibility")
	float ViewMarginDegrees = 15.f;

	/**
	 * Si aucun point caché n'existe dans le cône devant le joueur
	 * (terrain dégagé), on cherche aussi tout autour de lui, par exemple dans son dos.
	 */
	UPROPERTY(EditAnywhere, Category = "Spawn|Visibility")
	bool bAllowSpawnAroundPlayer = true;

	/** Nombre d'essais pour trouver un point valide. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Visibility", meta = (ClampMin = "1"))
	int32 MaxPositionTries = 20;

	/** Nombre max d'ennemis vivants en même temps. */
	UPROPERTY(EditAnywhere, Category = "Spawn|Limits")
	int32 MaxAliveEnemies = 15;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnDayStarted(int32 DayNumber);

	/** Vérifie régulièrement si l'heure de la vague programmée est atteinte. */
	void CheckPendingWave();

	/** Fait apparaître la vague en attente. Renvoie faux si aucun point valide n'a été trouvé. */
	bool SpawnWave();

	int32 ComputeWaveSize(int32 Wave) const;

	bool FindSpawnCenter(FVector& OutCenter) const;
	bool TryFindPoint(const FVector& PlayerLoc, const FVector& Dir, float HalfAngle, FVector& OutPoint) const;

	/** Vrai si le point est hors du champ de vision du joueur OU caché derrière un obstacle. */
	bool IsLocationHiddenFromPlayer(const FVector& Location) const;

	UFUNCTION()
	void OnEnemyDestroyed(AActor* DestroyedActor);

	UPROPERTY()
	TObjectPtr<ADayNightCycle> DayNight;

	FTimerHandle CheckTimer;
	int32 AliveEnemies = 0;
	int32 WaveNumber = 0;

	/** Heure (0-24) de la vague programmée aujourd'hui, < 0 si aucune. */
	float PendingWaveHour = -1.f;
	int32 PendingWaveDay = -1;
	float NextRetryTime = 0.f;
};