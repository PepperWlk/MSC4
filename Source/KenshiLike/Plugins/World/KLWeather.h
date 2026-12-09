#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KLWeather.generated.h"

class ADayNightCycle;
class AStormSpawner;

/**
 * Ambiance du désert selon l'heure et la tempête. Un seul par niveau.
 *  - Brume de chaleur l'après-midi (matériau post-process M_KL_AtmospherePP).
 *  - Brume du matin certains jours : le brouillard s'épaissit à l'aube.
 *  - Nuit claire : moins de brouillard, ciel étoilé (M_KL_Stars).
 *  - Sable qui fouette l'écran pendant les tempêtes, rouge pendant une tempête rouge.
 * Les valeurs sont écrites dans MPC_KL_Atmosphere : HeatHaze, Mist, Night, StormSand, StormRed.
 */
UCLASS()
class KENSHILIKE_API AKLWeather : public AActor
{
	GENERATED_BODY()

public:
	AKLWeather();

	virtual void Tick(float DeltaSeconds) override;

	/** Heure du pic de chaleur et largeur de la cloche (heures). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Heat")
	float HeatPeakHour = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Heat", meta = (ClampMin = "0.5"))
	float HeatWidthHours = 3.5f;

	/** Probabilité qu'un matin soit brumeux. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Mist", meta = (ClampMin = "0", ClampMax = "1"))
	float MorningMistChance = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Mist")
	float MistPeakHour = 6.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Mist", meta = (ClampMin = "0.25"))
	float MistWidthHours = 1.5f;

	/** Densité du brouillard au plus fort de la brume (multiplicateur). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Mist", meta = (ClampMin = "1"))
	float MistFogScale = 3.5f;

	/** Densité du brouillard en pleine nuit (multiplicateur, < 1 = nuit claire). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Night", meta = (ClampMin = "0.05", ClampMax = "1"))
	float NightFogScale = 0.45f;

	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetNightAmount() const { return Night; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Push();

	TWeakObjectPtr<ADayNightCycle> Cycle;
	TWeakObjectPtr<AStormSpawner> Storm;

	int32 MistDay = -1;
	bool bMistToday = false;
	float Night = 0.f;
	float StormRed = 0.f;
};
