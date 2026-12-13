#include "EnemySpawner.h"
#include "Base/EnemyBase.h"
#include "../VFX/KLVFX.h"
#include "../World/DayNightCycle.h"
#include "../NPC/TownZone.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "Engine/World.h"

AEnemySpawner::AEnemySpawner()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AEnemySpawner::BeginPlay()
{
	Super::BeginPlay();

	DayNight = ADayNightCycle::Get(this);
	if (!DayNight)
	{
		// Pas de cycle jour / nuit dans le niveau : on en crée un avec les réglages par défaut.
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		DayNight = GetWorld()->SpawnActor<ADayNightCycle>(ADayNightCycle::StaticClass(), FTransform::Identity, Params);
	}

	if (DayNight)
	{
		DayNight->OnDayStarted.AddDynamic(this, &AEnemySpawner::OnDayStarted);
	}

	GetWorldTimerManager().SetTimer(CheckTimer, this, &AEnemySpawner::CheckPendingWave, 0.5f, true);
}

void AEnemySpawner::OnDayStarted(int32 DayNumber)
{
	if (!DayNight) return;
	if (bFirstDayIsCalm && DayNumber <= 1) return;

	// Heure aléatoire pendant la journée, en gardant une marge après le lever et avant le coucher.
	const float Earliest = DayNight->SunriseHour + WaveMarginAfterSunrise;
	const float Latest = FMath::Max(Earliest, DayNight->SunsetHour - WaveMarginBeforeSunset);
	// Si la journée a déjà commencé (ex : partie lancée à 8 h), on ne programme pas dans le passé.
	const float From = FMath::Max(Earliest, DayNight->GetTimeOfDay());

	PendingWaveHour = FMath::FRandRange(From, FMath::Max(From, Latest));
	PendingWaveDay = DayNumber;

	UE_LOG(LogTemp, Log, TEXT("[EnemySpawner] Jour %d : vague prevue a %.1f h"), DayNumber, PendingWaveHour);
}

void AEnemySpawner::ForceNextWave()
{
	if (!GetWorld() || !GetWorld()->IsGameWorld()) return;
	PendingWaveHour = 0.f;
	PendingWaveDay = DayNight ? DayNight->GetDayNumber() : 0;
	NextRetryTime = 0.f;
	CheckPendingWave();
}

void AEnemySpawner::CheckPendingWave()
{
	if (PendingWaveHour < 0.f || !DayNight) return;

	const bool bTimeReached =
		DayNight->GetDayNumber() > PendingWaveDay ||
		DayNight->GetTimeOfDay() >= PendingWaveHour;
	if (!bTimeReached) return;

	if (GetWorld()->GetTimeSeconds() < NextRetryTime) return;

	if (SpawnWave())
	{
		PendingWaveHour = -1.f;
	}
	else
	{
		// Aucun point invisible pour l'instant (ou trop d'ennemis) : on réessaie bientôt
		NextRetryTime = GetWorld()->GetTimeSeconds() + RetryDelay;
	}
}

int32 AEnemySpawner::ComputeWaveSize(int32 Wave) const
{
	return FMath::Clamp(FirstWaveSize + (Wave - 1) * EnemiesAddedPerWave, 1, MaxWaveSize);
}

bool AEnemySpawner::SpawnWave()
{
	if (!MeleeEnemyClass && !RangedEnemyClass) return true; // rien à faire apparaître : on abandonne la vague

	if (AliveEnemies >= MaxAliveEnemies) return false;

	// Pas d'ennemis tant que le joueur est en ville : la vague attend qu'il en sorte
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (ATownZone::FindTownAt(GetWorld(), Player->GetActorLocation())) return false;
	}

	FVector Center;
	if (!FindSpawnCenter(Center)) return false;

	const int32 Wave = WaveNumber + 1;
	const int32 WaveSize = FMath::Min(ComputeWaveSize(Wave), MaxAliveEnemies - AliveEnemies);
	const float WaveRangedRatio = (Wave >= RangedUnlockWave) ? RangedRatio : 0.f;

	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	int32 Spawned = 0;

	for (int32 i = 0; i < WaveSize; ++i)
	{
		TSubclassOf<AEnemyBase> ClassToSpawn =
			(FMath::FRand() < WaveRangedRatio) ? RangedEnemyClass : MeleeEnemyClass;
		if (!ClassToSpawn) ClassToSpawn = RangedEnemyClass ? RangedEnemyClass : MeleeEnemyClass;

		// Position de l'ennemi autour du centre : elle doit AUSSI être invisible
		bool bFound = false;
		FVector SpawnPos = Center;
		for (int32 Try = 0; Try < 6 && !bFound; ++Try)
		{
			FNavLocation Loc;
			if (Nav && Nav->GetRandomReachablePointInRadius(Center, GroupRadius, Loc))
			{
				SpawnPos = Loc.Location;
			}
			bFound = !bSpawnInvisible || IsLocationHiddenFromPlayer(SpawnPos);
		}
		if (!bFound) continue; // on saute cet ennemi plutôt que de le faire apparaître à l'écran

		SpawnPos.Z += 100.f; // marge pour la capsule
		const FRotator Rot(0.f, FMath::FRandRange(0.f, 360.f), 0.f);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;

		if (AEnemyBase* Enemy = GetWorld()->SpawnActor<AEnemyBase>(ClassToSpawn, SpawnPos, Rot, Params))
		{
			++AliveEnemies;
			++Spawned;
			UKLVFX::Play(this, EKLVFX::SpawnPop, SpawnPos - FVector(0.f, 0.f, 60.f), FRotator::ZeroRotator, 0.8f, false);
			Enemy->OnDestroyed.AddDynamic(this, &AEnemySpawner::OnEnemyDestroyed);
		}
	}

	if (Spawned == 0) return false;

	WaveNumber = Wave;
	OnWaveStarted.Broadcast(WaveNumber, Spawned);

	UE_LOG(LogTemp, Log, TEXT("[EnemySpawner] Vague %d : %d ennemis"), WaveNumber, Spawned);
	if (bShowWaveMessage && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 4.f, FColor(255, 120, 60),
			FString::Printf(TEXT("Vague %d : %d ennemis approchent !"), WaveNumber, Spawned));
	}
	return true;
}

