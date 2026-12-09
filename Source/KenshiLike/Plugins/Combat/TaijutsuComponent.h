#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TaijutsuComponent.generated.h"

class ACharacter;
class AKLPlayerCharacter;
class UProgressionComponent;
class AEnemyBase;
class UAnimSequenceBase;
class UTexture2D;
class UPlayerStatsComponent;
class UPlayerLocomotionComponent;
class UInputComponent;

/** Comportement d'une technique. */
UENUM(BlueprintType)
enum class ETaijutsuSkillType : uint8
{
	DashStrike      UMETA(DisplayName = "Ruée (frappe en avançant)"),
	SpinKick        UMETA(DisplayName = "Coup de pied tournoyant (zone)"),
	RisingUppercut  UMETA(DisplayName = "Uppercut (projette en l'air)"),
	Flurry          UMETA(DisplayName = "Rafale de coups"),
	AxeKick         UMETA(DisplayName = "Saut + écrasement (zone)"),
	IronStance      UMETA(DisplayName = "Posture (invulnérable + onde)"),
	Lotus           UMETA(DisplayName = "Lotus (saisie aérienne)"),
	Gates           UMETA(DisplayName = "Ouverture des portes (bonus)"),
	TigerBlast      UMETA(DisplayName = "Souffle du tigre (cône)"),
};

UENUM(BlueprintType)
enum class ETaijutsuFailReason : uint8
{
	Locked, Cooldown, Stamina, Busy
};

