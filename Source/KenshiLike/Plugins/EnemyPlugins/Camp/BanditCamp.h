#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BanditCamp.generated.h"

class AEnemyBase;
class AKLCampfire;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;

/** Un type de bandit vivant au camp. */
USTRUCT(BlueprintType)
struct FBanditCampMember
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camp")
	TSubclassOf<AEnemyBase> EnemyClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camp", meta = (ClampMin = "0"))
	int32 Count = 1;
};

/** Ce qu'un bandit fait à un poste du camp. */
UENUM(BlueprintType)
enum class EBanditActivity : uint8
{
	Guard     UMETA(DisplayName = "Monter la garde"),
	Rummage   UMETA(DisplayName = "Fouiller les caisses"),
	Rest      UMETA(DisplayName = "Se reposer près de sa tente"),
	Tinker    UMETA(DisplayName = "Bricoler le véhicule")
};

/** Un poste d'activité du camp. */
USTRUCT()
struct FBanditCampSpot
{
	GENERATED_BODY()

	FVector Location = FVector::ZeroVector;
	FRotator Facing = FRotator::ZeroRotator;
	EBanditActivity Activity = EBanditActivity::Guard;
	TWeakObjectPtr<AActor> Occupant;
};

/**
 * Camp de bandits : décor (tentes, barricades, caisses, véhicule, feu de camp) et ses habitants.
 *  - Au calme, les bandits se baladent dans le camp et s'occupent : garde, fouille, repos, bricolage,
 *    et la nuit ils s'assoient autour du feu.
 *  - Si le joueur entre dans AlertRadius (ou frappe un bandit), tout le camp l'attaque.
 *  - Si le joueur s'éloigne au-delà de LeashRadius (ou se réfugie en ville), les bandits abandonnent,
 *    rentrent au camp, se soignent et reprennent leur routine.
 *  - Les bandits tués reviennent après RespawnDelay, quand le joueur est loin.
 * Les camps sont posés au hasard par ABanditCampSpawner, mais on peut aussi en placer à la main.
 */
UCLASS()
class KENSHILIKE_API ABanditCamp : public AActor
{
	GENERATED_BODY()

public:
	ABanditCamp();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camp")
	FText CampName = NSLOCTEXT("Camp", "DefaultName", "Camp de bandits");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camp")
	TArray<FBanditCampMember> Members;

	/** Rayon du camp : les bandits y vivent et s'y baladent (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camp", meta = (ClampMin = "300"))
	float CampRadius = 1300.f;

	/** Le joueur qui s'approche à moins de cette distance du centre déclenche l'attaque (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camp", meta = (ClampMin = "300"))
	float AlertRadius = 2000.f;

	/** Au-delà de cette distance du centre, les bandits arrêtent la poursuite et rentrent (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camp", meta = (ClampMin = "500"))
	float LeashRadius = 4500.f;

	/** Délai avant qu'un bandit tué soit remplacé (secondes, 0 = jamais). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camp", meta = (ClampMin = "0"))
	float RespawnDelay = 300.f;

	/** Construit le décor du camp au lancement (tentes, barricades, caisses, feu...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camp|Decor")
	bool bBuildDecor = true;

	/** Graine du décor (0 = au hasard). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camp|Decor")
	int32 DecorSeed = 0;

	// ---------- Décor (formes du pack PostApo, modifiables) ----------
	UPROPERTY(EditAnywhere, Category = "Camp|Decor")
	TObjectPtr<UStaticMesh> TentMesh;

	UPROPERTY(EditAnywhere, Category = "Camp|Decor")
	TObjectPtr<UMaterialInterface> TentMaterial;

	UPROPERTY(EditAnywhere, Category = "Camp|Decor")
	TObjectPtr<UStaticMesh> PoleMesh;

	UPROPERTY(EditAnywhere, Category = "Camp|Decor")
	TArray<TObjectPtr<UStaticMesh>> BedrollMeshes;

	UPROPERTY(EditAnywhere, Category = "Camp|Decor")
	TArray<TObjectPtr<UStaticMesh>> CrateMeshes;

	UPROPERTY(EditAnywhere, Category = "Camp|Decor")
	TObjectPtr<UStaticMesh> BarrelMesh;

	UPROPERTY(EditAnywhere, Category = "Camp|Decor")
	TObjectPtr<UStaticMesh> BarrierMesh;

	UPROPERTY(EditAnywhere, Category = "Camp|Decor")
	TArray<TObjectPtr<UStaticMesh>> WallMeshes;

	UPROPERTY(EditAnywhere, Category = "Camp|Decor")
	TArray<TObjectPtr<UStaticMesh>> VehicleMeshes;

	UPROPERTY(EditAnywhere, Category = "Camp|Decor")
	TArray<TObjectPtr<UStaticMesh>> ClutterMeshes;

	UPROPERTY(EditAnywhere, Category = "Camp|Decor")
	TObjectPtr<UStaticMesh> FireLogsMesh;

	/** Affiche un message quand le camp vous repère / abandonne. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camp")
	bool bShowMessages = true;

	// ---------- API pour l'IA des bandits ----------
	UFUNCTION(BlueprintPure, Category = "Camp")
	bool IsAlerted() const { return bAlerted; }

	/** Tout le camp passe à l'attaque. */
	UFUNCTION(BlueprintCallable, Category = "Camp")
	void RaiseAlarm();