bool AEnemySpawner::FindSpawnCenter(FVector& OutCenter) const
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player) return false;

	// "Le chemin du joueur" = sa direction de déplacement, sinon là où il regarde
	FVector Dir = Player->GetVelocity().GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = Player->GetActorForwardVector().GetSafeNormal2D();
	}

	// 1) Priorité : le cône devant le joueur
	if (TryFindPoint(Player->GetActorLocation(), Dir, SpawnConeHalfAngle, OutCenter))
	{
		return true;
	}

	// 2) Repli : tout autour du joueur (dans son dos, par exemple)
	if (bSpawnInvisible && bAllowSpawnAroundPlayer)
	{
		return TryFindPoint(Player->GetActorLocation(), Dir, 180.f, OutCenter);
	}

	return false;
}

bool AEnemySpawner::TryFindPoint(const FVector& PlayerLoc, const FVector& Dir, float HalfAngle, FVector& OutPoint) const
{
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!Nav) return false;

	for (int32 Try = 0; Try < MaxPositionTries; ++Try)
	{
		const float Angle = FMath::FRandRange(-HalfAngle, HalfAngle);
		const float Dist = FMath::FRandRange(MinSpawnDistance, MaxSpawnDistance);
		const FVector Candidate = PlayerLoc + Dir.RotateAngleAxis(Angle, FVector::UpVector) * Dist;

		FNavLocation NavLoc;
		if (!Nav->ProjectPointToNavigation(Candidate, NavLoc, FVector(500.f, 500.f, 500.f)))
		{
			continue;
		}

		if (bSpawnInvisible && !IsLocationHiddenFromPlayer(NavLoc.Location))
		{
			continue;
		}

		OutPoint = NavLoc.Location;
		return true;
	}
	return false;
}

bool AEnemySpawner::IsLocationHiddenFromPlayer(const FVector& Location) const
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerCameraManager) return true;

	FVector CamLoc;
	FRotator CamRot;
	PC->GetPlayerViewPoint(CamLoc, CamRot);

	// --- Test 1 : hors du champ de vision (cône FOV + marge) ---
	const FVector ToHead = (Location + FVector(0.f, 0.f, 170.f)) - CamLoc;
	const float CosAngle = FVector::DotProduct(CamRot.Vector(), ToHead.GetSafeNormal());
	const float HalfFovRad = FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f + ViewMarginDegrees);
	if (CosAngle < FMath::Cos(HalfFovRad))
	{
		return true; // derrière / sur le côté : le joueur ne le voit pas
	}

	// --- Test 2 : dans le champ de vision mais masqué par un obstacle ---
	// On trace vers les pieds ET la tête : caché seulement si les deux sont bloqués.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SpawnVisibility), false);
	Params.AddIgnoredActor(PC->GetPawn());

	FHitResult Hit;
	const bool bFeetBlocked = GetWorld()->LineTraceSingleByChannel(
		Hit, CamLoc, Location + FVector(0.f, 0.f, 30.f), ECC_Visibility, Params);
	const bool bHeadBlocked = GetWorld()->LineTraceSingleByChannel(
		Hit, CamLoc, Location + FVector(0.f, 0.f, 170.f), ECC_Visibility, Params);

	return bFeetBlocked && bHeadBlocked;
}

void AEnemySpawner::OnEnemyDestroyed(AActor* DestroyedActor)
{
	AliveEnemies = FMath::Max(0, AliveEnemies - 1);
}