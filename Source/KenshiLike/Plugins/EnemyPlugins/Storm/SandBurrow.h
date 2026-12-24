#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SandBurrow.generated.h"

class AEnemyBase;
class AStormSpawner;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Terrier d'où une bête s'extirpe, comme un mort qui sort de terre.
 *  - tremblement : le sable vibre et se bombe, des bouffées de poussière s'échappent ;
 *  - extraction : la bête sort museau en avant, par à-coups, en grattant (elle glisse un peu entre deux efforts) ;
 *  - percée : gerbe de sable et de mottes, la bête est libre ;
 *  - le monticule s'affaisse et laisse une marque dans le sable.
 * Frapper la bête pendant qu'elle sort l'arrache du sol aussitôt.
 */
UCLASS()
class KENSHILIKE_API ASandBurrow : public AActor
{
	GENERATED_BODY()

public:
	ASandBurrow();

	virtual void Tick(float DeltaSeconds) override;

	/** Bête à faire sortir (à donner avant FinishSpawning). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Burrow")
	TSubclassOf<AActor> EnemyClass;

	/** Attente avant le premier frémissement (décale les membres d'une meute). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Burrow", meta = (ClampMin = "0"))
	float StartDelay = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Burrow", meta = (ClampMin = "0.1"))
	float RumbleTime = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Burrow", meta = (ClampMin = "0.3"))
	float EmergeTime = 1.7f;

	/** Durée d'affaissement du monticule après la percée. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Burrow", meta = (ClampMin = "0.1"))
	float SettleTime = 3.5f;

	/** Rayon du monticule. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Burrow", meta = (ClampMin = "20"))
	float MoundRadius = 105.f;

	/** Tempête à l'origine du terrier : prévenue de la bête sortie. */
	TWeakObjectPtr<AStormSpawner> Storm;

	/** false une fois la bête sortie (il ne reste que le monticule qui s'affaisse). */
	bool IsPending() const { return Phase != EPhase::Settle; }

protected:
	virtual void BeginPlay() override;

private:
	enum class EPhase : uint8 { Wait, Rumble, Emerge, Settle };

	struct FClod
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FVector Velocity = FVector::ZeroVector;
		FRotator Spin = FRotator::ZeroRotator;
		bool bLanded = false;
	};

	void SetPhase(EPhase NewPhase);
	void SpawnBeast();
	void TickEmerge(float T);
	void TickClods(float DeltaSeconds);
	void ThrowClods(int32 Count, float Speed);
	void Puff(float Scale);

	/** Tas de sable irrégulier, de hauteur 1 : son échelle Z le fait gonfler puis s'affaisser. */
	void BuildMound();
	/** Bouffée de sable au sol : taille des volutes et débit. */
	void Dust(const FVector& Location, float SpriteSize, float Rate);

	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Mound;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DrySand;
	UPROPERTY() TObjectPtr<UStaticMesh> ClodMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> SandMaterial;

	TWeakObjectPtr<AEnemyBase> Beast;
	TArray<FClod> Clods;
	FVector Ground = FVector::ZeroVector;
	FVector BeastTarget = FVector::ZeroVector;
	float BeastYaw = 0.f;
	EPhase Phase = EPhase::Wait;
	float PhaseTime = 0.f;
	float NextPuff = 0.f;
	int32 Heave = -1;
};
