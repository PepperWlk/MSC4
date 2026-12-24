#include "BanditCamp.h"
#include "../Base/EnemyBase.h"
#include "../../NPC/TownZone.h"
#include "../../World/KLCampfire.h"
#include "../../World/KLLoopSubsystem.h"
#include "../../VFX/KLVFX.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	FVector2D Dir2D(float YawDeg)
	{
		const float R = FMath::DegreesToRadians(YawDeg);
		return FVector2D(FMath::Cos(R), FMath::Sin(R));
	}
}

ABanditCamp::ABanditCamp()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// Habitants par défaut : 2 cogneurs, 2 pillardes, 2 tireurs
	static ConstructorHelpers::FClassFinder<AEnemyBase> MeleeClass(TEXT("/Game/__Game/Blueprints/Enemy/Enemy/BP_EnemyMelee"));
	static ConstructorHelpers::FClassFinder<AEnemyBase> RangedClass(TEXT("/Game/__Game/Blueprints/Enemy/Enemy/BP_EnemyRange"));
	static ConstructorHelpers::FClassFinder<AEnemyBase> RaiderClass(TEXT("/Game/__Game/Blueprints/Enemy/Enemy/BP_EnemyRaider"));
	auto AddMember = [this](TSubclassOf<AEnemyBase> Class, int32 Count)
	{
		if (!Class) return;
		FBanditCampMember& M = Members.AddDefaulted_GetRef();
		M.EnemyClass = Class;
		M.Count = Count;
	};
	AddMember(MeleeClass.Class, 2);
	AddMember(RaiderClass.Class, 2);
	AddMember(RangedClass.Class, 2);

	// Décor par défaut
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Cloth(TEXT("/Game/Fab/JustBStudios/PostApo/Materials/MI_Cloths.MI_Cloths"));
	TentMesh = Cone.Object;
	PoleMesh = Cylinder.Object;
	TentMaterial = Cloth.Object;

	auto Load = [](const TCHAR* Name) -> UStaticMesh*
	{
		ConstructorHelpers::FObjectFinder<UStaticMesh> Finder(*FString::Printf(TEXT("/Game/Fab/JustBStudios/PostApo/Meshes/%s.%s"), Name, Name));
		return Finder.Object;
	};
	auto LoadInto = [&Load](TArray<TObjectPtr<UStaticMesh>>& Out, std::initializer_list<const TCHAR*> Names)
	{
		for (const TCHAR* N : Names) if (UStaticMesh* M = Load(N)) Out.Add(M);
	};

	LoadInto(BedrollMeshes, { TEXT("SM_Cloth_01"), TEXT("SM_Cloth_02") });
	LoadInto(CrateMeshes, { TEXT("SM_PaletteBoxes_01"), TEXT("SM_PaletteBoxes_02"), TEXT("SM_Box_01"), TEXT("SM_Box_02"), TEXT("SM_Box_03"), TEXT("SM_Box_04") });
	LoadInto(WallMeshes, { TEXT("SM_MetalPlate_01"), TEXT("SM_MetalPlate_02"), TEXT("SM_MetalPlate_03"), TEXT("SM_MetalPlate_04"), TEXT("SM_MetalPlate_05") });
	LoadInto(VehicleMeshes, { TEXT("SM_Trailer"), TEXT("SM_Car") });
	LoadInto(ClutterMeshes, { TEXT("SM_Rubbish_01"), TEXT("SM_Rubbish_02"), TEXT("SM_Rubbish_03"), TEXT("SM_Wheel"), TEXT("SM_Planks_01"), TEXT("SM_Rubbish_Bin") });
	BarrelMesh = Load(TEXT("SM_Barrel"));
	BarrierMesh = Load(TEXT("SM_ConcreteBarrier"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Logs(TEXT("/Game/Fab/NiagaraExamples/Gallery/StaticMesh/SM_FireplaceLogs.SM_FireplaceLogs"));
	FireLogsMesh = Logs.Object;
}

// =====================================================================================
//  Lancement
// =====================================================================================

void ABanditCamp::BeginPlay()
{
	Super::BeginPlay();

	if (bBuildDecor)
	{
		BuildDecor();
	}
	SpawnMembers();

	UE_LOG(LogTemp, Log, TEXT("[BanditCamp] %s pret en %s (%d bandits)"), *CampName.ToString(), *GetActorLocation().ToCompactString(), Alive.Num());
}

void ABanditCamp::EndPlay(const EEndPlayReason::Type Reason)
{
	if (AKLCampfire* Fire = Campfire.Get())
	{
		Fire->Destroy();
	}
	Super::EndPlay(Reason);
}

float ABanditCamp::GroundZ(const FVector2D& XY) const
{
	const float Z = GetActorLocation().Z;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BanditCampGround), true, this);
	if (Campfire.IsValid()) Params.AddIgnoredActor(Campfire.Get());
	const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, FVector(XY, Z + 2500.f), FVector(XY, Z - 4000.f), Objects, Params))
	{
		return Hit.ImpactPoint.Z;
	}
	return Z;
}

