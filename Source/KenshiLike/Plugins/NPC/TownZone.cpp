#include "TownZone.h"
#include "NPCBase.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "NavigationSystem.h"
#include "EngineUtils.h"
#include "Engine/World.h"

ATownZone::ATownZone()
{
	PrimaryActorTick.bCanEverTick = false;

	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	Bounds->SetBoxExtent(FVector(3000.f, 3000.f, 600.f));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetCanEverAffectNavigation(false);
	Bounds->ShapeColor = FColor(247, 141, 62);
	Bounds->SetLineThickness(8.f);
	Bounds->SetHiddenInGame(true);
	RootComponent = Bounds;
}

void ATownZone::BeginPlay()
{
	Super::BeginPlay();
	SpawnResidents();
}

bool ATownZone::IsInside(const FVector& Location) const
{
	if (!Bounds) return false;
	const FVector Local = Bounds->GetComponentTransform().InverseTransformPosition(Location);
	const FVector Ext = Bounds->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Ext.X && FMath::Abs(Local.Y) <= Ext.Y && FMath::Abs(Local.Z) <= Ext.Z;
}

ATownZone* ATownZone::FindTownAt(const UWorld* World, const FVector& Location)
{
	if (!World) return nullptr;
	for (TActorIterator<ATownZone> It(World); It; ++It)
	{
		if (It->IsInside(Location)) return *It;
	}
	return nullptr;
}

bool ATownZone::ProjectToGround(const FVector& Point, FVector& OutLocation) const
{
	const FVector Ext = Bounds->GetScaledBoxExtent();

	// 1) Sur le NavMesh si possible (les habitants pourront y marcher)
	if (const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation NavLoc;
		if (Nav->ProjectPointToNavigation(Point, NavLoc, FVector(150.f, 150.f, Ext.Z * 2.f)) && IsInside(NavLoc.Location))
		{
			OutLocation = NavLoc.Location;
			return true;
		}
	}

	// 2) Sinon : un rayon vers le sol
	FHitResult Hit;
	const FVector Top(Point.X, Point.Y, Bounds->GetComponentLocation().Z + Ext.Z);
	const FVector Bottom(Point.X, Point.Y, Bounds->GetComponentLocation().Z - Ext.Z);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TownGround), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Top, Bottom, ECC_Visibility, Params))
	{
		OutLocation = Hit.ImpactPoint;
		return true;
	}
	return false;
}

bool ATownZone::GetRandomWanderPoint(FVector& OutLocation, bool bAllowPointsOfInterest) const
{
	if (!Bounds) return false;

	// Lieu d'intérêt : un point près de lui (pas exactement dessus, pour que les gens ne s'empilent pas)
	if (bAllowPointsOfInterest && PointsOfInterest.Num() > 0 && FMath::FRand() < PointOfInterestChance)
	{
		const AActor* Poi = PointsOfInterest[FMath::RandRange(0, PointsOfInterest.Num() - 1)];
		if (Poi)
		{
			const FVector2D Offset = FMath::RandPointInCircle(250.f);
			if (ProjectToGround(Poi->GetActorLocation() + FVector(Offset, 0.f), OutLocation)) return true;
		}
	}

	const FVector Ext = Bounds->GetUnscaledBoxExtent();
	for (int32 Try = 0; Try < 12; ++Try)
	{
		const FVector Local(FMath::FRandRange(-Ext.X, Ext.X), FMath::FRandRange(-Ext.Y, Ext.Y), 0.f);
		const FVector World = Bounds->GetComponentTransform().TransformPosition(Local);
		if (ProjectToGround(World, OutLocation)) return true;
	}
	return false;
}

void ATownZone::SpawnResidents()
{
	UWorld* World = GetWorld();
	if (!World) return;

	for (const FTownResident& Resident : Residents)
	{
		if (!Resident.NPCClass) continue;
		for (int32 i = 0; i < Resident.Count; ++i)
		{
			FVector Ground;
			if (!GetRandomWanderPoint(Ground, false))
			{
				UE_LOG(LogTemp, Warning, TEXT("ATownZone %s : aucun sol trouvé pour faire apparaître un habitant"), *GetName());
				continue;
			}

			const ANPCBase* CDO = Resident.NPCClass->GetDefaultObject<ANPCBase>();
			const float HalfHeight = CDO && CDO->GetCapsuleComponent() ? CDO->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
			const FTransform SpawnTM(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Ground + FVector(0.f, 0.f, HalfHeight + 5.f));

			ANPCBase* NPC = World->SpawnActorDeferred<ANPCBase>(Resident.NPCClass, SpawnTM, this, nullptr,
				ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
			if (!NPC) continue;
			NPC->Town = this;
			NPC->FinishSpawning(SpawnTM);
		}
	}
}
