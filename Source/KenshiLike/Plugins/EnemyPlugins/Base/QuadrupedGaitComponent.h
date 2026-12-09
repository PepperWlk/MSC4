#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QuadrupedGaitComponent.generated.h"

/**
 * Balance les pattes d'un animal à quatre pattes fait de formes simples, selon sa vitesse.
 * Les hanches sont les composants nommés HipFL, HipFR, HipBL et HipBR du propriétaire.
 */
UCLASS(ClassGroup = (Enemy), meta = (BlueprintSpawnableComponent))
class KENSHILIKE_API UQuadrupedGaitComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQuadrupedGaitComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

	/** Amplitude du balancement des pattes, en degrés. */
	UPROPERTY(EditAnywhere, Category = "Gait")
	float LegSwingAngle = 35.f;

	/** Vitesse du balancement (radians par seconde). */
	UPROPERTY(EditAnywhere, Category = "Gait")
	float LegSwingFrequency = 16.f;

	/** Vitesse à partir de laquelle le balancement est complet. */
	UPROPERTY(EditAnywhere, Category = "Gait")
	float FullSwingSpeed = 500.f;

private:
	// Diagonale avant gauche / arrière droite, puis avant droite / arrière gauche
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> LegsA;
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> LegsB;
};
