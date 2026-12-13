#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BanditCampSpawner.generated.h"

class ABanditCamp;

/**
 * Place UN seul de ces acteurs dans le niveau (n'importe où).
 * Au lancement, il installe CampCount camps de bandits à des endroits aléatoires de la carte :
 *  - sur le navmesh et sur un terrain assez plat,
 *  - loin des villes, loin du point de départ du joueur,
 *  - assez éloignés les uns des autres.
 * Graine à 0 : nouvelles positions à chaque partie.
 */
UCLASS()
class KENSHILIKE_API ABanditCampSpawner : public AActor
{
	GENERATED_BODY()

public:
	ABanditCampSpawner();

	UPROPERTY(EditAnywhere, Category = "Camps")
	TSubclassOf<ABanditCamp> CampClass;

	UPROPERTY(EditAnywhere, Category = "Camps", meta = (ClampMin = "0"))
	int32 CampCount = 3;

	/** Distance minimale entre deux camps (cm). */
	UPROPERTY(EditAnywhere, Category = "Camps|Placement", meta = (ClampMin = "0"))
	float MinDistanceBetweenCamps = 25000.f;

	/** Distance minimale entre un camp et le bord d'une ville (cm). */
	UPROPERTY(EditAnywhere, Category = "Camps|Placement", meta = (ClampMin = "0"))
	float MinDistanceFromTowns = 12000.f;

	/** Distance minimale au point de départ du joueur (cm). */
	UPROPERTY(EditAnywhere, Category = "Camps|Placement", meta = (ClampMin = "0"))
	float MinDistanceFromPlayer = 12000.f;

	/** Marge laissée au bord de la carte (cm). */
	UPROPERTY(EditAnywhere, Category = "Camps|Placement", meta = (ClampMin = "0"))
	float EdgeMargin = 5000.f;

	/** Différence de hauteur max du terrain sur le rayon du camp (cm). */
	UPROPERTY(EditAnywhere, Category = "Camps|Placement", meta = (ClampMin = "0"))
	float MaxHeightVariation = 350.f;

	/** Rayon vérifié pour la planéité et le navmesh (cm). */
	UPROPERTY(EditAnywhere, Category = "Camps|Placement", meta = (ClampMin = "0"))
	float CampFootprint = 1400.f;

	UPROPERTY(EditAnywhere, Category = "Camps|Placement", meta = (ClampMin = "1"))
	int32 MaxTries = 600;

	/** Graine du placement (0 = au hasard à chaque partie). */
	UPROPERTY(EditAnywhere, Category = "Camps|Placement")
	int32 Seed = 0;

	/** Si vrai, les distances minimales sont réduites petit à petit quand la carte est trop petite. */
	UPROPERTY(EditAnywhere, Category = "Camps|Placement")
	bool bRelaxIfNeeded = true;

	const TArray<TObjectPtr<ABanditCamp>>& GetCamps() const { return Camps; }

protected:
	virtual void BeginPlay() override;

	FBox ComputeMapBounds() const;
	bool IsValidCampSite(const FVector2D& XY, float MinBetween, FVector& OutLocation) const;
	float DistanceToTown(const FVector2D& XY) const;
	bool TraceGround(const FVector2D& XY, float RefZ, float& OutZ) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ABanditCamp>> Camps;

	FVector PlayerStart = FVector::ZeroVector;
	bool bHasPlayerStart = false;
};
