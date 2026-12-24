#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "KLVFXSettings.generated.h"

class UNiagaraSystem;
class UCameraShakeBase;
class UMaterialInterface;
class UMaterialParameterCollection;

/** Tous les effets visuels joués par le code du jeu. Réglés dans Project Settings > Game > KL VFX. */
UENUM(BlueprintType, meta = (ScriptName = "KLVFXEffect"))
enum class EKLVFX : uint8
{
	None,

	// Combat
	HitLight          UMETA(DisplayName = "Coup léger"),
	HitHeavy          UMETA(DisplayName = "Coup lourd"),
	HitKill           UMETA(DisplayName = "Coup fatal"),
	HitBlocked        UMETA(DisplayName = "Coup paré (garde)"),
	PlayerHurt        UMETA(DisplayName = "Joueur touché"),

	// Techniques de taijutsu
	SkillDash         UMETA(DisplayName = "Technique : ruée"),
	SkillSpin         UMETA(DisplayName = "Technique : coup tournoyant"),
	SkillUppercut     UMETA(DisplayName = "Technique : uppercut"),
	SkillFlurryFinish UMETA(DisplayName = "Technique : fin de rafale"),
	SkillSlam         UMETA(DisplayName = "Technique : écrasement"),
	SkillIronWave     UMETA(DisplayName = "Technique : onde de la posture"),
	SkillLotusImpact  UMETA(DisplayName = "Technique : impact du lotus"),
	SkillGatesAura    UMETA(DisplayName = "Technique : aura des portes"),
	SkillTigerBlast   UMETA(DisplayName = "Technique : souffle du tigre"),

	// Déplacement
	Footstep          UMETA(DisplayName = "Pas (marche)"),
	FootstepSprint    UMETA(DisplayName = "Pas (course)"),
	Land              UMETA(DisplayName = "Réception de saut"),
	Dodge             UMETA(DisplayName = "Esquive"),

	// Apparition des ennemis
	SpawnRise         UMETA(DisplayName = "Spawn : le sable se soulève"),
	SpawnPop          UMETA(DisplayName = "Spawn : éclatement"),

	// Tempête
	StormLocal        UMETA(DisplayName = "Tempête : sable autour du joueur"),
	StormLightning    UMETA(DisplayName = "Tempête : éclair"),

	// Ajoutés ensuite (en fin de liste pour ne pas décaler les autres)
	SpawnOrb          UMETA(DisplayName = "Spawn : vortex sous l'orbe"),
	SpawnBreakout     UMETA(DisplayName = "Spawn : la bête perce le sol"),
};

/** Un effet : un ou deux systèmes Niagara, une couleur optionnelle et une secousse de caméra. */
USTRUCT(BlueprintType)
struct FKLVFXEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	TSoftObjectPtr<UNiagaraSystem> System;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	float Scale = 1.f;

	/** Second système joué en même temps (ex : poussière + étincelles). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	TSoftObjectPtr<UNiagaraSystem> SecondarySystem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	float SecondaryScale = 1.f;

	/** Paramètre utilisateur couleur à écrire (sans "User."), ex : "Base Color". Vide = aucun. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	FName TintParameter;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	FLinearColor Tint = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX|Shake")
	TSoftClassPtr<UCameraShakeBase> Shake;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX|Shake", meta = (ClampMin = "0"))
	float ShakeScale = 1.f;

	/** Au-delà de cette distance de la caméra, pas de secousse (atténuation linéaire). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX|Shake", meta = (ClampMin = "1"))
	float ShakeRadius = 2500.f;

	/** > 0 : l'effet est accéléré puis effacé au bout de ce temps (pas de fumée qui traîne). 0 = durée naturelle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX", meta = (ClampMin = "0"))
	float MaxLifetime = 0.f;
};

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "KL VFX"))
class KENSHILIKE_API UKLVFXSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UKLVFXSettings();

	static const UKLVFXSettings* Get() { return GetDefault<UKLVFXSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Effects")
	TMap<EKLVFX, FKLVFXEntry> Effects;

	// ------------------------------------------------------------------ Coups
	/** Dégâts à partir desquels un coup joue l'effet "coup lourd". */
	UPROPERTY(Config, EditAnywhere, Category = "Hits", meta = (ClampMin = "0"))
	float HeavyHitDamage = 30.f;

	/** Matériau d'overlay posé une fraction de seconde sur un personnage touché. */
	UPROPERTY(Config, EditAnywhere, Category = "Hits")
	TSoftObjectPtr<UMaterialInterface> HitFlashMaterial;

	UPROPERTY(Config, EditAnywhere, Category = "Hits", meta = (ClampMin = "0"))
	float HitFlashDuration = 0.09f;

	/** Ralenti quand le joueur achève un ennemi. */
	UPROPERTY(Config, EditAnywhere, Category = "Hits")
	bool bKillSlowMo = true;

	UPROPERTY(Config, EditAnywhere, Category = "Hits", meta = (ClampMin = "0.01", ClampMax = "1"))
	float KillSlowMoScale = 0.25f;

	/** Durée du ralenti, en secondes réelles. */
	UPROPERTY(Config, EditAnywhere, Category = "Hits", meta = (ClampMin = "0"))
	float KillSlowMoDuration = 0.14f;

	// ------------------------------------------------------------------ Traces au sol
	/** Décal d'empreinte de pas (doit utiliser DecalLifetimeOpacity pour s'effacer). Vide = pas d'empreintes. */
	UPROPERTY(Config, EditAnywhere, Category = "Ground marks")
	TSoftObjectPtr<UMaterialInterface> FootprintMaterial;

	/** Décal de marque d'impact (cratère dans le sable) des techniques lourdes. */
	UPROPERTY(Config, EditAnywhere, Category = "Ground marks")
	TSoftObjectPtr<UMaterialInterface> CraterMaterial;

	/** Demi-taille d'une empreinte : X = longueur, Y = largeur. */
	UPROPERTY(Config, EditAnywhere, Category = "Ground marks")
	FVector2D FootprintHalfSize = FVector2D(16.f, 8.f);

	/** Durée pendant laquelle une trace reste nette, puis durée de son effacement. */
	UPROPERTY(Config, EditAnywhere, Category = "Ground marks", meta = (ClampMin = "0"))
	float GroundMarkLifetime = 14.f;

	UPROPERTY(Config, EditAnywhere, Category = "Ground marks", meta = (ClampMin = "0.1"))
	float GroundMarkFade = 6.f;

	// ------------------------------------------------------------------ Atmosphère
	/** Paramètres lus par les matériaux d'ambiance (brume de chaleur, sable à l'écran, étoiles). */
	UPROPERTY(Config, EditAnywhere, Category = "Atmosphere")
	TSoftObjectPtr<UMaterialParameterCollection> AtmosphereCollection;

	// ------------------------------------------------------------------ Divers
	/** Les effets plus loin que ça de la caméra ne sont pas joués (pas des ennemis lointains...). */
	UPROPERTY(Config, EditAnywhere, Category = "Performance", meta = (ClampMin = "0"))
	float MaxEffectDistance = 9000.f;
};
