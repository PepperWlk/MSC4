#include "StormSpawner.h"
#include "SandBubble.h"
#include "../Base/EnemyBase.h"
#include "../Beasts/KLBeast.h"
#include "../Camp/BanditCamp.h"
#include "../../NPC/TownZone.h"
#include "../../World/KLInteriorSubsystem.h"
#include "Components/BoxComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "../../VFX/KLVFX.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Engine/Engine.h"

AStormSpawner::AStormSpawner()
{
	PrimaryActorTick.bCanEverTick = true;

	// Faune par défaut : chiens sauvages (Blueprint), lézards, sangliers et scorpions (C++)
	static ConstructorHelpers::FClassFinder<AActor> DogClass(TEXT("/Game/__Game/Blueprints/Enemy/Enemy/BP_EnemyAnimal"));
	auto AddType = [this](TSubclassOf<AActor> Class, float Weight, int32 PackMin, int32 PackMax)
	{
		if (!Class) return;
		FStormAnimalType& T = AnimalTypes.AddDefaulted_GetRef();
		T.AnimalClass = Class;
		T.Weight = Weight;
		T.PackMin = PackMin;
		T.PackMax = PackMax;
	};
	AddType(DogClass.Class, 1.f, 2, 3);
	AddType(AKLSandLizard::StaticClass(), 0.9f, 2, 4);
	AddType(AKLDuneBoar::StaticClass(), 0.6f, 1, 2);
	AddType(AKLGiantScorpion::StaticClass(), 0.4f, 1, 1);
}

bool AStormSpawner::IsPlayerInTown() const
{
	// Un intérieur abrité (bar, forge...) compte comme la ville : aucune bête n'arrive
	if (UKLInteriorSubsystem::IsPlayerSheltered(this)) return true;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	return Player && ATownZone::FindTownAt(GetWorld(), Player->GetActorLocation()) != nullptr;
}

bool AStormSpawner::IsForbiddenSpawnPoint(const FVector& Location) const
{
	for (TActorIterator<ATownZone> It(GetWorld()); It; ++It)
	{
		const UBoxComponent* Box = It->GetBounds();
		if (!Box) continue;
		// Distance au rectangle de la ville (0 si dedans)
		const FVector Local = Box->GetComponentTransform().InverseTransformPosition(Location);
		const FVector Ext = Box->GetUnscaledBoxExtent();
		const FVector Scale = Box->GetComponentScale();
		const float DX = FMath::Max(FMath::Abs(Local.X) - Ext.X, 0.f) * Scale.X;
		const float DY = FMath::Max(FMath::Abs(Local.Y) - Ext.Y, 0.f) * Scale.Y;
		if (FMath::Sqrt(DX * DX + DY * DY) < TownSafetyMargin) return true;
	}
	for (TActorIterator<ABanditCamp> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), Location) < It->AlertRadius + 1000.f) return true;
	}
	return false;
}

int32 AStormSpawner::CountDesertEnemies() const
{
	int32 Alive = 0;
	for (TActorIterator<AEnemyBase> It(GetWorld()); It; ++It)
	{
		if (!It->GetHomeCamp() && !It->IsDead()) ++Alive; // les bandits des camps ne comptent pas
	}
	return Alive;
}

void AStormSpawner::BeginPlay()
{
	Super::BeginPlay();

	if (!Fog)
	{
		for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It) { Fog = *It; break; }
	}
	if (Fog && Fog->GetComponent())
	{
		const UExponentialHeightFogComponent* FogComp = Fog->GetComponent();
		BaseFogDensity = FogComp->FogDensity;
		BaseSecondFogDensity = FogComp->SecondFogData.FogDensity;
		BaseVolumetricExtinction = FogComp->VolumetricFogExtinctionScale;
		BaseFogAlbedo = FLinearColor(FogComp->VolumetricFogAlbedo);
		bHasBaseFog = true;
	}

	GetWorldTimerManager().SetTimer(StormTimer, this, &AStormSpawner::StartStorm, FMath::Max(FirstStormDelay, 0.01f), false);
}

void AStormSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Rend au brouillard ses réglages (utile en PIE)
	Intensity = 0.f;
	AmbientFogScale = 1.f;
	ApplyAtmosphere();
	Super::EndPlay(EndPlayReason);
}

void AStormSpawner::ScheduleNext()
{
	const float Delay = FMath::FRandRange(StormIntervalMin, StormIntervalMax);
	GetWorldTimerManager().SetTimer(StormTimer, this, &AStormSpawner::StartStorm, FMath::Max(Delay, 0.01f), false);
}

