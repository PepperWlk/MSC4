#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StormSpawner.generated.h"

class AEnemyBase;
class ASandBurrow;
class UNiagaraSystem;
class UNiagaraComponent;
class AExponentialHeightFog;

/** Une espèce d'animal que la tempête peut amener. */
USTRUCT(BlueprintType)
struct FStormAnimalType
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Storm")
	TSubclassOf<AActor> AnimalClass;

	/** Poids relatif (plus il est grand, plus l'espèce est fréquente). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Storm", meta = (ClampMin = "0"))
	float Weight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Storm", meta = (ClampMin = "1"))
	int32 PackMin = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Storm", meta = (ClampMin = "1"))
	int32 PackMax = 1;
};

/**
 * Tempêtes de sable périodiques autour du joueur (parent de BP_StormSpawner).
 * Chaque tempête fait apparaître une vague d'animaux, une meute à la fois, chaque bête s'extirpant du sol (ASandBurrow).
 * Rien n'apparaît quand le joueur est en ville (la tempête reste, sans créatures), ni près d'une ville ou d'un camp.
 */
UCLASS()
class KENSHILIKE_API AStormSpawner : public AActor
{
	GENERATED_BODY()

public:
	AStormSpawner();

	// ------------------------------------------------------------------ Rythme
	UPROPERTY(EditAnywhere, Category = "Storm|Timing", meta = (ClampMin = "0"))
	float FirstStormDelay = 8.f;

	UPROPERTY(EditAnywhere, Category = "Storm|Timing", meta = (ClampMin = "0"))
	float StormIntervalMin = 45.f;

	UPROPERTY(EditAnywhere, Category = "Storm|Timing", meta = (ClampMin = "0"))
	float StormIntervalMax = 90.f;

	/** Délai entre l'arrivée de la poussière et le premier ennemi. */
	UPROPERTY(EditAnywhere, Category = "Storm|Timing", meta = (ClampMin = "0"))
	float StormWarningTime = 1.f;

	/** Durée sur laquelle la vague est répartie. */
	UPROPERTY(EditAnywhere, Category = "Storm|Timing", meta = (ClampMin = "0"))
	float StormSpawnDuration = 2.5f;

	// ------------------------------------------------------------------ Vague
	/** Nombre de meutes par tempête (chaque meute compte PackMin à PackMax bêtes). */
	UPROPERTY(EditAnywhere, Category = "Storm|Spawn", meta = (ClampMin = "0"))
	int32 EnemiesPerStormMin = 3;

	UPROPERTY(EditAnywhere, Category = "Storm|Spawn", meta = (ClampMin = "0"))
	int32 EnemiesPerStormMax = 5;

	UPROPERTY(EditAnywhere, Category = "Storm|Spawn", meta = (ClampMin = "0"))
	float SpawnRadiusMin = 900.f;

	UPROPERTY(EditAnywhere, Category = "Storm|Spawn", meta = (ClampMin = "0"))
	float SpawnRadiusMax = 1900.f;

	/** Bêtes de tempête vivantes en même temps, au plus. La faune du désert et les bandits ne comptent pas. */
	UPROPERTY(EditAnywhere, Category = "Storm|Spawn", meta = (ClampMin = "0"))
	int32 MaxAliveEnemies = 24;

	/** Une bête de tempête semée au-delà de cette distance disparaît à la tempête suivante. */
	UPROPERTY(EditAnywhere, Category = "Storm|Spawn", meta = (ClampMin = "0"))
	float ForgetDistance = 7000.f;

	/** Part des meutes qui sortent de terre dans le champ de vision du joueur (0 - 1). */
	UPROPERTY(EditAnywhere, Category = "Storm|Spawn", meta = (ClampMin = "0", ClampMax = "1"))
	float InViewChance = 0.65f;

	// ------------------------------------------------------------------ Animaux du désert
	/**
	 * Le désert n'amène que des animaux. Chaque groupe de la tempête tire une espèce de cette liste
	 * (selon son poids) et arrive en meute de PackMin à PackMax bêtes.
	 * Les humains (bandits) ne vivent que dans les camps (ABanditCamp).
	 */
	UPROPERTY(EditAnywhere, Category = "Storm|Animals")
	TArray<FStormAnimalType> AnimalTypes;

	/** Pas d'apparition à moins de cette distance du bord d'une ville (cm). */
	UPROPERTY(EditAnywhere, Category = "Storm|Animals", meta = (ClampMin = "0"))
	float TownSafetyMargin = 3000.f;

	// ------------------------------------------------------------------ Effets
	UPROPERTY(EditAnywhere, Category = "Storm|Effects")
	TObjectPtr<UNiagaraSystem> StormDustEffect;

	// ------------------------------------------------------------------ Ambiance de la tempête
	/** Brouillard du niveau. Trouvé automatiquement si vide. */
	UPROPERTY(EditAnywhere, Category = "Storm|Atmosphere")
	TObjectPtr<AExponentialHeightFog> Fog;

