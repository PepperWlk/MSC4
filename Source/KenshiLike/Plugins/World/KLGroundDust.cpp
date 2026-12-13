#include "KLGroundDust.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "../EnemyPlugins/Storm/StormSpawner.h"
#include "KLInteriorSubsystem.h"

AKLGroundDust::AKLGroundDust()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;

	Dust = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Dust"));
	RootComponent = Dust;
	Dust->SetAutoActivate(false);
	Dust->SetUsingAbsoluteRotation(true);
	Dust->SetUsingAbsoluteScale(true);

	DustSystem = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/__Game/VFX/NS_KL_GroundDust.NS_KL_GroundDust")));
}

void AKLGroundDust::BeginPlay()
{
	Super::BeginPlay();

	for (TActorIterator<AStormSpawner> It(GetWorld()); It; ++It) { Storm = *It; break; }

	if (UNiagaraSystem* Sys = DustSystem.LoadSynchronous())
	{
		Dust->SetAsset(Sys);
		Dust->Activate(true);
	}
}

void AKLGroundDust::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Dans un intérieur abrité : pas de sable qui vole
	const bool bSheltered = UKLInteriorSubsystem::IsPlayerSheltered(this);
	if (bSheltered == Dust->IsVisible()) // l'état vient de changer
	{
		Dust->SetVisibility(!bSheltered);
		if (bSheltered) Dust->Deactivate(); else Dust->Activate(true);
		LastRate = -1.f;
		LastAlpha = -1.f;
	}
	if (bSheltered) return;

	// La zone d'apparition suit les pieds du joueur, décalée face au vent
	if (const ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0))
	{
		FVector Feet = Player->GetActorLocation();
		if (const UCapsuleComponent* Capsule = Player->GetCapsuleComponent())
		{
			Feet.Z -= Capsule->GetScaledCapsuleHalfHeight();
		}
		const FVector Upwind = -WindDirection.GetSafeNormal2D() * UpwindOffset;
		SetActorLocation(Feet + Upwind + FVector(0.f, 0.f, HeightOffset));
	}

	// Plus de poussière, plus opaque, pendant une tempête
	const float StormAmount = Storm.IsValid() ? FMath::Clamp(Storm->GetStormIntensity(), 0.f, 1.f) : 0.f;
	const float Rate = BaseSpawnRate * (1.f + StormSpawnBoost * StormAmount);
	const float Alpha = DustColor.A + StormAlphaBoost * StormAmount;

	if (!FMath::IsNearlyEqual(Rate, LastRate, 0.5f))
	{
		LastRate = Rate;
		Dust->SetVariableFloat(TEXT("SpawnRate"), Rate);
	}
	if (!FMath::IsNearlyEqual(Alpha, LastAlpha, 0.002f))
	{
		LastAlpha = Alpha;
		FLinearColor C = DustColor;
		C.A = Alpha;
		Dust->SetVariableLinearColor(TEXT("Smoke Color"), C);
	}
}
