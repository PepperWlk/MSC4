#include "KLCreatureHabitat.h"
#include "KLCreature.h"
#include "../../NPC/TownZone.h"
#include "Components/BillboardComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

AKLCreatureHabitat::AKLCreatureHabitat()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
#if WITH_EDITORONLY_DATA
	Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite) Sprite->SetupAttachment(RootComponent);
#endif
}

void AKLCreatureHabitat::BeginPlay()
{
	Super::BeginPlay();
	if (!CreatureClass) return;

	// Les apparitions du départ sont des « réapparitions immédiates » (temps 0) : elles attendent
	// seulement que le sol de la zone soit chargé (World Partition), pas que le joueur soit loin.
	for (int32 i = 0; i < Count; ++i) PendingRespawns.Add(0.f);
	CheckRespawn();
	GetWorldTimerManager().SetTimer(RespawnTimer, this, &AKLCreatureHabitat::CheckRespawn, 3.f, true, 3.f);
}

bool AKLCreatureHabitat::SpawnOne()
{
	UWorld* World = GetWorld();
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);

	const AKLCreature* CDO = CreatureClass->GetDefaultObject<AKLCreature>();
	const float HalfHeight = CDO->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	for (int32 Try = 0; Try < 10; ++Try)
	{
		FVector Point = GetActorLocation() + FVector(FMath::VRand().GetSafeNormal2D() * FMath::FRandRange(0.f, Radius * 0.7f));
		FNavLocation NavLoc;
		if (Nav && Nav->ProjectPointToNavigation(Point, NavLoc, FVector(500.f, 500.f, 2000.f)))
		{
			Point = NavLoc.Location;
		}

		// Le sol doit exister vraiment : la navmesh est toujours là, mais pas forcément la collision
		// d'une zone que World Partition n'a pas encore chargée (la créature tomberait à travers).
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(HabitatGround), false, this);
		if (!World->LineTraceSingleByChannel(Hit, Point + FVector(0, 0, 1500.f), Point - FVector(0, 0, 3000.f), ECC_WorldStatic, Q)) continue;
		Point = Hit.ImpactPoint;
		if (ATownZone::FindTownAt(World, Point)) continue;

		const FTransform Xf(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Point + FVector(0, 0, HalfHeight + 5.f));
		AKLCreature* C = World->SpawnActorDeferred<AKLCreature>(CreatureClass, Xf, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
		if (!C) continue;
		C->SetHome(GetActorLocation(), Radius);
		UGameplayStatics::FinishSpawningActor(C, Xf);
		if (!IsValid(C)) continue;

		C->OnDestroyed.AddDynamic(this, &AKLCreatureHabitat::OnCreatureDestroyed);
		++Alive;
		return true;
	}
	return false;
}

void AKLCreatureHabitat::OnCreatureDestroyed(AActor* Destroyed)
{
	Alive = FMath::Max(0, Alive - 1);
	if (RespawnDelay > 0.f && GetWorld())
	{
		PendingRespawns.Add(GetWorld()->GetTimeSeconds() + RespawnDelay);
	}
}

void AKLCreatureHabitat::CheckRespawn()
{
	if (PendingRespawns.Num() == 0 || !CreatureClass) return;

	const float Now = GetWorld()->GetTimeSeconds();
	bool bPlayerNear = false;
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		bPlayerNear = FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) < MinPlayerDistanceForRespawn + Radius;
	}

	for (int32 i = PendingRespawns.Num() - 1; i >= 0; --i)
	{
		const bool bInitial = PendingRespawns[i] <= 0.f;
		if (Alive >= Count) { PendingRespawns.RemoveAt(i); continue; }
		if (!bInitial && (Now < PendingRespawns[i] || bPlayerNear)) continue;
		if (SpawnOne()) PendingRespawns.RemoveAt(i);
		else break; // sol pas encore chargé : on réessaiera
	}
}
