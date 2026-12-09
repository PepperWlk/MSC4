#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KLCampfire.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Feu de camp qui s'allume au coucher du soleil et s'éteint au lever.
 * La nuit, les habitants de la ville viennent s'asseoir autour (places réparties en cercle).
 */
UCLASS()
class KENSHILIKE_API AKLCampfire : public AActor
{
	GENERATED_BODY()

public:
	AKLCampfire();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<USceneComponent> Root;

	/** Pierres / bûches (maillage choisi dans l'éditeur). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UStaticMeshComponent> Base;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UNiagaraComponent> Fire;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(EditAnywhere, Category = "Campfire")
	TSoftObjectPtr<UNiagaraSystem> FireSystem;

	/** Toujours allumé (ignore l'heure). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Campfire")
	bool bAlwaysLit = false;

	/** Le feu s'allume cette durée (heures de jeu) avant le coucher et s'éteint autant après le lever. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Campfire", meta = (ClampMin = "0"))
	float MarginHours = 0.5f;

	/** Intensité de la lumière (candela) quand le feu est pleinement allumé. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Campfire", meta = (ClampMin = "0"))
	float LightIntensity = 55.f;

	/** Nombre de places autour du feu, et leur distance au centre. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Campfire|Seats", meta = (ClampMin = "0", ClampMax = "12"))
	int32 SeatCount = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Campfire|Seats", meta = (ClampMin = "50"))
	float SeatRadius = 230.f;

	UFUNCTION(BlueprintPure, Category = "Campfire")
	bool IsLit() const { return Lit > 0.5f; }

	/**
	 * Cherche le feu allumé le plus proche (dans MaxDistance) qui a une place libre et la réserve pour Who.
	 * Renvoie le feu, la place et l'orientation vers les flammes.
	 */
	static AKLCampfire* ClaimSeat(const AActor* Who, float MaxDistance, FVector& OutSeat, FRotator& OutFacing);

	/** Libère la place de Who (sur tous les feux). */
	static void ReleaseSeat(const AActor* Who);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	float ComputeTargetLit() const;
	void ApplyLit();
	FVector GetSeatLocation(int32 Index) const;

	float Lit = 0.f;
	float FlickerTime = 0.f;
	bool bFireActive = false;

	TArray<TWeakObjectPtr<const AActor>> Occupants;

	static TArray<TWeakObjectPtr<AKLCampfire>> AllFires;
};