bool ABanditCamp::ProjectToNav(const FVector& Point, FVector& Out, float Extent) const
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Loc;
	if (Nav && Nav->ProjectPointToNavigation(Point, Loc, FVector(Extent, Extent, 1500.f)))
	{
		Out = Loc.Location;
		return true;
	}
	return false;
}

UStaticMeshComponent* ABanditCamp::AddProp(UStaticMesh* Mesh, const FVector2D& Offset, float Yaw, const FVector& Scale,
	float ZOffset, UMaterialInterface* Material, bool bCollision)
{
	if (!Mesh) return nullptr;

	const FVector2D XY = FVector2D(GetActorLocation()) + Offset;
	// Pose le bas du maillage sur le sol
	const FBoxSphereBounds B = Mesh->GetBounds();
	const float Bottom = (B.Origin.Z - B.BoxExtent.Z) * Scale.Z;
	const FVector Location(XY, GroundZ(XY) - Bottom + ZOffset);

	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, NAME_None);
	Part->SetupAttachment(Root);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetStaticMesh(Mesh);
	Part->SetWorldLocationAndRotation(Location, FRotator(0.f, Yaw, 0.f));
	Part->SetWorldScale3D(Scale);
	if (Material) Part->SetMaterial(0, Material);
	if (bCollision)
	{
		Part->SetCollisionProfileName(TEXT("BlockAll"));
	}
	else
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	// Le navmesh du niveau est statique : le décor posé en jeu ne le modifie pas
	Part->SetCanEverAffectNavigation(false);
	Part->RegisterComponent();
	DecorParts.Add(Part);
	return Part;
}

void ABanditCamp::AddSpot(const FVector2D& Offset, float FacingYaw, EBanditActivity Activity)
{
	FVector Loc;
	const FVector2D XY = FVector2D(GetActorLocation()) + Offset;
	if (!ProjectToNav(FVector(XY, GroundZ(XY)), Loc, 250.f)) return;

	FBanditCampSpot& Spot = Spots.AddDefaulted_GetRef();
	Spot.Location = Loc;
	Spot.Facing = FRotator(0.f, FacingYaw, 0.f);
	Spot.Activity = Activity;
}

