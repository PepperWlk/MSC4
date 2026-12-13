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
#include "Components/SkyAtmosphereComponent.h"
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
	// La lune éclaire aussi l'atmosphère (ciel bleu nuit), mais son disque est dessiné par le ciel étoilé
	MoonLight->bAtmosphereSunLight = true;
	MoonLight->AtmosphereSunLightIndex = 1;
	MoonLight->AtmosphereSunDiskColorScale = FLinearColor::Black;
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

	if (!Atmosphere)
	{
		for (TActorIterator<ASkyAtmosphere> It(GetWorld()); It; ++It) { Atmosphere = *It; break; }
	}
	if (Atmosphere && Atmosphere->GetComponent())
	{
		BaseSkyLuminance = Atmosphere->GetComponent()->SkyLuminanceFactor;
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

	auto Smooth = [](float A, float B, float X) { return FMath::SmoothStep(A, B, X); };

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

	// Lune : même course que le soleil, mais elle se lève un peu avant le coucher et se couche
	// un peu après le lever, pour qu'il n'y ait jamais de moment sans aucune source.
	const float Overlap = FMath::Clamp(MoonOverlapHours, 0.f, DayLen * 0.4f);
	const float MoonSpan = NightLen + 2.f * Overlap;
	float SinceMoonrise = TimeOfDay - (SunsetHour - Overlap);
	SinceMoonrise = FMath::Fmod(SinceMoonrise + 48.f, 24.f);
	const float MoonAngle = SinceMoonrise <= MoonSpan
		? SinceMoonrise / MoonSpan * 180.f
		: 180.f + (SinceMoonrise - MoonSpan) / FMath::Max(24.f - MoonSpan, 0.1f) * 180.f;
	MoonDir = -FRotator(-MoonAngle, SunYaw, 0.f).Vector();

	// ---------- Facteurs d'ambiance ----------
	const float SunEl = FMath::Sin(FMath::DegreesToRadians(SunAngle));      // -1..1
	const float DayFactor = Smooth(-0.03f, 0.22f, SunEl);                      // soleil qui éclaire
	const float NightFactor = 1.f - DayFactor;
	const float Golden = DayFactor * (1.f - Smooth(0.05f, 0.4f, SunEl));       // soleil rasant
	const float Twilight = Smooth(-0.3f, -0.02f, SunEl) * NightFactor;         // juste sous l'horizon
	const float MoonUp = Smooth(-0.02f, 0.2f, static_cast<float>(MoonDir.Z));
	const float Moonlit = MoonUp * NightFactor;

	// ---------- Soleil : blanc brûlant à midi, orange profond au ras de l'horizon ----------
	if (SunLight)
	{
		SunLight->SetActorRotation(FRotator(-SunAngle, SunYaw, 0.f).Quaternion());
		if (ULightComponent* Light = SunLight->GetLightComponent())
		{
			Light->SetIntensity(BaseSunIntensity * DayFactor);
			if (UDirectionalLightComponent* Dir = Cast<UDirectionalLightComponent>(Light))
			{
				Dir->SetForwardShadingPriority(DayFactor > 0.5f ? 1 : 0);
			}
			Light->SetUseTemperature(true);
			Light->SetTemperature(FMath::Lerp(SunNoonTemperature, SunGoldenTemperature, 1.f - Smooth(0.f, 0.45f, SunEl)));
		}
	}

	// ---------- Lune : lumière froide ----------
	if (MoonLight)
	{
		MoonLight->SetWorldRotation((-MoonDir).Rotation());
		MoonLight->SetLightColor(MoonColor);
		MoonLight->SetIntensity(MoonIntensity * Moonlit);
		MoonLight->SetVolumetricScatteringIntensity(0.4f);
		// Lumière principale (brouillard volumétrique, translucides) : le soleil le jour, la lune la nuit
		MoonLight->SetForwardShadingPriority(DayFactor > 0.5f ? 0 : 1);
	}

	if (UMaterialParameterCollection* MPC = UKLVFXSettings::Get()->AtmosphereCollection.LoadSynchronous())
	{
		UKismetMaterialLibrary::SetVectorParameterValue(this, MPC, TEXT("MoonDir"),
			FLinearColor(MoonDir.X, MoonDir.Y, MoonDir.Z, Moonlit));
	}

	// ---------- Ciel : bleu nuit éclairé par la lune ----------
	if (Atmosphere)
	{
		if (USkyAtmosphereComponent* Atm = Atmosphere->GetComponent())
		{
			Atm->SetSkyLuminanceFactor(FMath::Lerp(NightSkyLuminance, BaseSkyLuminance, DayFactor));
		}
	}

	if (SkyLight)
	{
		if (USkyLightComponent* Sky = SkyLight->GetLightComponent())
		{
			Sky->SetIntensity(BaseSkyIntensity * FMath::Lerp(NightSkyLightScale, 1.f, DayFactor));
			Sky->SetLightColor(FMath::Lerp(NightSkyLightTint, FLinearColor::White, DayFactor));
		}
	}

	// ---------- Brouillard : brume beige le jour, orange à l'heure dorée, mauve au crépuscule, bleu la nuit ----------
	if (Fog)
	{
		if (UExponentialHeightFogComponent* FogComp = Fog->GetComponent())
		{
			const FLinearColor NightCol = FMath::Lerp(FogNightColor, FogTwilightColor, Twilight);
			const FLinearColor DayCol = FMath::Lerp(BaseFogColor, FogGoldenColor, Golden);
			FogComp->SetFogInscatteringColor(FMath::Lerp(NightCol, DayCol, DayFactor));
			FogComp->SetDirectionalInscatteringColor(BaseFogDirectionalColor * DayFactor * (1.f + 1.5f * Golden));
		}
	}

	// ---------- Exposition : l'oeil s'adapte à la lumière qui arrive au sol ----------
	// Éclairement d'un sol plat par le soleil et la lune, comparé à celui de l'astre au zénith.
	const float SunGround = BaseSunIntensity * DayFactor * FMath::Max(SunEl, 0.02f);
	const float MoonGround = MoonIntensity * Moonlit * FMath::Max(static_cast<float>(MoonDir.Z), 0.02f);
	const float RefGround = FMath::Max(FMath::Lerp(MoonIntensity, BaseSunIntensity, DayFactor), 0.01f);
	const float Ground = FMath::Max(SunGround + MoonGround, RefGround * 0.02f);
	const float Adapt = FMath::Clamp(ExposureAdaptation * FMath::Log2(RefGround / Ground), 0.f, MaxExposureBoost);
	const float Bias = Adapt + NightExposureBias * NightFactor;

	if (PostProcess)
	{
		FPostProcessSettings& S = PostProcess->Settings;
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = BaseExposureBias + Bias;

		if (bDriveColorGrading)
		{
			// Étalonnage "désert de cinéma" : ombres froides, hautes lumières chaudes ; nuit bleue et désaturée
			const float N = NightFactor;
			S.bOverride_ColorSaturation = true;
			S.ColorSaturation = FVector4(1.f, 1.f, 1.f, FMath::Lerp(0.9f, 0.85f, N));
			S.bOverride_ColorContrast = true;
			S.ColorContrast = FVector4(1.f, 1.f, 1.f, FMath::Lerp(1.1f, 1.05f, N));
			S.bOverride_ColorGain = true;
			const FVector4 DayGain(1.f + 0.05f * Golden, 1.f - 0.01f * Golden, 1.f - 0.08f * Golden, 1.f);
			const FVector4 NightGain(0.74f, 0.92f, 1.28f, 1.f);
			S.ColorGain = DayGain + (NightGain - DayGain) * N;
			S.bOverride_ColorGammaShadows = true;
			S.ColorGammaShadows = FVector4(FMath::Lerp(0.97f, 0.93f, N), 1.f, FMath::Lerp(1.05f, 1.1f, N), 1.f);
			S.bOverride_ColorGainHighlights = true;
			S.ColorGainHighlights = FVector4(FMath::Lerp(1.05f, 0.96f, N), 1.f, FMath::Lerp(0.93f, 1.04f, N), 1.f);
			S.bOverride_VignetteIntensity = true;
			S.VignetteIntensity = FMath::Lerp(0.45f, 0.6f, N);
		}
	}
}
