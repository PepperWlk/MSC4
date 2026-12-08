#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownZone.generated.h"

class UBoxComponent;
class ANPCBase;

/** Un groupe d'habitants que la ville fait apparaître au lancement. */
USTRUCT(BlueprintType)
struct FTownResident
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town")
	TSubclassOf<ANPCBase> NPCClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town", meta = (ClampMin = "0"))
	int32 Count = 1;
};

/**
 * Délimite une ville. Les NPC n'existent QUE dans une ville :
 *  - ceux posés à la main doivent être dans la boîte (sinon ils sont supprimés au lancement),
 *  - ceux listés dans Residents apparaissent à un endroit aléatoire de la ville,
 *  - les habitants ne sortent jamais de la boîte quand ils se baladent.
 * Il faut un NavMeshBoundsVolume qui couvre la ville pour qu'ils puissent marcher.
 */
UCLASS()
class KENSHILIKE_API ATownZone : public AActor
{
	GENERATED_BODY()

public:
	ATownZone();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town")
	FText TownName = NSLOCTEXT("Town", "DefaultName", "Ville");

	/** Habitants à faire apparaître au lancement (en plus de ceux posés dans le niveau). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town")
	TArray<FTownResident> Residents;

	/** Lieux où les habitants aiment aller (puits, place, marché...). Des TargetPoint suffisent. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Town")
	TArray<TObjectPtr<AActor>> PointsOfInterest;

	/** Chance (0-1) qu'un habitant choisisse un lieu d'intérêt plutôt qu'un point au hasard. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town", meta = (ClampMin = "0", ClampMax = "1"))
	float PointOfInterestChance = 0.4f;

	UFUNCTION(BlueprintPure, Category = "Town")
	bool IsInside(const FVector& Location) const;

	/** Point navigable au hasard dans la ville (ou près d'un lieu d'intérêt). */
	UFUNCTION(BlueprintCallable, Category = "Town")
	bool GetRandomWanderPoint(FVector& OutLocation, bool bAllowPointsOfInterest = true) const;

	/** La ville qui contient ce point, ou nullptr. */
	static ATownZone* FindTownAt(const UWorld* World, const FVector& Location);

	UBoxComponent* GetBounds() const { return Bounds; }

protected:
	virtual void BeginPlay() override;

	void SpawnResidents();
	bool ProjectToGround(const FVector& Point, FVector& OutLocation) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Town")
	TObjectPtr<UBoxComponent> Bounds;
};
