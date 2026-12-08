#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PlayerLocomotionComponent.generated.h"

class ACharacter;
class UCharacterMovementComponent;
class USpringArmComponent;
class UCameraComponent;
class UPlayerStatsComponent;

/**
 * Déplacements et caméra du joueur, réglés pour être fluides et réactifs.
 *  - configure le CharacterMovement (vitesse, accélération, freinage, rotation) au BeginPlay ;
 *  - gère le sprint (endurance, épuisement) avec une transition de vitesse douce ;
 *  - ajoute du lag à la caméra et un léger recul / FOV en sprint.
 *
 * À ajouter sur le personnage joueur. Le sprint s'active avec SetSprinting(true / false).
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class KENSHILIKE_API UPlayerLocomotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPlayerLocomotionComponent();

	// ---------- Vitesses ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Speed")
	float WalkSpeed = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Speed")
	float SprintSpeed = 780.f;

	/** Vitesse quand l'endurance est vide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Speed")
	float ExhaustedSpeed = 320.f;

	/** Rapidité de la transition marche <-> sprint (plus grand = plus sec). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Speed")
	float SpeedInterpRate = 8.f;

	// ---------- Ressenti ----------

	/** Accélération : plus elle est grande, plus le perso démarre vite. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Feel")
	float MaxAcceleration = 2600.f;

	/** Freinage quand on lâche les touches. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Feel")
	float BrakingDeceleration = 2400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Feel")
	float GroundFriction = 8.f;

	/** Vitesse de rotation du personnage vers la direction de déplacement (degrés / s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Feel")
	float RotationRateYaw = 720.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Feel", meta = (ClampMin = "0", ClampMax = "1"))
	float AirControl = 0.4f;

	// ---------- Sprint / endurance ----------

	/** Endurance minimale pour (re)commencer à sprinter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Sprint")
	float MinStaminaToSprint = 10.f;

	/** Après épuisement, pourcentage d'endurance (0-1) à récupérer avant de pouvoir resprinter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Sprint", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustedRecoverPercent = 0.3f;

	// ---------- Caméra ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Camera")
	bool bConfigureCamera = true;

	/** Lissage du suivi de la caméra (plus petit = plus de retard). 0 = désactivé. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Camera")
	float CameraLagSpeed = 12.f;

	/** Lissage de la rotation de la caméra. 0 = désactivé. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Camera")
	float CameraRotationLagSpeed = 20.f;

	/** Distance max dont la caméra peut traîner derrière le perso. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Camera")
	float CameraLagMaxDistance = 120.f;

	/** Distance caméra. <= 0 : on garde celle du Blueprint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Camera")
	float ArmLength = 0.f;

	/** Recul ajouté à la caméra pendant le sprint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Camera")
	float SprintArmLengthOffset = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Camera")
	float BaseFOV = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Camera")
	float SprintFOV = 98.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Camera")
	float CameraInterpRate = 5.f;

	/** Bonus de vitesse temporaire donné par une technique (ex : Ouverture des portes). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category = "Locomotion|Speed")
	float SkillSpeedMultiplier = 1.f;

	// ---------- API ----------

	UFUNCTION(BlueprintCallable, Category = "Locomotion")
	void SetSprinting(bool bSprint);

	UFUNCTION(BlueprintPure, Category = "Locomotion")
	bool IsSprinting() const { return bIsSprinting; }

	UFUNCTION(BlueprintPure, Category = "Locomotion")
	bool IsExhausted() const { return bIsExhausted; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

	void ConfigureMovement();
	void ConfigureCamera();

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> Character;

	UPROPERTY(Transient)
	TObjectPtr<UCharacterMovementComponent> Movement;

	UPROPERTY(Transient)
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UPlayerStatsComponent> Stats;

	bool bWantsToSprint = false;
	bool bIsSprinting = false;
	bool bIsExhausted = false;
	float BaseArmLength = 400.f;
};