void AStormSpawner::StartStorm()
{
	if (CountDesertEnemies() >= MaxAliveEnemies)
	{
		ScheduleNext();
		return;
	}

	bRedStorm = FMath::FRand() < RedStormChance;
	WaveSize = FMath::RandRange(EnemiesPerStormMin, EnemiesPerStormMax);
	if (bRedStorm)
	{
		WaveSize = FMath::RoundToInt(WaveSize * RedStormEnemyScale);
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor(255, 90, 50), TEXT("Une tempete rouge se leve..."));
	}
	// En ville, on est à l'abri : la tempête passe mais n'amène aucune bête
	if (IsPlayerInTown())
	{
		WaveSize = 0;
	}
	WaveRemaining = WaveSize;

	// La tempête se lève : brouillard, sable autour du joueur, éclairs
	TargetIntensity = 1.f;
	CalmAt = -1.f;
	NextLightning = GetWorld()->GetTimeSeconds() + StormFadeIn * 0.6f;

	if (APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (!LocalStorm)
		{
			LocalStorm = UKLVFX::PlayAttached(EKLVFX::StormLocal, Player->GetRootComponent(), NAME_None, FVector::ZeroVector, 1.f, false);
		}
		else
		{
			LocalStorm->Activate(true);
		}
		if (StormDustEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, StormDustEffect, Player->GetActorLocation());
		}
	}

	// Les ennemis arrivent quand la tempête est bien installée
	const float FirstSpawn = FMath::Max(StormWarningTime, StormFadeIn);
	GetWorldTimerManager().SetTimer(StormTimer, this, &AStormSpawner::SpawnTick, FMath::Max(FirstSpawn, 0.01f), false);
}

void AStormSpawner::SpawnTick()
{
	if (IsPlayerInTown())
	{
		WaveRemaining = 0; // le joueur s'est réfugié en ville : la vague s'arrête
	}
	if (WaveRemaining <= 0)
	{
		CalmAt = GetWorld()->GetTimeSeconds() + StormLinger;
		ScheduleNext();
		return;
	}

	SpawnOneGroup();
	--WaveRemaining;

	const float Interval = StormSpawnDuration / FMath::Max(WaveSize, 1);
	GetWorldTimerManager().SetTimer(StormTimer, this, &AStormSpawner::SpawnTick, FMath::Max(Interval, 0.01f), false);
}

void AStormSpawner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Now = GetWorld()->GetTimeSeconds();

	if (CalmAt > 0.f && Now >= CalmAt)
	{
		TargetIntensity = 0.f;
		CalmAt = -1.f;
	}

	const float Rate = (TargetIntensity > Intensity) ? 1.f / StormFadeIn : 1.f / StormFadeOut;
	const float Prev = Intensity;
	Intensity = FMath::FInterpConstantTo(Intensity, TargetIntensity, DeltaSeconds, Rate);

	if (Intensity != Prev || (Intensity > 0.f && Fog))
	{
		ApplyAtmosphere();
	}

	const bool bSheltered = UKLInteriorSubsystem::IsPlayerSheltered(this);

	if (LocalStorm)
	{
		// Le sable attaché au joueur ne le suit pas dans un intérieur
		LocalStorm->SetVisibility(!bSheltered);

		// NS_KL_StormLocal : le débit de sable suit l'intensité de la tempête
		LocalStorm->SetVariableFloat(TEXT("Intensity"), Intensity);
		LocalStorm->SetVariableFloat(TEXT("SpawnRate"), Intensity * 70.f);
		if (Intensity <= 0.f && TargetIntensity <= 0.f && LocalStorm->IsActive())
		{
			LocalStorm->Deactivate();
		}
	}

	if (!bSheltered && Intensity > 0.6f && TargetIntensity > 0.f && Now >= NextLightning)
	{
		SpawnLightning();
		NextLightning = Now + FMath::FRandRange(LightningIntervalMin, LightningIntervalMax) * (bRedStorm ? 0.5f : 1.f);
	}
}

