#include "DayNightCycle.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/PostProcessVolume.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Components/DirectionalLightComponent.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "../VFX/KLVFXSettings.h"

ADayNightCycle::ADayNightCycle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	MoonLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("MoonLight"));
	MoonLight->SetupAttachment(RootComponent);
	MoonLight->SetMobility(EComponentMobility::Movable);
	MoonLight->SetIntensity(0.f);
	MoonLight->SetLightColor(MoonColor);
	MoonLight->SetCastShadows(true);
	MoonLight->bAtmosphereSunLight = false;   // le disque est dessiné par le ciel étoilé
}

ADayNightCycle* ADayNightCycle::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) return nullptr;

	for (TActorIterator<ADayNightCycle> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void ADayNightCycle::BeginPlay()
{
	Super::BeginPlay();

	if (!SunLight)
	{
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It) { SunLight = *It; break; }
	}
	if (!SkyLight)
	{
		for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It) { SkyLight = *It; break; }
	}

	if (!Fog)
	{
		for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It) { Fog = *It; break; }
	}
	if (!PostProcess)
	{
		for (TActorIterator<APostProcessVolume> It(GetWorld()); It; ++It)
		{
			if (It->bUnbound) { PostProcess = *It; break; }
		}
	}

	if (Fog && Fog->GetComponent())
	{
		BaseFogColor = Fog->GetComponent()->FogInscatteringLuminance;
		BaseFogDirectionalColor = Fog->GetComponent()->DirectionalInscatteringLuminance;
	}
	if (PostProcess)
	{
		BaseExposureBias = PostProcess->Settings.bOverride_AutoExposureBias ? PostProcess->Settings.AutoExposureBias : 0.f;
	}

	if (SunLight && SunLight->GetLightComponent())
	{
		SunLight->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		BaseSunIntensity = SunMaxIntensity > 0.f ? SunMaxIntensity : SunLight->GetLightComponent()->Intensity;
	}
	if (SkyLight && SkyLight->GetLightComponent())
	{
		SkyLight->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		BaseSkyIntensity = SkyLight->GetLightComponent()->Intensity;
	}

	TimeOfDay = FMath::Fmod(StartHour, 24.f);
	DayNumber = 1;
	bWasDay = IsDayHour(TimeOfDay);
	UpdateLighting();

	// Si la partie commence de jour, la journée 1 "commence" maintenant.
	// (Petit délai pour laisser les autres acteurs s'abonner pendant leur BeginPlay.)
	if (bWasDay)
	{
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			OnDayStarted.Broadcast(DayNumber);
		}));
	}
}

bool ADayNightCycle::IsDayHour(float Hour) const
{
	return Hour >= SunriseHour && Hour < SunsetHour;
}

void ADayNightCycle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AdvanceHours(DeltaSeconds / FMath::Max(GetSecondsPerHour(), KINDA_SMALL_NUMBER));
}

void ADayNightCycle::AdvanceHours(float Hours)
{
	if (Hours <= 0.f) return;

	// Avance par petits pas pour ne rater aucun lever / coucher (utile si on saute 8 h d'un coup).
	while (Hours > 0.f)
	{
		const float Step = FMath::Min(Hours, 0.25f);
		Hours -= Step;

		TimeOfDay += Step;
		if (TimeOfDay >= 24.f)
		{
			TimeOfDay -= 24.f;
		}

		const bool bIsDay = IsDayHour(TimeOfDay);
		if (bIsDay != bWasDay)
		{
			bWasDay = bIsDay;
			if (bIsDay)
			{
				++DayNumber;
				OnDayStarted.Broadcast(DayNumber);
			}
			else
			{
				OnNightStarted.Broadcast(DayNumber);
			}
		}
	}

	UpdateLighting();
}

void ADayNightCycle::SetTimeOfDay(float NewHour)
{
	NewHour = FMath::Fmod(FMath::Max(NewHour, 0.f), 24.f);
	float Delta = NewHour - TimeOfDay;
	if (Delta < 0.f) Delta += 24.f;
	AdvanceHours(Delta);
}

void ADayNightCycle::UpdateLighting()
{
	// Angle du soleil : 0° au lever, 90° à midi solaire, 180° au coucher, 180-360° sous l'horizon.
	const float DayLen = FMath::Max(SunsetHour - SunriseHour, 0.1f);
	const float NightLen = FMath::Max(24.f - DayLen, 0.1f);

	float SunAngle;
	if (IsDayHour(TimeOfDay))
	{
		SunAngle = (TimeOfDay - SunriseHour) / DayLen * 180.f;
	}
	else
	{
		float SinceSunset = TimeOfDay - SunsetHour;
		if (SinceSunset < 0.f) SinceSunset += 24.f;
		SunAngle = 180.f + SinceSunset / NightLen * 180.f;
	}

	// Hauteur du soleil (0 = horizon, 1 = zénith), adoucie près de l'horizon.
	const float Elevation = FMath::Sin(FMath::DegreesToRadians(SunAngle));
	const float DayFactor = FMath::SmoothStep(-0.05f, 0.2f, Elevation);

	if (SunLight)
	{
		SunLight->SetActorRotation(FRotator(-SunAngle, SunYaw, 0.f).Quaternion());
		if (ULightComponent* Light = SunLight->GetLightComponent())
		{
			Light->SetIntensity(BaseSunIntensity * DayFactor);
		}
	}

	if (SkyLight)
	{
		if (USkyLightComponent* Sky = SkyLight->GetLightComponent())
		{
			Sky->SetIntensity(BaseSkyIntensity * FMath::Lerp(NightSkyLightScale, 1.f, DayFactor));
		}
	}

	if (Fog)
	{
		if (UExponentialHeightFogComponent* FogComp = Fog->GetComponent())
		{
			const float FogScale = FMath::Lerp(NightFogScale, 1.f, DayFactor);
			FogComp->SetFogInscatteringColor(BaseFogColor * FogScale);
			FogComp->SetDirectionalInscatteringColor(BaseFogDirectionalColor * DayFactor);
		}
	}

	// Lune : même course que le soleil, décalée d'une demi-journée (au zénith à minuit).
	const float MoonAngle = FMath::Fmod(SunAngle + 180.f, 360.f);
	MoonDir = -FRotator(-MoonAngle, SunYaw, 0.f).Vector();
	const float MoonUp = FMath::SmoothStep(-0.04f, 0.18f, static_cast<float>(MoonDir.Z));
	const float NightFactor = 1.f - DayFactor;

	if (MoonLight)
	{
		MoonLight->SetWorldRotation((-MoonDir).Rotation());
		MoonLight->SetLightColor(MoonColor);
		MoonLight->SetIntensity(MoonIntensity * MoonUp * NightFactor);
	}

	if (UMaterialParameterCollection* MPC = UKLVFXSettings::Get()->AtmosphereCollection.LoadSynchronous())
	{
		UKismetMaterialLibrary::SetVectorParameterValue(this, MPC, TEXT("MoonDir"),
			FLinearColor(MoonDir.X, MoonDir.Y, MoonDir.Z, MoonUp * NightFactor));
	}

	if (PostProcess)
	{
		PostProcess->Settings.bOverride_AutoExposureBias = true;
		PostProcess->Settings.AutoExposureBias = BaseExposureBias + FMath::Lerp(NightExposureBias, 0.f, DayFactor);
	}
}
