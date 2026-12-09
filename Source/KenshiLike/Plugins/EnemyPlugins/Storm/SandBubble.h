#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SandBubble.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;
class UPointLightComponent;

/**
 * Orbe de sable qui sort du sol, grossit en tourbillonnant, éclate et libère un ennemi (parent de BP_SandBubble).
 * Les maillages Shell, Core et Swirl sont des composants du Blueprint, retrouvés par leur nom.
 *
 * Déroulé :
 *  - montée : l'orbe sort du sable au-dessus d'un vortex de sable, sa lueur s'allume ;
 *  - charge : la pulsation et la lueur s'accélèrent ;
 *  - éclatement : gonflement bref, flash, ennemi libéré ;
 *  - dissipation : tous les effets s'estompent puis l'acteur est détruit (rien ne traîne).
 */
UCLASS()
class KENSHILIKE_API ASandBubble : public AActor
{
	GENERATED_BODY()

public:
	ASandBubble();

	virtual void Tick(float DeltaSeconds) override;

	/** Ennemi libéré quand la bulle éclate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bubble")
	TSubclassOf<AActor> EnemyClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bubble")
	float BubbleRadius = 170.f;

	/** Durée de croissance avant l'éclatement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bubble")
	float GrowTime = 1.3f;

	/** Durée du rétrécissement après l'éclatement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bubble")
	float PopTime = 0.45f;

	/** Temps laissé aux effets pour s'estomper après l'éclatement, avant destruction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bubble", meta = (ClampMin = "0"))
	float DissipateTime = 1.4f;

	/** Profondeur sous le sol d'où l'orbe émerge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bubble", meta = (ClampMin = "0"))
	float RiseDepth = 160.f;

	/** Couleur et intensité (candela) de la lueur de l'orbe. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bubble|Glow")
	FLinearColor GlowColor = FLinearColor(1.f, 0.55f, 0.22f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bubble|Glow", meta = (ClampMin = "0"))
	float GlowIntensity = 60.f;

	/** Intensité du flash à l'éclatement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bubble|Glow", meta = (ClampMin = "0"))
	float PopFlashIntensity = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bubble")
	TObjectPtr<UNiagaraSystem> PopEffect;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Bubble")
	TObjectPtr<UPointLightComponent> Glow;

protected:
	virtual void BeginPlay() override;

private:
	void Pop();

	UPROPERTY(Transient) TObjectPtr<USceneComponent> CachedShell;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> CachedCore;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> CachedSwirl;
	UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> Vortex;

	FVector ShellBase = FVector::ZeroVector;
	FVector CoreBase = FVector::ZeroVector;
	FVector SwirlBase = FVector::ZeroVector;
	FVector GroundPoint = FVector::ZeroVector;

	float Elapsed = 0.f;
	float PulsePhase = 0.f;
	bool bSpawned = false;
};
