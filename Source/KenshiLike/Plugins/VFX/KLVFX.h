#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "KLVFXSettings.h"
#include "KLVFX.generated.h"

class UNiagaraComponent;
class UMeshComponent;

/**
 * Point d'entrée unique pour jouer les effets du jeu (table dans Project Settings > Game > KL VFX).
 * Joue le système principal et le secondaire, applique la teinte et la secousse de caméra.
 */
UCLASS()
class KENSHILIKE_API UKLVFX : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Joue un effet à un endroit. Renvoie le composant du système principal (ou nullptr). */
	UFUNCTION(BlueprintCallable, Category = "KL VFX", meta = (WorldContext = "WorldContext", AdvancedDisplay = "Rotation,Scale"))
	static UNiagaraComponent* Play(const UObject* WorldContext, EKLVFX Effect, FVector Location,
	                               FRotator Rotation = FRotator::ZeroRotator, float Scale = 1.f, bool bShake = true);

	/** Joue un effet accroché à un composant (aura, poussière qui suit...). Pensez à le désactiver s'il boucle. */
	UFUNCTION(BlueprintCallable, Category = "KL VFX", meta = (AdvancedDisplay = "Offset,Scale"))
	static UNiagaraComponent* PlayAttached(EKLVFX Effect, USceneComponent* Parent, FName Socket = NAME_None,
	                                       FVector Offset = FVector::ZeroVector, float Scale = 1.f, bool bAutoDestroy = true);

	/**
	 * Efface proprement un effet au bout de Seconds : à mi-parcours il cesse d'émettre et ses particules
	 * vieillissent FadeSpeed fois plus vite (elles s'estompent normalement), à la fin il est détruit.
	 */
	UFUNCTION(BlueprintCallable, Category = "KL VFX")
	static void Expire(UNiagaraComponent* Component, float Seconds, float FadeSpeed = 4.f);

	/** Empreinte de pas qui s'efface avec le temps. Rotation : X = direction de marche, Z = normale du sol. */
	static void SpawnFootprint(const UObject* WorldContext, const FVector& Location, const FRotator& Rotation, bool bRightFoot, float Scale = 1.f);

	/** Marque d'impact ronde dans le sable (rayon en unités). */
	UFUNCTION(BlueprintCallable, Category = "KL VFX", meta = (WorldContext = "WorldContext"))
	static void SpawnCrater(const UObject* WorldContext, FVector Location, float Radius);

	/** Écrit une valeur de MPC_KL_Atmosphere (sans effet si la collection est absente). */
	static void SetAtmosphereParam(const UObject* WorldContext, FName Name, float Value);

	/** Secousse de caméra de l'effet, atténuée selon la distance à la caméra du joueur. */
	UFUNCTION(BlueprintCallable, Category = "KL VFX", meta = (WorldContext = "WorldContext"))
	static void PlayShake(const UObject* WorldContext, EKLVFX Effect, FVector Location, float Scale = 1.f);

	/** Pose le matériau de flash sur un mesh pendant un court instant. */
	UFUNCTION(BlueprintCallable, Category = "KL VFX")
	static void FlashMesh(UMeshComponent* Mesh, float Duration = -1.f);

	/** Ralenti global pendant RealSeconds secondes réelles. */
	UFUNCTION(BlueprintCallable, Category = "KL VFX", meta = (WorldContext = "WorldContext"))
	static void SlowMo(const UObject* WorldContext, float TimeScale, float RealSeconds);

	/** Charge tous les systèmes de la table (évite les à-coups au premier coup). */
	UFUNCTION(BlueprintCallable, Category = "KL VFX")
	static void PreloadAll();

	/** Point d'impact sur un personnage : surface de sa capsule, côté de la source, à mi-hauteur du torse. */
	static FVector GetHitPoint(const AActor* Victim, const AActor* Source, FVector* OutNormal = nullptr);

	/** true si Location est assez près de la caméra du joueur pour qu'un effet y vaille la peine. */
	static bool IsWorthPlaying(const UObject* WorldContext, const FVector& Location);
};