void ABanditCamp::BuildDecor()
{
	FRandomStream Stream(DecorSeed != 0 ? DecorSeed : FMath::Rand());
	auto Pick = [&Stream](const TArray<TObjectPtr<UStaticMesh>>& List) -> UStaticMesh*
	{
		return List.Num() > 0 ? List[Stream.RandRange(0, List.Num() - 1)].Get() : nullptr;
	};

	// Les déchets épars restent petits (pas de rocher géant au milieu du camp)
	TArray<TObjectPtr<UStaticMesh>> SmallClutter;
	for (UStaticMesh* M : ClutterMeshes)
	{
		if (M && M->GetBounds().SphereRadius < 220.f) SmallClutter.Add(M);
	}

	const float Base = Stream.FRandRange(0.f, 360.f);
	const int32 TentCount = Stream.RandRange(3, 4);
	const float Gap = 360.f / TentCount;

	// ---------- Feu de camp au centre (s'allume la nuit, les bandits s'assoient autour) ----------
	{
		const FVector2D C(GetActorLocation());
		const FTransform FireTransform(FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f), FVector(C, GroundZ(C)));
		if (AKLCampfire* Fire = GetWorld()->SpawnActorDeferred<AKLCampfire>(AKLCampfire::StaticClass(), FireTransform, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Fire->SeatCount = 6;
			Fire->SeatRadius = 240.f;
			if (Fire->Base && FireLogsMesh) Fire->Base->SetStaticMesh(FireLogsMesh);
			Fire->FinishSpawning(FireTransform);
			Campfire = Fire;
		}
		// Quelques caisses-sièges autour du feu
		for (int32 i = 0; i < 3; ++i)
		{
			const float A = Base + 40.f + i * 120.f;
			AddProp(Pick(CrateMeshes), Dir2D(A) * 330.f, A + 90.f, FVector(0.8f));
		}
	}

	// ---------- Tentes en cercle, couchage devant chacune ----------
	for (int32 t = 0; t < TentCount; ++t)
	{
		const float A = Base + t * Gap + Stream.FRandRange(-10.f, 10.f);
		const float R = Stream.FRandRange(700.f, 800.f);
		const FVector2D D = Dir2D(A);

		const float TentSize = Stream.FRandRange(3.8f, 4.4f);
		AddProp(TentMesh, D * R, A, FVector(TentSize, TentSize, Stream.FRandRange(2.9f, 3.4f)), -8.f, TentMaterial);
		AddProp(PoleMesh, D * R, 0.f, FVector(0.06f, 0.06f, 3.8f), 0.f, nullptr, false);
		AddProp(Pick(BedrollMeshes), D * (R - 230.f), A + 90.f, FVector(0.55f), 0.f, nullptr, false);
		AddSpot(D * (R - 300.f), A, EBanditActivity::Rest);
	}

	// ---------- Réserves entre les tentes : palettes, caisses, barils ----------
	const int32 PileCount = FMath::Min(2, TentCount - 1);
	for (int32 p = 0; p < PileCount; ++p)
	{
		const float A = Base + (p + 0.5f) * Gap;
		const float R = Stream.FRandRange(860.f, 940.f);
		const FVector2D D = Dir2D(A);
		const FVector2D Side(-D.Y, D.X);

		AddProp(Pick(CrateMeshes), D * R, A + Stream.FRandRange(-15.f, 15.f), FVector(1.1f));
		AddProp(Pick(CrateMeshes), D * R + Side * 140.f, A + Stream.FRandRange(-30.f, 30.f), FVector(0.9f));
		AddProp(BarrelMesh, D * (R + 40.f) - Side * 120.f, Stream.FRandRange(0.f, 360.f));
		AddProp(BarrelMesh, D * (R + 110.f) - Side * 60.f, Stream.FRandRange(0.f, 360.f));
		AddSpot(D * (R - 170.f), A, EBanditActivity::Rummage);
	}

	// ---------- Véhicule dans le dernier espace ----------
	{
		const float A = Base + (TentCount - 0.5f) * Gap;
		const FVector2D D = Dir2D(A);
		UStaticMesh* Vehicle = Pick(VehicleMeshes);
		const bool bTrailer = Vehicle && Vehicle->GetName().Contains(TEXT("Trailer"));
		const float R = bTrailer ? 1080.f : 980.f;
		AddProp(Vehicle, D * R, A + 90.f + Stream.FRandRange(-12.f, 12.f), FVector(1.f), -6.f);
		AddProp(Pick(SmallClutter), D * (R - 260.f) + FVector2D(-D.Y, D.X) * 120.f, Stream.FRandRange(0.f, 360.f), FVector(1.f), 0.f, nullptr, false);
		AddSpot(D * (R - (bTrailer ? 290.f : 210.f)), A, EBanditActivity::Tinker);
	}

	// ---------- Barricades : tôles et blocs de béton, en arcs avec des passages ----------
	const float WallR = 1380.f;
	for (int32 Arc = 0; Arc < TentCount; ++Arc)
	{
		// Un arc devant chaque tente, l'entrée est entre deux arcs
		const float Center = Base + Arc * Gap;
		const float Half = Gap * 0.28f;
		const bool bConcrete = Stream.FRand() < 0.4f;
		const float Step = FMath::RadiansToDegrees((bConcrete ? 125.f : 100.f) / WallR);
		for (float A = Center - Half; A <= Center + Half; A += Step)
		{
			const FVector2D D = Dir2D(A);
			if (bConcrete)
			{
				AddProp(BarrierMesh, D * WallR, A + 90.f, FVector(1.f), -2.f);
			}
			else
			{
				UStaticMeshComponent* Plate = AddProp(Pick(WallMeshes), D * WallR, A + 90.f, FVector(1.f, 1.f, Stream.FRandRange(0.75f, 1.f)), -25.f);
				if (Plate)
				{
					Plate->AddLocalRotation(FRotator(Stream.FRandRange(-4.f, 4.f), 0.f, Stream.FRandRange(-6.f, 6.f)));
				}
			}
		}
		// Poste de garde à l'entrée (entre cet arc et le suivant), regard vers l'extérieur
		const float Entry = Center + Gap * 0.5f;
		AddSpot(Dir2D(Entry) * (WallR - 120.f), Entry, EBanditActivity::Guard);
		AddProp(BarrelMesh, Dir2D(Entry + 7.f) * (WallR + 60.f), 0.f);
	}

	// ---------- Déchets épars (sans collision) ----------
	for (int32 i = 0; i < 8; ++i)
	{
		const float A = Stream.FRandRange(0.f, 360.f);
		const float R = Stream.FRandRange(420.f, 1250.f);
		AddProp(Pick(SmallClutter), Dir2D(A) * R, Stream.FRandRange(0.f, 360.f), FVector(Stream.FRandRange(0.6f, 1.f)), -3.f, nullptr, false);
	}
}

