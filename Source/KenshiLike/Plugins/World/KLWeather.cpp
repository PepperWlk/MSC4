#include "KLWeather.h"
#include "DayNightCycle.h"
#include "../EnemyPlugins/Storm/StormSpawner.h"
#include "../VFX/KLVFX.h"
#include "EngineUtils.h"
#include "Engine/World.h"

namespace
{
	float Bell(float Hour, float Peak, float Width)
	{
		// Distance horaire en tenant compte du passage de minuit
		float D = FMath::Abs(Hour - Peak);
		D = FMath::Min(D, 24.f - D);
		return FMath::Exp(-FMath::Square(D / Width));
	}
}

AKLWeather::AKLWeather()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AKLWeather::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<AStormSpawner> It(GetWorld()); It; ++It) { Storm = *It; break; }
	Push();
}

void AKLWeather::EndPlay(const EEndPlayReason::Type Reason)
{
	if (AStormSpawner* S = Storm.Get()) S->SetAmbientFogScale(1.f);
	Super::EndPlay(Reason);
}

void AKLWeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Push();
}

void AKLWeather::Push()
{
	if (!Cycle.IsValid()) Cycle = ADayNightCycle::Get(this);
	const ADayNightCycle* C = Cycle.Get();
	const float Hour = C ? C->GetTimeOfDay() : 12.f;

	// Part de jour : 1 en plein jour, 0 en pleine nuit, transitions douces autour du lever / coucher
	float Day = 1.f;
	if (C)
	{
		const float Rise = FMath::SmoothStep(C->SunriseHour - 0.75f, C->SunriseHour + 1.f, Hour);
		const float Set = 1.f - FMath::SmoothStep(C->SunsetHour - 1.f, C->SunsetHour + 0.75f, Hour);
		Day = FMath::Clamp(Rise * Set, 0.f, 1.f);
	}
	Night = 1.f - Day;

	// Un tirage par jour pour la brume du matin
	const int32 DayNumber = C ? C->GetDayNumber() : 1;
	if (DayNumber != MistDay)
	{
		MistDay = DayNumber;
		bMistToday = FMath::FRand() < MorningMistChance;
	}
	const float Mist = bMistToday ? Bell(Hour, MistPeakHour, MistWidthHours) : 0.f;

	const AStormSpawner* S = Storm.Get();
	const float StormAmount = S ? S->GetStormIntensity() : 0.f;
	StormRed = FMath::FInterpTo(StormRed, (S && S->IsRedStorm()) ? 1.f : 0.f, GetWorld()->GetDeltaSeconds(), 1.5f);

	const float Heat = Day * Bell(Hour, HeatPeakHour, HeatWidthHours) * (1.f - StormAmount);

	if (AStormSpawner* SW = Storm.Get())
	{
		const float FogScale = FMath::Lerp(1.f, MistFogScale, Mist) * FMath::Lerp(1.f, NightFogScale, Night);
		SW->SetAmbientFogScale(FogScale);
	}

	UKLVFX::SetAtmosphereParam(this, TEXT("HeatHaze"), Heat);
	UKLVFX::SetAtmosphereParam(this, TEXT("Mist"), Mist);
	UKLVFX::SetAtmosphereParam(this, TEXT("Night"), Night);
	UKLVFX::SetAtmosphereParam(this, TEXT("StormSand"), StormAmount);
	UKLVFX::SetAtmosphereParam(this, TEXT("StormRed"), StormRed);
}
