#pragma once

#include "CoreMinimal.h"
#include "../NPCBase.h"
#include "Sheep.generated.h"

class UWidgetComponent;

/**
 * Mouton (parent de BP_Sheep) : affiche les dégâts reçus et laisse un butin à sa mort.
 * Le nombre de dégâts utilise le WidgetComponent du Blueprint (widget UDamageNumberWidget).
 */
UCLASS()
class KENSHILIKE_API ASheep : public ANPCBase
{
	GENERATED_BODY()

public:
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	                         AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sheep")
	float Health = 20.f;

	/** Acteur (conteneur de butin) laissé à la mort. */
	UPROPERTY(EditAnywhere, Category = "Sheep")
	TSubclassOf<AActor> LootClass;

	UPROPERTY(EditAnywhere, Category = "Sheep")
	float DamageNumberDuration = 0.6f;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> CachedDamageWidget;

	FTimerHandle DamageWidgetTimer;
};