// =====================================================================================
//  Habitants
// =====================================================================================

bool ABanditCamp::GetRandomWanderPoint(FVector& OutLocation) const
{
	for (int32 Try = 0; Try < 8; ++Try)
	{
		// À l'intérieur du cercle de tentes, loin des flammes
		const float A = FMath::FRandRange(0.f, 360.f);
		const float R = FMath::FRandRange(260.f, FMath::Min(560.f, CampRadius * 0.45f));
		const FVector2D XY = FVector2D(GetActorLocation()) + Dir2D(A) * R;
		if (ProjectToNav(FVector(XY, GroundZ(XY)), OutLocation, 200.f)) return true;
	}
	return false;
}

bool ABanditCamp::IsInsideCamp(const FVector& Location, float Margin) const
{
	return FVector::Dist2D(Location, GetActorLocation()) <= CampRadius + Margin;
}

void ABanditCamp::SpawnMembers()
{
	for (const FBanditCampMember& M : Members)
	{
		if (!M.EnemyClass) continue;
		for (int32 i = 0; i < M.Count; ++i)
		{
			SpawnMember(M.EnemyClass);
		}
	}
}

AEnemyBase* ABanditCamp::SpawnMember(TSubclassOf<AEnemyBase> EnemyClass)
{
	FVector Loc;
	if (!GetRandomWanderPoint(Loc))
	{
		Loc = FVector(FVector2D(GetActorLocation()) + Dir2D(FMath::FRandRange(0.f, 360.f)) * 400.f, GetActorLocation().Z);
		Loc.Z = GroundZ(FVector2D(Loc));
	}

	const FTransform T(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Loc + FVector(0.f, 0.f, 100.f));
	AEnemyBase* Enemy = GetWorld()->SpawnActorDeferred<AEnemyBase>(EnemyClass, T, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy) return nullptr;

	Enemy->SetHomeCamp(this);
	Enemy->FinishSpawning(T);
	Enemy->OnDestroyed.AddDynamic(this, &ABanditCamp::OnMemberDestroyed);
	Alive.Add(Enemy);
	MemberClasses.Add(Enemy, EnemyClass);
	return Enemy;
}

