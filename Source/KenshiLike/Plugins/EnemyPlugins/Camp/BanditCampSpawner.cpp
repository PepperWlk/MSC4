#include "BanditCampSpawner.h"
#include "BanditCamp.h"
#include "../../NPC/TownZone.h"
#include "../../MapGenerator.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"

ABanditCampSpawner::ABanditCampSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	CampClass = ABanditCamp::StaticClass();
}

FBox ABanditCampSpawner::ComputeMapBounds() const
{
	// La carte = l'union des quarts générés ; à défaut, le volume du navmesh
	FBox Bounds(ForceInit);
	for (TActorIterator<AMapGenerator> It(GetWorld()); It; ++It)
	{
		Bounds += It->GetComponentsBoundingBox(true);
	}
	if (!Bounds.IsValid)
	{
		for (TActorIterator<ANavMeshBoundsVolume> It(GetWorld()); It; ++It)
		{
			Bounds += It->GetComponentsBoundingBox(true);
		}
	}
	return Bounds;
}

float ABanditCampSpawner::DistanceToTown(const FVector2D& XY) const
{
	float Best = BIG_NUMBER;
	for (TActorIterator<ATownZone> It(GetWorld()); It; ++It)
	{
		const UBoxComponent* Box = It->GetBounds();
		if (!Box) continue;
		const FVector Local = Box->GetComponentTransform().InverseTransformPosition(FVector(XY, Box->GetComponentLocation().Z));
		const FVector Ext = Box->GetUnscaledBoxExtent();
		const FVector Scale = Box->GetComponentScale();
		const float DX = FMath::Max(FMath::Abs(Local.X) - Ext.X, 0.f) * Scale.X;
		const float DY = FMath::Max(FMath::Abs(Local.Y) - Ext.Y, 0.f) * Scale.Y;
		Best = FMath::Min(Best, FMath::Sqrt(DX * DX + DY * DY));
	}
	return Best;
}

bool ABanditCampSpawner::TraceGround(const FVector2D& XY, float RefZ, float& OutZ) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BanditCampSite), true, this);
	const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, FVector(XY, RefZ + 5000.f), FVector(XY, RefZ - 5000.f), Objects, Params))
	{
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

bool ABanditCampSpawner::IsValidCampSite(const FVector2D& XY, float MinBetween, FVector& OutLocation) const
{
	// Loin des villes, du joueur et des autres camps
	if (DistanceToTown(XY) < MinDistanceFromTowns) return false;
	if (bHasPlayerStart && FVector2D::Distance(XY, FVector2D(PlayerStart)) < MinDistanceFromPlayer) return false;
	for (const ABanditCamp* Camp : Camps)
	{
		if (Camp && FVector2D::Distance(XY, FVector2D(Camp->GetActorLocation())) < MinBetween) return false;
	}

	// Sur le navmesh
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav) return false;
	float CenterZ = 0.f;
	if (!TraceGround(XY, GetActorLocation().Z, CenterZ)) return false;

	FNavLocation NavLoc;
	if (!Nav->ProjectPointToNavigation(FVector(XY, CenterZ), NavLoc, FVector(150.f, 150.f, 400.f))) return false;

	// Terrain assez plat et navigable sur tout le camp
	float MinZ = CenterZ, MaxZ = CenterZ;
	for (int32 i = 0; i < 8; ++i)
	{
		const float A = i * PI / 4.f;
		const FVector2D P = XY + FVector2D(FMath::Cos(A), FMath::Sin(A)) * CampFootprint;
		float Z = 0.f;
		if (!TraceGround(P, CenterZ, Z)) return false;
		MinZ = FMath::Min(MinZ, Z);
		MaxZ = FMath::Max(MaxZ, Z);
		if (MaxZ - MinZ > MaxHeightVariation) return false;

		FNavLocation Ring;
		if (!Nav->ProjectPointToNavigation(FVector(P, Z), Ring, FVector(250.f, 250.f, 400.f))) return false;
	}

	OutLocation = NavLoc.Location;
	return true;
}

ABanditCamp* ABanditCampSpawner::SpawnCamp(const FTransform& T, int32 DecorSeed)
{
	ABanditCamp* Camp = GetWorld()->SpawnActorDeferred<ABanditCamp>(CampClass, T, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Camp) return nullptr;

	Camp->CampName = FText::FromString(FString::Printf(TEXT("Camp de bandits %d"), Camps.Num() + 1));
	Camp->DecorSeed = DecorSeed;
	Camp->FinishSpawning(T);
	Camps.Add(Camp);
#if WITH_EDITOR
	Camp->SetActorLabel(Camp->CampName.ToString());
#endif
	return Camp;
}

void ABanditCampSpawner::BeginPlay()
{
	Super::BeginPlay();
	if (!CampClass) return;

	// Emplacements figés : le monde est identique à chaque partie / boucle
	if (FixedSites.Num() > 0)
	{
		for (const FBanditCampSite& Site : FixedSites)
		{
			SpawnCamp(Site.Transform, Site.DecorSeed != 0 ? Site.DecorSeed : 1);
		}
		UE_LOG(LogTemp, Log, TEXT("[BanditCampSpawner] %d camps aux emplacements figes"), Camps.Num());
		return;
	}
	if (CampCount <= 0) return;

	// Le PlayerStart (fixe) d'abord : la position du pion peut venir d'une sauvegarde
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		PlayerStart = It->GetActorLocation();
		bHasPlayerStart = true;
		break;
	}
	if (!bHasPlayerStart)
	{
		if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			PlayerStart = Player->GetActorLocation();
			bHasPlayerStart = true;
		}
	}

	FBox Bounds = ComputeMapBounds();
	if (!Bounds.IsValid)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BanditCampSpawner] Pas de carte (MapGenerator / NavMeshBoundsVolume) : aucun camp."));
		return;
	}
	Bounds = Bounds.ExpandBy(FVector(-EdgeMargin, -EdgeMargin, 0.f));

	FRandomStream Stream(Seed != 0 ? Seed : FMath::Rand());
	float MinBetween = MinDistanceBetweenCamps;
	int32 Tries = 0;

	while (Camps.Num() < CampCount && Tries < MaxTries)
	{
		++Tries;
		const FVector2D XY(Stream.FRandRange(Bounds.Min.X, Bounds.Max.X), Stream.FRandRange(Bounds.Min.Y, Bounds.Max.Y));

		FVector Site;
		if (!IsValidCampSite(XY, MinBetween, Site))
		{
			// Carte trop petite pour ces écarts : on les réduit un peu tous les 150 essais
			if (bRelaxIfNeeded && Tries % 150 == 0) MinBetween *= 0.85f;
			continue;
		}

		const FTransform T(FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f), Site);
		const int32 DecorSeed = Stream.RandRange(1, MAX_int32 - 1);
		if (SpawnCamp(T, DecorSeed))
		{
			UE_LOG(LogTemp, Log, TEXT("[BanditCampSpawner] SITE %.1f %.1f %.1f %.2f %d"),
				Site.X, Site.Y, Site.Z, T.Rotator().Yaw, DecorSeed);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[BanditCampSpawner] %d/%d camps places en %d essais"), Camps.Num(), CampCount, Tries);
	for (const ABanditCamp* Camp : Camps)
	{
		UE_LOG(LogTemp, Log, TEXT("[BanditCampSpawner]   %s : %s"), *Camp->CampName.ToString(), *Camp->GetActorLocation().ToCompactString());
	}
}