void AStormSpawner::ApplyAtmosphere()
{
	if (!bHasBaseFog || !Fog) return;
	UExponentialHeightFogComponent* FogComp = Fog->GetComponent();
	if (!FogComp) return;

	// Courbe douce : la tempête "tombe" vite au début puis s'épaissit
	const float A = FMath::SmoothStep(0.f, 1.f, Intensity);
	const float StormMul = StormFogDensityMultiplier * (bRedStorm ? RedStormDensityScale : 1.f);
	// Hors tempête, l'ambiance (brume, nuit claire) règle la densité ; la tempête la recouvre
	const float Density = FMath::Lerp(AmbientFogScale, StormMul, A);
	FogComp->SetFogDensity(BaseFogDensity * Density);
	FogComp->SecondFogData.FogDensity = BaseSecondFogDensity * Density;
	FogComp->SetVolumetricFogExtinctionScale(BaseVolumetricExtinction * FMath::Lerp(1.f, StormVolumetricMultiplier, A));
	const FLinearColor Tint = bRedStorm ? RedStormFogTint : StormFogTint;
	FogComp->SetVolumetricFogAlbedo(FMath::Lerp(BaseFogAlbedo, BaseFogAlbedo * Tint, A).ToFColor(true));
	FogComp->MarkRenderStateDirty();
}

void AStormSpawner::SetAmbientFogScale(float Scale)
{
	if (FMath::IsNearlyEqual(Scale, AmbientFogScale, 0.002f)) return;
	AmbientFogScale = Scale;
	ApplyAtmosphere();
}

void AStormSpawner::SpawnLightning()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player) return;

	const float Angle = FMath::FRandRange(0.f, 2.f * PI);
	const float Dist = FMath::FRandRange(LightningRadiusMin, LightningRadiusMax);
	const FVector XY = Player->GetActorLocation() + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(StormLightning), false, Player);
	const FVector Ground = GetWorld()->LineTraceSingleByChannel(Hit, XY + FVector(0, 0, 5000.f), XY - FVector(0, 0, 5000.f), ECC_Visibility, Params)
		? Hit.ImpactPoint : XY;
	UKLVFX::Play(this, EKLVFX::StormLightning, Ground);
}

void AStormSpawner::SpawnOneGroup()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Player || !Nav) return;

	// Point au hasard dans l'anneau [SpawnRadiusMin, SpawnRadiusMax] autour du joueur, ramené sur le navmesh,
	// jamais dans / près d'une ville ni d'un camp de bandits
	const FVector Center = Player->GetActorLocation();
	FVector Location;
	bool bFound = false;
	for (int32 Try = 0; Try < 10 && !bFound; ++Try)
	{
		const float Angle = FMath::DegreesToRadians(FMath::FRandRange(0.f, 360.f));
		const float Distance = FMath::FRandRange(SpawnRadiusMin, SpawnRadiusMax);
		const FVector Point(Center.X + FMath::Cos(Angle) * Distance, Center.Y + FMath::Sin(Angle) * Distance, Center.Z);

		FNavLocation Projected;
		if (!Nav->ProjectPointToNavigation(Point, Projected, FVector(600.f, 600.f, 3000.f))) continue;
		if (IsForbiddenSpawnPoint(Projected.Location)) continue;
		Location = Projected.Location + FVector(0.f, 0.f, 95.f);
		bFound = true;
	}
	if (!bFound) return;

	// Espèce tirée au sort selon les poids
	float Total = 0.f;
	for (const FStormAnimalType& T : AnimalTypes)
	{
		if (T.AnimalClass) Total += T.Weight;
	}
	if (Total <= 0.f) return;

	float Roll = FMath::FRandRange(0.f, Total);
	for (const FStormAnimalType& T : AnimalTypes)
	{
		if (!T.AnimalClass) continue;
		Roll -= T.Weight;
		if (Roll <= 0.f)
		{
			SpawnGroup(T.AnimalClass, FMath::RandRange(T.PackMin, FMath::Max(T.PackMin, T.PackMax)), Location);
			return;
		}
	}
}

void AStormSpawner::SpawnGroup(TSubclassOf<AActor> EnemyClass, int32 Count, const FVector& Location)
{
	if (!BubbleClass) return;

	for (int32 i = 0; i < Count; ++i)
	{
		// Les membres d'un groupe sont alignés tous les 110 unités
		const FVector BubbleLocation = Location + FVector(0.f, i * 110.f, 0.f);
		const FRotator Rotation(0.f, FMath::FRandRange(0.f, 360.f), 0.f);

		// Spawn différé : la bulle doit connaître son ennemi et sa taille avant son BeginPlay
		const FTransform Transform(Rotation, BubbleLocation);
		if (ASandBubble* Bubble = GetWorld()->SpawnActorDeferred<ASandBubble>(BubbleClass, Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn))
		{
			Bubble->EnemyClass = EnemyClass;
			Bubble->BubbleRadius = FMath::FRandRange(BubbleRadiusMin, BubbleRadiusMax);
			Bubble->FinishSpawning(Transform);
		}
	}
}
