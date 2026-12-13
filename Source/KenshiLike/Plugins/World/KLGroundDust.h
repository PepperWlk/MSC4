#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KLGroundDust.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class AStormSpawner;

/**
 * Poussière de sable qui glisse au ras du sol, poussée par le vent, autour du joueur.
 * Les particules vivent dans le monde : seule la zone d'apparition suit le joueur
 * (décalée face au vent pour que la poussière lui passe dessus).
 * Pendant une tempête, la poussière devient plus dense et plus opaque.
 * Un seul acteur par niveau suffit.
 */
UCLASS()
class KENSHILIKE_API AKLGroundDust : public AActor
{
	GENERATED_BODY()

public:
	AKLGroundDust();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GroundDust")
	TObjectPtr<UNiagaraComponent> Dust;

	UPROPERTY(EditAnywhere, Category = "GroundDust")
	TSoftObjectPtr<UNiagaraSystem> DustSystem;

	/** Débit de particules par temps calme. */
	UPROPERTY(EditAnywhere, Category = "GroundDust", meta = (ClampMin = "0"))
	float BaseSpawnRate = 110.f;

	/** Débit supplémentaire en pleine tempête (multiplicateur ajouté). */
	UPROPERTY(EditAnywhere, Category = "GroundDust", meta = (ClampMin = "0"))
	float StormSpawnBoost = 2.5f;

	/** Couleur / opacité de la poussière par temps calme. */
	UPROPERTY(EditAnywhere, Category = "GroundDust")
	FLinearColor DustColor = FLinearColor(0.95f, 0.76f, 0.52f, 0.16f);

	/** Opacité supplémentaire en pleine tempête. */
	UPROPERTY(EditAnywhere, Category = "GroundDust", meta = (ClampMin = "0"))
	float StormAlphaBoost = 0.25f;

	/** Direction vers laquelle souffle le vent (même direction que la force de NS_KL_GroundDust). */
	UPROPERTY(EditAnywhere, Category = "GroundDust")
	FVector WindDirection = FVector(0.94f, 0.35f, 0.f);

	/** Décalage de la zone d'apparition, face au vent (uu). */
	UPROPERTY(EditAnywhere, Category = "GroundDust", meta = (ClampMin = "0"))
	float UpwindOffset = 900.f;

	/** Hauteur au-dessus des pieds du joueur. */
	UPROPERTY(EditAnywhere, Category = "GroundDust")
	float HeightOffset = 15.f;

protected:
	virtual void BeginPlay() override;

	TWeakObjectPtr<AStormSpawner> Storm;
	float LastRate = -1.f;
	float LastAlpha = -1.f;
};
