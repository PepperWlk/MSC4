#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../Core/Interactable.h"
#include "KLInteriorPortal.generated.h"

class UBoxComponent;
class UArrowComponent;
class UTextRenderComponent;

/**
 * Porte entre l'extérieur et un intérieur (ou entre deux intérieurs).
 * On en pose une sur la façade (ex : porte du bar) et une dans l'intérieur, et on relie chacune à l'autre
 * avec LinkedPortal. Le joueur arrive devant le portail lié, dans le sens de sa flèche bleue.
 *  - Interaction (touche d'interaction en regardant la porte), ou passage automatique si bEnterOnOverlap.
 *  - Fondu au noir, téléportation, puis l'intérieur courant est mis à jour (UKLInteriorSubsystem).
 */
UCLASS()
class KENSHILIKE_API AKLInteriorPortal : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKLInteriorPortal();

	/** L'autre côté de la porte. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Portal")
	TObjectPtr<AKLInteriorPortal> LinkedPortal;

	/** Nom affiché au-dessus de la porte (vide = rien). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal")
	FText DisplayName;

	/** Passer la porte en marchant dedans, sans appuyer sur interagir. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal")
	bool bEnterOnOverlap = false;

	/** Distance devant le portail lié où le joueur réapparaît. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal", meta = (ClampMin = "0"))
	float ExitDistance = 160.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal", meta = (ClampMin = "0"))
	float FadeDuration = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portal")
	FLinearColor FadeColor = FLinearColor::Black;

	virtual void Interact(APawn* Player) override;

	/** Fait passer ce pion de l'autre côté. */
	UFUNCTION(BlueprintCallable, Category = "Portal")
	void TravelThrough(APawn* Pawn);

	/** Où arrive un pion qui passe PAR LE PORTAIL LIÉ vers celui-ci. */
	UFUNCTION(BlueprintPure, Category = "Portal")
	FTransform GetArrivalTransform(const APawn* Pawn) const;

	/** Ignore les entrées par contact pendant un court instant (après une arrivée). */
	void BlockOverlapFor(float Seconds);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UFUNCTION()
	void OnTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void Teleport(APawn* Pawn);
	void FinishTravel(APawn* Pawn);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<UBoxComponent> Trigger;

	/** Sens dans lequel le joueur sort de CE portail quand il y arrive. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<UArrowComponent> ExitArrow;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal")
	TObjectPtr<UTextRenderComponent> Label;

private:
	bool bTravelling = false;
	float OverlapBlockedUntil = 0.f;
};
