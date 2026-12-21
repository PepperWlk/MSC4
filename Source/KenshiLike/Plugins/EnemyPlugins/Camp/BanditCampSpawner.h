#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BanditCampSpawner.generated.h"

class ABanditCamp;

/** Un emplacement de camp figé dans le niveau. */
USTRUCT(BlueprintType)
struct FBanditCampSite
{
	GENERATED_BODY()

	/** Centre du camp (posé sur le navmesh) et orientation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camps")
	FTransform Transform;

	/** Graine du décor (tentes, caisses, palissade) : même camp à chaque boucle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camps")
	int32 DecorSeed = 1;
};

/**
 * Place UN seul de ces acteurs dans le niveau (n'importe où).
 * Au lancement, il installe les camps de bandits :
 *  - si FixedSites est rempli : exactement à ces endroits (le monde est le même à chaque boucle) ;
 *  - sinon : CampCount camps calculés avec Seed (sur le navmesh, terrain plat, loin des villes,
 *    du PlayerStart et des autres camps). Les positions trouvées sont écrites dans le journal
 *    ([BanditCampSpawner] SITE ...) pour être recopiées dans FixedSites.
 * Graine à 0 : nouvelles positions à chaque partie (à éviter avec les boucles temporelles).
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

	/** Emplacements figés. S'il y en a, ils remplacent le calcul (CampCount et Seed sont ignorés). */
	UPROPERTY(EditAnywhere, Category = "Camps")
	TArray<FBanditCampSite> FixedSites;

	/** Graine du placement calculé (0 = au hasard à chaque partie). */
	UPROPERTY(EditAnywhere, Category = "Camps|Placement")
	int32 Seed = 4815;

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
	ABanditCamp* SpawnCamp(const FTransform& T, int32 DecorSeed);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ABanditCamp>> Camps;

	FVector PlayerStart = FVector::ZeroVector;
	bool bHasPlayerStart = false;
};
