#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EnemyBase.generated.h"

class AEnemyProjectile;
class UWidgetComponent;
class ABanditCamp;
class UAnimSequenceBase;

UENUM(BlueprintType)
enum class EEnemyType : uint8
{
	Melee   UMETA(DisplayName = "Mêlée (fonce sur le joueur)"),
	Ranged  UMETA(DisplayName = "Distance (tire de loin)")
};

UCLASS()
class KENSHILIKE_API AEnemyBase : public ACharacter
{
	GENERATED_BODY()

public:
	AEnemyBase();

	// --- Réglages (modifiables dans le Blueprint enfant) ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	EEnemyType EnemyType = EEnemyType::Melee;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	float MaxHealth = 50.f;

	/** XP donnée au joueur à la mort de l'ennemi. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	float XPReward = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	float AttackDamage = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	float AttackCooldown = 1.2f;

	/** Mêlée : portée du coup. Distance : portée max du tir. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	float AttackRange = 150.f;

	/** Distance : l'ennemi s'arrête à cette distance du joueur pour tirer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Ranged")
	float PreferredDistance = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Ranged")
	TSubclassOf<AEnemyProjectile> ProjectileClass;

	/** Coups joues au hasard a chaque attaque (slot DefaultSlot de l'Anim Blueprint). Vide = pas d'animation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	TArray<TObjectPtr<UAnimSequenceBase>> AttackAnims;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	float AttackMontageRate = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Movement")
	float MeleeRunSpeed = 650.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Movement")
	float RangedWalkSpeed = 300.f;

	/** Durée d'affichage du nombre de dégâts (WidgetComponent du Blueprint, widget UDamageNumberWidget). */
	UPROPERTY(EditAnywhere, Category = "Enemy|UI")
	float DamageNumberDuration = 0.6f;

	/** Composants du Blueprint à accrocher à un socket du mesh au démarrage : nom du composant -> socket. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Visual")
	TMap<FName, FName> SocketAttachments;

	// --- API utilisée par l'IA ---
	bool CanAttack() const;
	virtual void PerformAttack(AActor* Target);
	bool IsDead() const { return bIsDead; }

	/** Part de vie restante (0-1). */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	float GetHealthRatio() const { return MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f; }

	/** Temps d'arrêt (sursaut) quand l'ennemi encaisse un coup du joueur. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Feel")
	float HitFlinchDuration = 0.22f;
	float GetLastAttackTime() const { return LastAttackTime; }

	/** Vitesse de combat (course pour la mêlée, marche pour le tir). */
	float GetCombatSpeed() const { return EnemyType == EEnemyType::Melee ? MeleeRunSpeed : RangedWalkSpeed; }

	/** Camp de bandits auquel appartient cet ennemi (nullptr = ennemi errant du désert). */
	ABanditCamp* GetHomeCamp() const;
	void SetHomeCamp(ABanditCamp* Camp);

	/** Rend toute sa vie à l'ennemi (bandit revenu au camp). */
	void RestoreFullHealth() { if (!bIsDead) Health = MaxHealth; }

	/** Étourdit l'ennemi : il ne bouge plus et n'attaque plus pendant Duration secondes. */
	UFUNCTION(BlueprintCallable, Category = "Enemy")
	void Stun(float Duration);

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsStunned() const;

	// --- Sortie de terre (pilotée par ASandBurrow) ---
	/** La bête est enfouie : ni collision, ni déplacement, ni attaque, jusqu'à EndEmerge. */
	void BeginEmerge(const FVector& SurfaceLocation, float Yaw);
	/** La pose à la surface et la rend active. Sans effet si elle est déjà sortie. */
	void EndEmerge();
	bool IsEmerging() const { return bEmerging; }

	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
							 AController* EventInstigator, AActor* DamageCauser) override;

protected:
	virtual void BeginPlay() override;
	virtual void Die(AController* Killer);

	/** Donne l'XP de cet ennemi au tueur (ou au joueur local). */
	void AwardKillXP(AController* Killer);

	/** Impact, flash du mesh et, au coup fatal, explosion de poussière + ralenti. */
	void PlayHitFeedback(float Damage, const AActor* Causer, bool bKillingBlow);

	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> CachedDamageWidget;
	FTimerHandle DamageWidgetTimer;

	float Health = 0.f;
	float LastAttackTime = -1000.f;
	bool bIsDead = false;
	float StunnedUntil = -1.f;

	bool bEmerging = false;
	FVector EmergeSurface = FVector::ZeroVector;
	float EmergeYaw = 0.f;
	TEnumAsByte<ECollisionEnabled::Type> EmergeSavedCollision = ECollisionEnabled::QueryAndPhysics;

	TWeakObjectPtr<ABanditCamp> HomeCamp;
};