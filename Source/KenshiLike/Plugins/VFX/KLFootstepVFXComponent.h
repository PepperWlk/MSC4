#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "KLFootstepVFXComponent.generated.h"

class ACharacter;

/**
 * Poussière de sable sous les pas d'un personnage (Footstep / FootstepSprint / Land de la table KL VFX).
 * Les pas sont cadencés par la distance parcourue, donc pas besoin d'anim notifies.
 * Ajouté automatiquement au joueur et aux ennemis s'ils n'en ont pas.
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class KENSHILIKE_API UKLFootstepVFXComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UKLFootstepVFXComponent();

	/** En dessous de cette vitesse, aucun pas. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	float MinSpeed = 120.f;

	/** Vitesse considérée comme une course (effet FootstepSprint, foulée longue). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	float RunSpeed = 650.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	float StrideWalk = 140.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	float StrideRun = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	float Scale = 1.f;

	/** Sockets des pieds ; s'ils n'existent pas, les pas alternent autour du bas de la capsule. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	FName LeftFootSocket = TEXT("foot_l");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	FName RightFootSocket = TEXT("foot_r");

	/** Effet de réception au sol après une chute d'au moins cette vitesse verticale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	float MinLandSpeed = 550.f;

	/** Laisse des empreintes dans le sable, qui s'effacent avec le temps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	bool bLeaveFootprints = true;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnLanded(const FHitResult& Hit);

	void Step(float Speed);

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> Character;

	float DistanceSinceStep = 0.f;
	float LastFallSpeed = 0.f;
	bool bRightFoot = false;
};