	/** Densité du brouillard au plus fort de la tempête, en multiple de la densité normale. */
	UPROPERTY(EditAnywhere, Category = "Storm|Atmosphere", meta = (ClampMin = "1"))
	float StormFogDensityMultiplier = 6.f;

	/** Extinction du brouillard volumétrique au plus fort de la tempête (multiple). */
	UPROPERTY(EditAnywhere, Category = "Storm|Atmosphere", meta = (ClampMin = "1"))
	float StormVolumetricMultiplier = 4.f;

	/** Teinte du brouillard au plus fort de la tempête (plus sombre, plus rouge). */
	UPROPERTY(EditAnywhere, Category = "Storm|Atmosphere")
	FLinearColor StormFogTint = FLinearColor(0.75f, 0.5f, 0.32f);

	/** Montée de la tempête avant la première bête. */
	UPROPERTY(EditAnywhere, Category = "Storm|Atmosphere", meta = (ClampMin = "0.1"))
	float StormFadeIn = 3.5f;

	/** Durée pendant laquelle la tempête reste au maximum après la dernière bête. */
	UPROPERTY(EditAnywhere, Category = "Storm|Atmosphere", meta = (ClampMin = "0"))
	float StormLinger = 8.f;

	UPROPERTY(EditAnywhere, Category = "Storm|Atmosphere", meta = (ClampMin = "0.1"))
	float StormFadeOut = 7.f;

	UPROPERTY(EditAnywhere, Category = "Storm|Atmosphere", meta = (ClampMin = "0"))
	float LightningIntervalMin = 1.8f;

	UPROPERTY(EditAnywhere, Category = "Storm|Atmosphere", meta = (ClampMin = "0"))
	float LightningIntervalMax = 4.5f;

	UPROPERTY(EditAnywhere, Category = "Storm|Atmosphere", meta = (ClampMin = "0"))
	float LightningRadiusMin = 1800.f;

	UPROPERTY(EditAnywhere, Category = "Storm|Atmosphere", meta = (ClampMin = "0"))
	float LightningRadiusMax = 5000.f;

	/** 0 = calme, 1 = tempête au maximum. */
	// ---------- Tempête rouge : plus rare, plus dense, plus dangereuse ----------

	/** Probabilité qu'une tempête soit une tempête rouge (0 - 1). */
	UPROPERTY(EditAnywhere, Category = "Storm|Red storm", meta = (ClampMin = "0", ClampMax = "1"))
	float RedStormChance = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Storm|Red storm")
	FLinearColor RedStormFogTint = FLinearColor(0.95f, 0.32f, 0.16f);

	/** Multiplicateur de densité du brouillard et du nombre d'ennemis. */
	UPROPERTY(EditAnywhere, Category = "Storm|Red storm", meta = (ClampMin = "1"))
	float RedStormDensityScale = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Storm|Red storm", meta = (ClampMin = "1"))
	float RedStormEnemyScale = 1.5f;

	UFUNCTION(BlueprintPure, Category = "Storm")
	float GetStormIntensity() const { return Intensity; }

	UFUNCTION(BlueprintPure, Category = "Storm")
	bool IsRedStorm() const { return bRedStorm; }

	/** Multiplicateur de densité du brouillard hors tempête (brume du matin, nuit claire). Voir AKLWeather. */
	UFUNCTION(BlueprintCallable, Category = "Storm")
	void SetAmbientFogScale(float Scale);

	/** Une bête vient de sortir de terre pour cette tempête. */
	void RegisterBeast(AEnemyBase* Beast);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void StartStorm();
	void SpawnTick();
	void ScheduleNext();
	void SpawnOneGroup();
	void SpawnGroup(TSubclassOf<AActor> EnemyClass, int32 Count, const FVector& Location);
	bool IsPlayerInTown() const;
	bool IsForbiddenSpawnPoint(const FVector& Location) const;
	/** Bêtes de tempête vivantes, plus celles encore sous terre. */
	int32 CountStormBeasts() const;
	void ForgetDistantBeasts();

	void SpawnLightning();
	void ApplyAtmosphere();

	TArray<TWeakObjectPtr<AEnemyBase>> Beasts;
	TArray<TWeakObjectPtr<ASandBurrow>> Burrows;

	int32 WaveSize = 0;
	int32 WaveRemaining = 0;
	FTimerHandle StormTimer;

	// Ambiance : Intensity va vers TargetIntensity à la vitesse de montée / descente
	float Intensity = 0.f;
	float TargetIntensity = 0.f;
	float CalmAt = -1.f;
	float NextLightning = 0.f;
	float BaseFogDensity = 0.f;
	float BaseSecondFogDensity = 0.f;
	float BaseVolumetricExtinction = 1.f;
	FLinearColor BaseFogAlbedo = FLinearColor::White;
	bool bHasBaseFog = false;
	bool bRedStorm = false;
	float AmbientFogScale = 1.f;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> LocalStorm;
};
