#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DayNightCycle.generated.h"

class ADirectionalLight;
class ASkyLight;
class AExponentialHeightFog;
class APostProcessVolume;
class UDirectionalLightComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDayPhaseChanged, int32, DayNumber);

/**
 * Cycle jour / nuit.
 * Fait tourner le soleil (DirectionalLight du niveau) et baisse la lumière la nuit.
 * La nuit, une lune (lumière directionnelle bleutée de l'acteur) prend le relais.
 * Le temps est exprimé en heures (0 - 24). Le jour 1 commence au lancement de la partie.
 *
 * Un seul acteur par niveau. S'il n'y en a pas, l'EnemySpawner en crée un automatiquement.
 */
UCLASS()
class KENSHILIKE_API ADayNightCycle : public AActor
{
	GENERATED_BODY()

public:
	ADayNightCycle();

	/** Renvoie le cycle du niveau (ou nullptr). */
	static ADayNightCycle* Get(const UObject* WorldContext);

	// ---------- Réglages ----------

	/** Durée réelle d'une journée complète de 24 h, en minutes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight", meta = (ClampMin = "0.5"))
	float DayLengthMinutes = 12.f;

	/** Heure au lancement de la partie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight", meta = (ClampMin = "0", ClampMax = "24"))
	float StartHour = 8.f;

	/** Heure du lever du soleil (début de la journée). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight", meta = (ClampMin = "0", ClampMax = "24"))
	float SunriseHour = 6.f;

	/** Heure du coucher du soleil (début de la nuit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight", meta = (ClampMin = "0", ClampMax = "24"))
	float SunsetHour = 20.f;

	/** Orientation (yaw) de la course du soleil. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight")
	float SunYaw = -30.f;

	/** Soleil du niveau. Trouvé automatiquement si vide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Lights")
	TObjectPtr<ADirectionalLight> SunLight;

	/** SkyLight du niveau. Trouvé automatiquement si vide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Lights")
	TObjectPtr<ASkyLight> SkyLight;

	/** Intensité du soleil à midi. <= 0 : on garde celle du niveau. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Lights")
	float SunMaxIntensity = 0.f;

	/** Multiplicateur de la SkyLight en pleine nuit (1 = aussi clair que le jour). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Lights", meta = (ClampMin = "0", ClampMax = "1"))
	float NightSkyLightScale = 0.2f;

	/** Brouillard du niveau. Trouvé automatiquement si vide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Lights")
	TObjectPtr<AExponentialHeightFog> Fog;

	/** Multiplicateur de l'éclairage du brouillard en pleine nuit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Lights", meta = (ClampMin = "0", ClampMax = "1"))
	float NightFogScale = 0.15f;

	/** PostProcessVolume (illimité) du niveau. Trouvé automatiquement si vide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Lights")
	TObjectPtr<APostProcessVolume> PostProcess;

	/**
	 * Compensation d'exposition la nuit (en EV, négatif = plus sombre).
	 * Sans ça, l'auto-exposition de la caméra "rallume" la nuit.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Lights")
	float NightExposureBias = -1.8f;

	// ---------- Lune ----------

	/** Lumière de la lune : se lève au coucher du soleil et se couche à son lever. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DayNight|Moon")
	TObjectPtr<UDirectionalLightComponent> MoonLight;

	/** Intensité de la lune au plus haut (lux). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Moon", meta = (ClampMin = "0"))
	float MoonIntensity = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Moon")
	FLinearColor MoonColor = FLinearColor(0.56f, 0.68f, 1.f);

	/** Direction vers la lune (unitaire). */
	UFUNCTION(BlueprintPure, Category = "DayNight|Moon")
	FVector GetMoonDirection() const { return MoonDir; }

	// ---------- Événements ----------

	/** Appelé au lever du soleil (et au lancement si la partie commence de jour). */
	UPROPERTY(BlueprintAssignable, Category = "DayNight")
	FOnDayPhaseChanged OnDayStarted;

	UPROPERTY(BlueprintAssignable, Category = "DayNight")
	FOnDayPhaseChanged OnNightStarted;

	// ---------- Lecture ----------

	UFUNCTION(BlueprintPure, Category = "DayNight")
	float GetTimeOfDay() const { return TimeOfDay; }

	UFUNCTION(BlueprintPure, Category = "DayNight")
	int32 GetDayNumber() const { return DayNumber; }

	UFUNCTION(BlueprintPure, Category = "DayNight")
	bool IsDaytime() const { return IsDayHour(TimeOfDay); }

	/** Nombre de secondes réelles pour une heure de jeu. */
	UFUNCTION(BlueprintPure, Category = "DayNight")
	float GetSecondsPerHour() const { return DayLengthMinutes * 60.f / 24.f; }

	/** Change l'heure immédiatement (debug, sommeil...). */
	UFUNCTION(BlueprintCallable, Category = "DayNight")
	void SetTimeOfDay(float NewHour);

	/** Ajoute des heures (ex : dormir 8 h). Gère le passage au jour suivant. */
	UFUNCTION(BlueprintCallable, Category = "DayNight")
	void AdvanceHours(float Hours);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	bool IsDayHour(float Hour) const;
	void UpdateLighting();

	UPROPERTY(VisibleInstanceOnly, Category = "DayNight|State")
	float TimeOfDay = 8.f;

	UPROPERTY(VisibleInstanceOnly, Category = "DayNight|State")
	int32 DayNumber = 1;

	bool bWasDay = true;
	float BaseSunIntensity = 10.f;
	float BaseSkyIntensity = 1.f;
	FLinearColor BaseFogColor = FLinearColor::White;
	FLinearColor BaseFogDirectionalColor = FLinearColor::White;
	float BaseExposureBias = 0.f;
	FVector MoonDir = FVector::UpVector;
};