void ABanditCamp::OnMemberDestroyed(AActor* DestroyedActor)
{
	ReleaseSpot(DestroyedActor);
	Alive.Remove(Cast<AEnemyBase>(DestroyedActor));

	TSubclassOf<AEnemyBase> Class;
	if (MemberClasses.RemoveAndCopyValue(DestroyedActor, Class) && Class && RespawnDelay > 0.f && GetWorld())
	{
		PendingRespawns.Emplace(Class, GetWorld()->GetTimeSeconds() + RespawnDelay);
	}
}

// =====================================================================================
//  Postes d'activité
// =====================================================================================

bool ABanditCamp::ClaimSpot(AActor* Who, FVector& OutLocation, FRotator& OutFacing, EBanditActivity& OutActivity)
{
	ReleaseSpot(Who);

	TArray<int32> Free;
	for (int32 i = 0; i < Spots.Num(); ++i)
	{
		if (!Spots[i].Occupant.IsValid()) Free.Add(i);
	}
	if (Free.Num() == 0) return false;

	FBanditCampSpot& Spot = Spots[Free[FMath::RandRange(0, Free.Num() - 1)]];
	Spot.Occupant = Who;
	OutLocation = Spot.Location;
	OutFacing = Spot.Facing;
	OutActivity = Spot.Activity;
	return true;
}

void ABanditCamp::ReleaseSpot(const AActor* Who)
{
	for (FBanditCampSpot& Spot : Spots)
	{
		if (Spot.Occupant.Get() == Who) Spot.Occupant.Reset();
	}
}

// =====================================================================================
//  Alerte
// =====================================================================================

void ABanditCamp::RaiseAlarm()
{
	if (bAlerted) return;
	bAlerted = true;

	for (FBanditCampSpot& Spot : Spots) Spot.Occupant.Reset();
	if (bShowMessages && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.5f, FColor(255, 80, 60),
			FString::Printf(TEXT("%s : les bandits vous ont repéré !"), *CampName.ToString()));
	}

	// Savoir conservé d'une boucle à l'autre : ce camp existe et il est hostile
	if (UKLLoopSubsystem* Loop = UKLLoopSubsystem::Get(this))
	{
		Loop->LearnFact(GetLoopFact());
	}
}

FName ABanditCamp::GetLoopFact() const
{
	return FName(*(TEXT("Camp.") + CampName.ToString().Replace(TEXT(" "), TEXT("_"))));
}

void ABanditCamp::CallOff()
{
	if (!bAlerted) return;
	bAlerted = false;

	if (bShowMessages && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor(230, 200, 140),
			TEXT("Les bandits abandonnent la poursuite et rentrent au camp."));
	}
}

void ABanditCamp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Now = GetWorld()->GetTimeSeconds();
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const float PlayerDist = Player ? FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) : BIG_NUMBER;
	const bool bPlayerInTown = Player && ATownZone::FindTownAt(GetWorld(), Player->GetActorLocation()) != nullptr;

	// Le joueur s'approche trop : tout le camp attaque
	if (!bAlerted && Player && !bPlayerInTown && PlayerDist < AlertRadius)
	{
		RaiseAlarm();
	}
	// Le joueur s'est enfui assez loin (ou à l'abri en ville) : on rentre
	else if (bAlerted && (!Player || bPlayerInTown || PlayerDist > LeashRadius))
	{
		CallOff();
	}

	// Remplacement des morts, seulement quand le joueur est loin
	if (!bAlerted && PlayerDist > AlertRadius + 2500.f)
	{
		for (int32 i = PendingRespawns.Num() - 1; i >= 0; --i)
		{
			if (Now >= PendingRespawns[i].Value)
			{
				const TSubclassOf<AEnemyBase> Class = PendingRespawns[i].Key;
				PendingRespawns.RemoveAt(i);
				SpawnMember(Class);
			}
		}
	}
}

ABanditCamp* ABanditCamp::FindCampNear(const UWorld* World, const FVector& Location, float ExtraRadius)
{
	if (!World) return nullptr;
	for (TActorIterator<ABanditCamp> It(World); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), Location) <= It->AlertRadius + ExtraRadius) return *It;
	}
	return nullptr;
}
