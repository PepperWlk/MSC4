#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "KLInteriorSubsystem.generated.h"

class AKLInteriorZone;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnKLInteriorChanged, AKLInteriorZone*, NewInterior, AKLInteriorZone*, OldInterior);

/**
 * Sait si le joueur est dans un intérieur (bar, forge, dojo...).
 * Les portails le mettent à jour ; la tempête, la poussière, etc. le consultent pour se couper.
 */
UCLASS()
class KENSHILIKE_API UKLInteriorSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Interior")
	AKLInteriorZone* GetCurrentInterior() const { return CurrentInterior.Get(); }

	UFUNCTION(BlueprintPure, Category = "Interior")
	bool IsPlayerInside() const { return CurrentInterior.IsValid(); }

	/** Le joueur est à l'abri de la météo (dans un intérieur qui protège de la tempête). */
	UFUNCTION(BlueprintPure, Category = "Interior")
	bool IsPlayerSheltered() const;

	/** Cherche l'intérieur qui contient ce point et en fait l'intérieur courant (nullptr = dehors). */
	UFUNCTION(BlueprintCallable, Category = "Interior")
	void RefreshFromLocation(const FVector& PlayerLocation);

	UFUNCTION(BlueprintCallable, Category = "Interior")
	void SetCurrentInterior(AKLInteriorZone* NewInterior);

	UPROPERTY(BlueprintAssignable, Category = "Interior")
	FOnKLInteriorChanged OnInteriorChanged;

	/** Raccourci pour le code C++ : false si pas de monde / pas de sous-système. */
	static bool IsPlayerSheltered(const UObject* WorldContext);
	static bool IsPlayerInside(const UObject* WorldContext);

private:
	TWeakObjectPtr<AKLInteriorZone> CurrentInterior;
};
