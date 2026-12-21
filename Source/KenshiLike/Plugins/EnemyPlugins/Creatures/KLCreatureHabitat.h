#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KLCreatureHabitat.generated.h"

class AKLCreature;
class UBillboardComponent;

/**
 * Territoire d'une espèce : à poser dans le désert (hors des villes).
 * Fait apparaître ses créatures autour de lui au lancement, leur donne ce territoire,
 * et remplace les mortes après un délai, quand le joueur est loin.
 */
UCLASS()
class KENSHILIKE_API AKLCreatureHabitat : public AActor
{
	GENERATED_BODY()

public:
	AKLCreatureHabitat();

	UPROPERTY(EditAnywhere, Category = "Habitat")
	TSubclassOf<AKLCreature> CreatureClass;

	UPROPERTY(EditAnywhere, Category = "Habitat", meta = (ClampMin = "0"))
	int32 Count = 3;

	/** Les créatures apparaissent dans ce rayon et y errent. */
	UPROPERTY(EditAnywhere, Category = "Habitat", meta = (ClampMin = "200"))
	float Radius = 2500.f;

	/** Délai avant qu'une créature morte soit remplacée (secondes, 0 = jamais). */
	UPROPERTY(EditAnywhere, Category = "Habitat", meta = (ClampMin = "0"))
	float RespawnDelay = 300.f;

	/** Pas de réapparition si le joueur est plus près que ça. */
	UPROPERTY(EditAnywhere, Category = "Habitat")
	float MinPlayerDistanceForRespawn = 5000.f;

protected:
	virtual void BeginPlay() override;

	/** Faux si aucun point valide (ou si le sol de la zone n'est pas encore chargé). */
	bool SpawnOne();
	void CheckRespawn();

	UFUNCTION()
	void OnCreatureDestroyed(AActor* Destroyed);

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UBillboardComponent> Sprite;
#endif

	int32 Alive = 0;
	TArray<float> PendingRespawns;
	FTimerHandle RespawnTimer;
};
