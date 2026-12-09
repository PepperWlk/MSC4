#include "KLCampfire.h"
#include "DayNightCycle.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

TArray<TWeakObjectPtr<AKLCampfire>> AKLCampfire::AllFires;

AKLCampfire::AKLCampfire()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Base"));
	Base->SetupAttachment(Root);
	Base->SetCollisionProfileName(TEXT("BlockAll"));

	Fire = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Fire"));
	Fire->SetupAttachment(Root);
	Fire->SetRelativeLocation(FVector(0.f, 0.f, 8.f));
	Fire->SetRelativeScale3D(FVector(0.6f));
	Fire->SetAutoActivate(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
	Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.25f));
	Light->SetAttenuationRadius(1600.f);
	Light->SetCastShadows(true);

	FireSystem = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/__Game/VFX/NS_KL_BarrelFire.NS_KL_BarrelFire")));
}

void AKLCampfire::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (UNiagaraSystem* Sys = FireSystem.LoadSynchronous())
	{
		if (Fire->GetAsset() != Sys) Fire->SetAsset(Sys);
	}
}

void AKLCampfire::BeginPlay()
{
	Super::BeginPlay();
	AllFires.AddUnique(this);
	Occupants.SetNum(SeatCount);
	FlickerTime = FMath::FRandRange(0.f, 50.f);

	Fire->SetVariableFloat(TEXT("Flame Scale"), 0.8f);
	Fire->SetVariableFloat(TEXT("Smoke Spawn Scale"), 0.25f);
	Fire->SetVariableFloat(TEXT("Base Light Intentsity"), 0.f); // la lumière est gérée ici

	Lit = ComputeTargetLit();
	ApplyLit();
}

void AKLCampfire::EndPlay(const EEndPlayReason::Type Reason)
{
	AllFires.Remove(this);
	Super::EndPlay(Reason);
}

float AKLCampfire::ComputeTargetLit() const
{
	if (bAlwaysLit) return 1.f;
	const ADayNightCycle* Cycle = ADayNightCycle::Get(this);
	if (!Cycle) return 1.f;

	const float H = Cycle->GetTimeOfDay();
	const float On = FMath::Fmod(Cycle->SunsetHour - MarginHours + 24.f, 24.f);
	const float Off = FMath::Fmod(Cycle->SunriseHour + MarginHours, 24.f);
	const bool bNight = On > Off ? (H >= On || H < Off) : (H >= On && H < Off);
	return bNight ? 1.f : 0.f;
}

void AKLCampfire::ApplyLit()
{
	const bool bShouldBurn = Lit > 0.05f;
	if (bShouldBurn != bFireActive)
	{
		bFireActive = bShouldBurn;
		if (bShouldBurn) Fire->Activate(true);
		else Fire->Deactivate(); // les dernières flammes finissent leur vie
	}

	// Lueur qui vacille : deux sinus désaccordés + un peu de bruit
	const float Flicker = 0.82f + 0.1f * FMath::Sin(FlickerTime * 9.3f) + 0.06f * FMath::Sin(FlickerTime * 23.7f)
		+ 0.04f * FMath::PerlinNoise1D(FlickerTime * 3.f);
	Light->SetIntensity(LightIntensity * Lit * Flicker);
	Light->SetVisibility(Lit > 0.01f);
}

void AKLCampfire::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FlickerTime += DeltaSeconds;
	// Allumage progressif (~4 s), extinction plus lente (~8 s)
	const float Target = ComputeTargetLit();
	Lit = FMath::FInterpConstantTo(Lit, Target, DeltaSeconds, Target > Lit ? 0.25f : 0.125f);
	ApplyLit();

	// Le feu s'éteint : tout le monde se lève
	if (!IsLit())
	{
		for (TWeakObjectPtr<const AActor>& O : Occupants) O.Reset();
	}
}

FVector AKLCampfire::GetSeatLocation(int32 Index) const
{
	const float Angle = 2.f * PI * (float(Index) + 0.15f) / FMath::Max(SeatCount, 1) + FMath::DegreesToRadians(GetActorRotation().Yaw);
	return GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * SeatRadius;
}

AKLCampfire* AKLCampfire::ClaimSeat(const AActor* Who, float MaxDistance, FVector& OutSeat, FRotator& OutFacing)
{
	if (!Who) return nullptr;
	ReleaseSeat(Who);

	AKLCampfire* Best = nullptr;
	float BestDist = FMath::Square(MaxDistance);
	for (const TWeakObjectPtr<AKLCampfire>& Weak : AllFires)
	{
		AKLCampfire* F = Weak.Get();
		if (!F || !F->IsLit() || F->GetWorld() != Who->GetWorld()) continue;
		const float D = FVector::DistSquared2D(F->GetActorLocation(), Who->GetActorLocation());
		if (D >= BestDist) continue;
		if (!F->Occupants.ContainsByPredicate([](const TWeakObjectPtr<const AActor>& O) { return !O.IsValid(); })) continue;
		Best = F;
		BestDist = D;
	}
	if (!Best) return nullptr;

	const int32 Free = Best->Occupants.IndexOfByPredicate([](const TWeakObjectPtr<const AActor>& O) { return !O.IsValid(); });
	Best->Occupants[Free] = Who;
	OutSeat = Best->GetSeatLocation(Free);
	OutFacing = (Best->GetActorLocation() - OutSeat).GetSafeNormal2D().Rotation();
	return Best;
}

void AKLCampfire::ReleaseSeat(const AActor* Who)
{
	for (const TWeakObjectPtr<AKLCampfire>& Weak : AllFires)
	{
		if (AKLCampfire* F = Weak.Get())
		{
			for (TWeakObjectPtr<const AActor>& O : F->Occupants)
			{
				if (O.Get() == Who) O.Reset();
			}
		}
	}
}
