#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KLTornado.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

/**
 * Tornade de sable décorative qui erre au loin : elle n'approche jamais le joueur.
 * Elle apparaît en fondu, se promène, puis disparaît et réapparaît ailleurs, toujours loin.
 * Si le joueur s'en approche, elle s'éloigne et se dissipe.
 */
UCLASS()
class KENSHILIKE_API AKLTornado : public AActor
{
	GENERATED_BODY()

public:
	AKLTornado();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tornado")
	TObjectPtr<UNiagaraComponent> Effect;

	UPROPERTY(EditAnywhere, Category = "Tornado")
	TSoftObjectPtr<UNiagaraSystem> TornadoSystem;

	/** La tornade reste toujours au moins à cette distance du joueur. */
	UPROPERTY(EditAnywhere, Category = "Tornado", meta = (ClampMin = "0"))
	float MinPlayerDistance = 12000.f;

	/** Elle réapparaît entre MinPlayerDistance + RespawnMargin et MaxPlayerDistance du joueur. */
	UPROPERTY(EditAnywhere, Category = "Tornado", meta = (ClampMin = "0"))
	float RespawnMargin = 4000.f;

	UPROPERTY(EditAnywhere, Category = "Tornado", meta = (ClampMin = "0"))
	float MaxPlayerDistance = 30000.f;

	/** Zone de jeu (XY) dans laquelle elle erre. */
	UPROPERTY(EditAnywhere, Category = "Tornado")
	FBox2D PlayArea = FBox2D(FVector2D(6000.f, 6000.f), FVector2D(84000.f, 84000.f));

	UPROPERTY(EditAnywhere, Category = "Tornado", meta = (ClampMin = "0"))
	float MoveSpeed = 380.f;

	UPROPERTY(EditAnywhere, Category = "Tornado", meta = (ClampMin = "0"))
	float LifeMin = 50.f;

	UPROPERTY(EditAnywhere, Category = "Tornado", meta = (ClampMin = "0"))
	float LifeMax = 110.f;

	/** Pause invisible entre deux apparitions. */
	UPROPERTY(EditAnywhere, Category = "Tornado", meta = (ClampMin = "0"))
	float RestMin = 10.f;

	UPROPERTY(EditAnywhere, Category = "Tornado", meta = (ClampMin = "0"))
	float RestMax = 40.f;

	UPROPERTY(EditAnywhere, Category = "Tornado", meta = (ClampMin = "0.1"))
	float FadeTime = 6.f;

	UPROPERTY(EditAnywhere, Category = "Tornado", meta = (ClampMin = "0.1"))
	float SizeMin = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Tornado", meta = (ClampMin = "0.1"))
	float SizeMax = 1.4f;

	// ---------- Forme en entonnoir : anneaux de sable tournants empilés autour de la colonne ----------

	/** Affiche la colonne centrale (NS_KL_Tornado). Désactivé : seuls les anneaux restent. */
	UPROPERTY(EditAnywhere, Category = "Tornado|Funnel")
	bool bShowCore = false;

	UPROPERTY(EditAnywhere, Category = "Tornado|Funnel")
	TSoftObjectPtr<UNiagaraSystem> RingSystem;

	UPROPERTY(EditAnywhere, Category = "Tornado|Funnel", meta = (ClampMin = "0", ClampMax = "24"))
	int32 RingCount = 14;

	/** Hauteur de l'entonnoir (à l'échelle 1). */
	UPROPERTY(EditAnywhere, Category = "Tornado|Funnel", meta = (ClampMin = "0"))
	float FunnelHeight = 7400.f;

	/** Échelle de l'anneau du bas et de celui du haut (rayon de base de l'anneau : 500). */
	UPROPERTY(EditAnywhere, Category = "Tornado|Funnel", meta = (ClampMin = "0.01"))
	float BottomRingScale = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Tornado|Funnel", meta = (ClampMin = "0.01"))
	float TopRingScale = 1.9f;

	/** > 1 : l'entonnoir reste fin longtemps puis s'évase en haut. */
	UPROPERTY(EditAnywhere, Category = "Tornado|Funnel", meta = (ClampMin = "0.1"))
	float FlareExponent = 1.35f;

	/** Ondulation latérale du haut de l'entonnoir (la colonne serpente). */
	UPROPERTY(EditAnywhere, Category = "Tornado|Funnel", meta = (ClampMin = "0"))
	float SwayAmplitude = 650.f;

	UPROPERTY(EditAnywhere, Category = "Tornado|Funnel", meta = (ClampMin = "0"))
	float SwaySpeed = 0.35f;

protected:
	virtual void BeginPlay() override;

private:
	enum class EPhase : uint8 { Resting, FadingIn, Alive, FadingOut };

	void ApplySystem();
	void BuildRings();
	void UpdateRings(float DeltaSeconds);
	bool PickFarLocation(FVector& Out) const;
	float GroundZ(const FVector2D& XY) const;
	void SetIntensity(float Value);
	FVector GetPlayerLocation() const;

	EPhase Phase = EPhase::Resting;
	float PhaseTime = 0.f;
	float PhaseDuration = 0.f;
	float Intensity = 0.f;
	FVector2D Heading = FVector2D(1.f, 0.f);
	float GroundTimer = 0.f;
	float TargetZ = 0.f;
	float SwayTime = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> Rings;
	TArray<float> RingT; // position relative (0 = bas, 1 = haut) de chaque anneau
};