	/** Nom du fait retenu par la boucle temporelle quand ce camp vous repère ("Camp.Camp_de_bandits_2"). */
	UFUNCTION(BlueprintPure, Category = "Camp")
	FName GetLoopFact() const;

	/** Fin de l'alerte : les bandits rentrent. */
	UFUNCTION(BlueprintCallable, Category = "Camp")
	void CallOff();

	bool IsInsideCamp(const FVector& Location, float Margin = 0.f) const;

	/** Point navigable au hasard à l'intérieur du cercle de tentes. */
	bool GetRandomWanderPoint(FVector& OutLocation) const;

	/** Réserve un poste libre pour Who. */
	bool ClaimSpot(AActor* Who, FVector& OutLocation, FRotator& OutFacing, EBanditActivity& OutActivity);
	void ReleaseSpot(const AActor* Who);

	AKLCampfire* GetCampfire() const { return Campfire.Get(); }

	/** Le camp qui contient ce point (dans son AlertRadius), ou nullptr. */
	static ABanditCamp* FindCampNear(const UWorld* World, const FVector& Location, float ExtraRadius = 0.f);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void BuildDecor();
	void SpawnMembers();
	AEnemyBase* SpawnMember(TSubclassOf<AEnemyBase> EnemyClass);

	UFUNCTION()
	void OnMemberDestroyed(AActor* DestroyedActor);

	/** Pose un élément de décor au sol, Offset relatif au centre du camp. */
	UStaticMeshComponent* AddProp(UStaticMesh* Mesh, const FVector2D& Offset, float Yaw, const FVector& Scale = FVector::OneVector,
		float ZOffset = 0.f, UMaterialInterface* Material = nullptr, bool bCollision = true);
	void AddSpot(const FVector2D& Offset, float FacingYaw, EBanditActivity Activity);
	float GroundZ(const FVector2D& WorldXY) const;
	bool ProjectToNav(const FVector& Point, FVector& Out, float Extent = 400.f) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camp")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DecorParts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AEnemyBase>> Alive;

	TWeakObjectPtr<AKLCampfire> Campfire;
	TArray<FBanditCampSpot> Spots;

	/** Bandits morts en attente de remplacement : classe + heure de retour. */
	TArray<TPair<TSubclassOf<AEnemyBase>, float>> PendingRespawns;
	TMap<TWeakObjectPtr<AActor>, TSubclassOf<AEnemyBase>> MemberClasses;

	bool bAlerted = false;
	float NextCheck = 0.f;
};
