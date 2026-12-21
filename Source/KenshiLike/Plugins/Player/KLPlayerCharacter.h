#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputCoreTypes.h"
#include "KLPlayerCharacter.generated.h"

class UAnimSequenceBase;
class UCameraComponent;
class UInputAction;
class UInventoryComponent;
class UPlayerLocomotionComponent;
class UPlayerStatsComponent;
class UProgressionComponent;
class UUserWidget;
struct FInputActionValue;

/**
 * Personnage du joueur (parent de BP_ThirdPersonCharacter).
 * Les composants (caméra, stats, inventaire, progression, équipement, locomotion, taijutsu) sont ajoutés
 * par le Blueprint et retrouvés ici par leur classe.
 *  - Combo de base à 4 coups (le 4e est un coup final plus fort), esquive (Q), garde (clic droit)
 *  - Interaction avec les IInteractable devant la caméra, ouverture de l'inventaire
 *  - Mort : ragdoll puis rechargement du niveau
 */
UCLASS()
class KENSHILIKE_API AKLPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	                         AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Player")
	bool IsDead() const { return bDead; }

	UFUNCTION(BlueprintPure, Category = "Player")
	bool IsInvulnerable() const { return bInvulnerable; }

	/** Utilisé par les techniques (ex. posture de fer). */
	void SetInvulnerable(bool bValue) { bInvulnerable = bValue; }

	// ------------------------------------------------------------------ Entrées
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MouseLookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> InventoryAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	FKey DodgeKey = EKeys::Q;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	FKey BlockKey = EKeys::RightMouseButton;

	// ------------------------------------------------------------------ Interface
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> HUDWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> InventoryWidgetClass;

	// ------------------------------------------------------------------ Interaction
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	float RangeInteraction = 300.f;

	/** Objet avec lequel E interagirait maintenant (visé, sinon le plus proche devant la caméra), ou nullptr. */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	AActor* FindInteractTarget() const;

	// ------------------------------------------------------------------ Combo
	/** Animations des coups du combo, dans l'ordre (le dernier est le coup final). */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	TArray<TObjectPtr<UAnimSequenceBase>> AttackAnims;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float AttackDamage = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float AttackReach = 190.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float AttackCooldown = 0.3f;

	/** Délai entre le début de l'animation et l'application des dégâts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float AttackHitDelay = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float KnockbackStrength = 650.f;

	/** Au-delà de ce délai sans attaquer, le combo repart du premier coup. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float ComboWindow = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float AttackStaminaCost = 7.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float FinisherStaminaCost = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float LungeStrength = 450.f;

	/** Vitesse de lecture des coups du combo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Animation")
	float AttackPlayRate = 1.35f;

	/** Fondu d'entrée des coups (secondes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Animation")
	float AttackBlendIn = 0.12f;

	/** Fondu de sortie des coups vers la locomotion (secondes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Animation")
	float AttackBlendOut = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float FinisherDamageMult = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float FinisherKnockbackMult = 2.2f;

	// ------------------------------------------------------------------ Esquive / garde
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Esquive")
	float DodgeStaminaCost = 18.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Esquive")
	float DodgeStrength = 1100.f;

	/** Durée d'invulnérabilité de l'esquive. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Esquive")
	float DodgeIFrames = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Esquive")
	float DodgeCooldown = 0.7f;

	/** Part des dégâts encaissée en garde. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Garde")
	float GuardDamageTaken = 0.25f;

	/** Endurance perdue par point de dégât bloqué. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Garde")
	float GuardStaminaPerDamage = 0.6f;

	/** Délai avant le rechargement du niveau après la mort. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float RespawnDelay = 3.5f;

protected:
	virtual void BeginPlay() override;

private:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartSprint();
	void StopSprint();
	void Attack();
	void Dodge();
	void StartBlock() { bBlocking = true; }
	void StopBlock() { bBlocking = false; }
	void Interact();
	void ToggleInventory();

	/** Touche les ennemis dans un cône devant le joueur ; retourne le nombre d'ennemis touchés. */
	int32 ApplyMeleeHit(bool bFinisher);
	void HandleDeath();

	UPROPERTY(Transient) TObjectPtr<UPlayerStatsComponent> CachedStats;
	UPROPERTY(Transient) TObjectPtr<UProgressionComponent> CachedProgression;
	UPROPERTY(Transient) TObjectPtr<UPlayerLocomotionComponent> CachedLocomotion;
	UPROPERTY(Transient) TObjectPtr<UInventoryComponent> CachedInventory;
	UPROPERTY(Transient) TObjectPtr<UCameraComponent> CachedFollowCamera;
	UPROPERTY(Transient) TObjectPtr<UUserWidget> CachedInventoryWidget;

	int32 ComboIndex = 0;
	float LastAttackTime = -1000.f;
	bool bCanAttack = true;
	bool bCanDodge = true;
	bool bBlocking = false;
	bool bInvulnerable = false;
	bool bDead = false;

	FTimerHandle AttackTimer;
	FTimerHandle DodgeTimer;
};
