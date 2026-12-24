#pragma once

#include "CoreMinimal.h"
#include "../Base/EnemyBase.h"
#include "KLBeast.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * Animal du désert construit en formes simples (comme le chien sauvage), sans Blueprint.
 * Chaque espèce (classe enfant) décrit son corps dans BuildBody() et règle ses statistiques
 * dans son constructeur. La marche, l'attaque et la mort sont animées ici, par code.
 */
UCLASS(Abstract)
class KENSHILIKE_API AKLBeast : public AEnemyBase
{
	GENERATED_BODY()

public:
	AKLBeast();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/** Construit le corps de l'espèce (appelé une fois, avant le BeginPlay des composants). */
	virtual void BuildBody() {}

	/** Animation propre à l'espèce. Walk = 0..1 selon la vitesse, Attack = 0..1 pendant un coup. */
	virtual void AnimateBody(float Time, float Walk, float Attack) {}

	// ---------- Outils de construction ----------
	enum class EShape : uint8 { Sphere, Cube, Cylinder, Cone };

	/** Matériau uni (M_EnemyColor) de cette couleur. */
	UMaterialInterface* Paint(const FLinearColor& Color, float Roughness = 0.85f);

	USceneComponent* AddPivot(FName Name, USceneComponent* Parent, const FVector& Location);
	UStaticMeshComponent* AddPart(FName Name, USceneComponent* Parent, EShape Shape, const FVector& Location,
		const FRotator& Rotation, const FVector& Size, UMaterialInterface* Material);
	/** Cylindre de A à B (membre, patte, corne...). */
	UStaticMeshComponent* AddLimb(FName Name, USceneComponent* Parent, const FVector& A, const FVector& B,
		float Radius, UMaterialInterface* Material);
	/** Cône dont la base est en A et la pointe en B. */
	UStaticMeshComponent* AddSpike(FName Name, USceneComponent* Parent, const FVector& A, const FVector& B,
		float Radius, UMaterialInterface* Material);

	/** Racine du corps (tout le visuel y est accroché ; c'est elle qui bascule à la mort). */
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> BodyRoot;

	/** Les deux diagonales de pattes, qui se balancent en opposition. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> LegsA;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> LegsB;

	/**
	 * Abaissement du corps. Une capsule est au moins aussi haute que large : pour une bête basse et large,
	 * elle dépasse sous les pattes et le corps flotterait sans cette correction.
	 */
	float BodyDrop = 0.f;

	/** Les pattes pivotent en lacet (araignée, scorpion) plutôt qu'en tangage. */
	bool bLegsSwingYaw = false;

	UPROPERTY(EditAnywhere, Category = "Beast|Animation")
	float LegSwingAngle = 30.f;

	UPROPERTY(EditAnywhere, Category = "Beast|Animation")
	float LegSwingFrequency = 14.f;

	/** Vitesse à laquelle le balancement des pattes est complet. */
	UPROPERTY(EditAnywhere, Category = "Beast|Animation")
	float FullSwingSpeed = 450.f;

	/** Durée de l'animation de coup (secondes). */
	UPROPERTY(EditAnywhere, Category = "Beast|Animation")
	float AttackAnimDuration = 0.4f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> ShapeMeshes[4];

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> BaseColorMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;

	float DeathTime = -1.f;
	float AnimTime = 0.f;
};

/** Sanglier des dunes : massif et lent, charge seul ou à deux et frappe fort avec ses défenses. */
UCLASS()
class KENSHILIKE_API AKLDuneBoar : public AKLBeast
{
	GENERATED_BODY()

public:
	AKLDuneBoar();

protected:
	virtual void BuildBody() override;
	virtual void AnimateBody(float Time, float Walk, float Attack) override;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> Head;
};

/** Scorpion géant : résistant, lent, pince et pique avec sa queue. */
UCLASS()
class KENSHILIKE_API AKLGiantScorpion : public AKLBeast
{
	GENERATED_BODY()

public:
	AKLGiantScorpion();

protected:
	virtual void BuildBody() override;
	virtual void AnimateBody(float Time, float Walk, float Attack) override;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> Tail;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> ClawL;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> ClawR;
};

/** Lézard des sables : fragile mais très rapide, chasse en bande. */
UCLASS()
class KENSHILIKE_API AKLSandLizard : public AKLBeast
{
	GENERATED_BODY()

public:
	AKLSandLizard();

protected:
	virtual void BuildBody() override;
	virtual void AnimateBody(float Time, float Walk, float Attack) override;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> Head;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Tail;
};
