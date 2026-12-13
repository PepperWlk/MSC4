#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KLInteriorZone.generated.h"

class UBoxComponent;
class UPostProcessComponent;
class UStaticMeshComponent;

/**
 * Délimite un intérieur (bar, forge, dojo, bunker...) construit loin de la carte, en général très haut
 * au-dessus du désert pour échapper au brouillard de hauteur.
 *  - Bounds : la boîte de l'intérieur ; le post-process ne s'applique que dedans.
 *  - Backdrop : un "ciel" local (sphère/cylindre non éclairé) visible par les fenêtres, à la place du vrai ciel.
 * On y entre et on en sort par des AKLInteriorPortal.
 */
UCLASS()
class KENSHILIKE_API AKLInteriorZone : public AActor
{
	GENERATED_BODY()

public:
	AKLInteriorZone();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	FText InteriorName = NSLOCTEXT("Interior", "DefaultName", "Intérieur");

	/** Coupe la tempête (bêtes, sable, éclairs) et la poussière du désert tant que le joueur est dedans. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	bool bShelterFromWeather = true;

	/** Le "ciel" local n'est affiché que quand le joueur est dedans (évite de le voir depuis le désert). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	bool bShowBackdropOnlyWhenInside = true;

	UFUNCTION(BlueprintPure, Category = "Interior")
	bool IsInside(const FVector& Location) const;

	static AKLInteriorZone* FindAt(const UWorld* World, const FVector& Location);

	void NotifyPlayerEntered();
	void NotifyPlayerLeft();

	UFUNCTION(BlueprintImplementableEvent, Category = "Interior")
	void OnPlayerEntered();

	UFUNCTION(BlueprintImplementableEvent, Category = "Interior")
	void OnPlayerLeft();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interior")
	TObjectPtr<UBoxComponent> Bounds;

	/** Réglages d'image propres à l'intérieur (exposition, couleur...). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interior")
	TObjectPtr<UPostProcessComponent> PostProcess;

	/** Ciel local : mettre un mesh (sphère inversée, cylindre peint...) et un matériau non éclairé. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interior")
	TObjectPtr<UStaticMeshComponent> Backdrop;
};