USTRUCT(BlueprintType)
struct FTaijutsuSkill
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	ETaijutsuSkillType Type = ETaijutsuSkillType::DashStrike;

	/** Niveau du joueur requis pour débloquer la technique. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (ClampMin = "1"))
	int32 UnlockLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float Cooldown = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float StaminaCost = 15.f;

	/** Dégâts de base (par coup), multipliés par le bonus de niveau. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float Damage = 20.f;

	/** Portée (ruée, cône, saisie...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float Range = 250.f;

	/** Rayon de zone (onde de choc, écrasement...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float Radius = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float Knockback = 600.f;

	/** Projection verticale donnée aux ennemis touchés. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float LaunchUp = 150.f;

	/** Durée d'étourdissement des ennemis touchés. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float StunDuration = 0.5f;

	/** Nombre de coups (rafale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (ClampMin = "1"))
	int32 Hits = 1;

	/** Durée de l'effet (rafale, posture, portes). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float Duration = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual")
	TSoftObjectPtr<UAnimSequenceBase> Animation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual")
	float AnimPlayRate = 1.4f;

	/** Couleur de l'icône dans la barre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual")
	FLinearColor Color = FLinearColor(1.f, 0.6f, 0.2f);

	/** Icône personnalisée (sinon une icône est dessinée selon le type). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual")
	TObjectPtr<UTexture2D> Icon;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTaijutsuSkillEvent, int32, SkillIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTaijutsuSkillFailed, int32, SkillIndex, ETaijutsuFailReason, Reason);

/**
 * Techniques de taijutsu (style NarutoRP) : 9 techniques sur une barre,
 * débloquées petit à petit avec le niveau, lancées avec & é " ' ( - è _ ç (ou 1-9).
 *
 * Le combo de base (clic gauche), l'esquive et la garde sont gérés par AKLPlayerCharacter.
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class KENSHILIKE_API UTaijutsuComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTaijutsuComponent();

	/** Les techniques, dans l'ordre de la barre (slot 1 = touche &). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taijutsu")
	TArray<FTaijutsuSkill> Skills;

	/** Délai minimal entre deux techniques (secondes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taijutsu")
	float GlobalCooldown = 0.5f;

	/** Lier automatiquement les touches & é " ' ( - è _ ç et 1-9. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taijutsu")
	bool bBindKeys = true;

	/** Ralenti bref à l'impact des grosses techniques. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Taijutsu")
	bool bHitStop = true;

	UPROPERTY(BlueprintAssignable, Category = "Taijutsu")
	FOnTaijutsuSkillEvent OnSkillUsed;

	UPROPERTY(BlueprintAssignable, Category = "Taijutsu")
	FOnTaijutsuSkillEvent OnSkillUnlocked;

	UPROPERTY(BlueprintAssignable, Category = "Taijutsu")
	FOnTaijutsuSkillFailed OnSkillFailed;

	// ---------- API ----------

	UFUNCTION(BlueprintCallable, Category = "Taijutsu")
	bool UseSkill(int32 Index);

	UFUNCTION(BlueprintPure, Category = "Taijutsu")
	bool IsSkillUnlocked(int32 Index) const;

	UFUNCTION(BlueprintPure, Category = "Taijutsu")
	float GetCooldownRemaining(int32 Index) const;

	/** 1 = vient d'être lancée, 0 = prête. */
	UFUNCTION(BlueprintPure, Category = "Taijutsu")
	float GetCooldownPercent(int32 Index) const;

	UFUNCTION(BlueprintPure, Category = "Taijutsu")
	bool HasEnoughStamina(int32 Index) const;

	UFUNCTION(BlueprintPure, Category = "Taijutsu")
	int32 GetPlayerLevel() const;

	UFUNCTION(BlueprintPure, Category = "Taijutsu")
	bool IsGatesActive() const;

	/** Libellé de la touche du slot (ex : "&"). */
	static FText GetSlotKeyLabel(int32 Index);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void TryBindKeys();
	void CheckUnlocks();

	// --- Exécution des techniques ---
	void DoDashStrike(const FTaijutsuSkill& Skill);
	void DoSpinKick(const FTaijutsuSkill& Skill);
	void DoRisingUppercut(const FTaijutsuSkill& Skill);
	void DoFlurry(const FTaijutsuSkill& Skill);
	void DoAxeKick(const FTaijutsuSkill& Skill);
	void DoIronStance(const FTaijutsuSkill& Skill);
	void DoLotus(const FTaijutsuSkill& Skill);
	void DoGates(const FTaijutsuSkill& Skill);
	void DoTigerBlast(const FTaijutsuSkill& Skill);

	// --- Outils ---
	void PlayAnim(const FTaijutsuSkill& Skill, UAnimSequenceBase* Override = nullptr, float RateOverride = 0.f);
	void FaceCameraDirection();
	FVector GetForward2D() const;
	FVector GetFeetLocation() const;
	FVector GetFrontLocation(float Distance) const;

	/** Ennemis vivants dans un rayon, éventuellement limités à un cône devant le joueur. */
	TArray<AEnemyBase*> FindEnemies(const FVector& Center, float Radius, float ConeHalfAngleDeg = 180.f) const;

	/** Applique dégâts + projection + étourdissement. */
	void HitEnemy(AEnemyBase* Enemy, float Damage, const FVector& PushDir, float Knockback, float LaunchUp, float Stun);
	void HitStop(float Scale = 0.1f, float RealSeconds = 0.06f);

	float GetDamageMultiplier() const;

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> Character;

	UPROPERTY(Transient)
	TObjectPtr<UPlayerStatsComponent> Stats;

	UPROPERTY(Transient)
	TObjectPtr<UPlayerLocomotionComponent> Locomotion;

	UPROPERTY(Transient)
	TObjectPtr<UProgressionComponent> Progression;

	UPROPERTY(Transient)
	TObjectPtr<AKLPlayerCharacter> Player;

	UPROPERTY(Transient)
	TObjectPtr<UInputComponent> SkillInput;

	TArray<float> CooldownEnd;
	float BusyUntil = 0.f;
	float GatesUntil = 0.f;
	int32 LastKnownLevel = -1;

	// Écrasement (saut + chute) en attente
	int32 PendingSlamSkill = INDEX_NONE;
	float SlamDeadline = 0.f;
	float SlamNotBefore = 0.f;

	/** Les animations du mannequin ont du root motion : on l'ignore pendant les techniques
	 *  pour que les ruées / sauts lancés par le code ne soient pas annulés. */
	void SetIgnoreRootMotion(bool bIgnore);
	bool bRootMotionOverridden = false;
	uint8 SavedRootMotionMode = 0;

	/** Aura de la technique "Ouverture des portes", tant qu'elle dure. */
	UPROPERTY(Transient)
	TObjectPtr<class UNiagaraComponent> GatesAura;

	TArray<FTimerHandle> ActiveTimers;
	FTimerHandle HitStopTimer;
};
