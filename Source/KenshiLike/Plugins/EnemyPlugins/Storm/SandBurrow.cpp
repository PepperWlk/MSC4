#include "SandBurrow.h"
#include "StormSpawner.h"
#include "../Base/EnemyBase.h"
#include "../../VFX/KLVFX.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace BurrowTuning
{
	// Trois efforts : part du corps sortie à la fin de chacun
	constexpr int32 Heaves = 3;
	constexpr float Height[Heaves + 1] = { 0.f, 0.36f, 0.66f, 1.f };
	constexpr float SlipBack = 0.07f;    // recul entre deux efforts
	constexpr float NosePitch = 52.f;    // museau dressé tant que la bête est sous terre
	constexpr float BuriedDepth = 120.f; // centre du corps sous la surface au départ
	constexpr float MoundHeight = 0.42f; // hauteur du tas / rayon
	constexpr float GroundUVSize = 1000.f; // TerrainUVWorldSize du sol : même grain de sable
}

ASandBurrow::ASandBurrow()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Stone(TEXT("/Game/Fab/Canyon_Desert_biome/Meshes/Stones/SM_stone_01.SM_stone_01"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Sand(TEXT("/Game/Fab/WaterMaterials/Materials/M_Sand.M_Sand"));
	ClodMesh = Stone.Object ? Stone.Object : Sphere.Object;
	SandMaterial = Sand.Object; // le même sable que le sol du désert

	Mound = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mound"));
	Mound->SetupAttachment(RootComponent);
	Mound->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mound->SetCanEverAffectNavigation(false);
	Mound->SetVisibility(false);
}

void ASandBurrow::BeginPlay()
{
	Super::BeginPlay();

	const FVector Loc = GetActorLocation();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SandBurrowGround), false, this);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Loc + FVector(0, 0, 150.f), Loc - FVector(0, 0, 600.f), ECC_WorldStatic, Params);
	Ground = bHit ? FVector(Hit.ImpactPoint) : Loc;
	SetActorLocation(Ground);
	if (bHit) SetActorRotation(FRotationMatrix::MakeFromZX(Hit.ImpactNormal, FVector::ForwardVector).Rotator());

	if (SandMaterial)
	{
		// Sable fraîchement retourné : sec et mat, sans le reflet du sable mouillé
		DrySand = UMaterialInstanceDynamic::Create(SandMaterial, this);
		DrySand->SetScalarParameterValue(TEXT("Wet_Roughness"), 0.f);
		DrySand->SetScalarParameterValue(TEXT("Roughness"), 0.85f);
		DrySand->SetScalarParameterValue(TEXT("NormalIntensity"), 1.f);
	}
	BuildMound();
}

void ASandBurrow::BuildMound()
{
	constexpr int32 Rings = 16;
	constexpr int32 Segments = 44;
	const FVector2D Seed(FMath::FRandRange(0.f, 500.f), FMath::FRandRange(0.f, 500.f));

	// Hauteur du tas en (X, Y) : bosse aux bords flous, contour irrégulier, mottes
	auto HeightAt = [&](float X, float Y)
	{
		const FVector2D P(X, Y);
		const FVector2D Dir = P.GetSafeNormal();
		const float Edge = MoundRadius * (0.82f + 0.3f * FMath::PerlinNoise2D(Seed + Dir * 1.3f));
		const float R = P.Size() / Edge;
		const float Bump = R < 1.f ? FMath::Square(1.f - R * R) : 0.f;
		const float Lumps = 0.45f * FMath::PerlinNoise2D(Seed + P * 0.035f) + 0.22f * FMath::PerlinNoise2D(Seed + P * 0.09f);
		return Bump * (1.f + Lumps) + 0.1f * FMath::Sqrt(Bump) * FMath::PerlinNoise2D(Seed - P * 0.07f);
	};

	TArray<FVector> Verts, Normals;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Tris;

	for (int32 Ring = 0; Ring <= Rings; ++Ring)
	{
		const float R = MoundRadius * 1.15f * Ring / Rings;
		for (int32 S = 0; S < Segments; ++S)
		{
			const float Angle = 2.f * PI * S / Segments;
			const float X = FMath::Cos(Angle) * R;
			const float Y = FMath::Sin(Angle) * R;
			Verts.Add(FVector(X, Y, HeightAt(X, Y)));
			// Normales du maillage de hauteur 1 : l'échelle Z du composant les corrige
			const float DX = (HeightAt(X + 3.f, Y) - HeightAt(X - 3.f, Y)) / 6.f;
			const float DY = (HeightAt(X, Y + 3.f) - HeightAt(X, Y - 3.f)) / 6.f;
			Normals.Add(FVector(-DX, -DY, 1.f).GetSafeNormal());
			UVs.Add(FVector2D((Ground.X + X) / BurrowTuning::GroundUVSize, (Ground.Y + Y) / BurrowTuning::GroundUVSize));
			Colors.Add(FLinearColor(0.82f, 0.66f, 0.40f).ToFColor(false)); // teinte du désert (MapGenerator)
			Tangents.Add(FProcMeshTangent(1.f, 0.f, 0.f));
		}
	}
	for (int32 Ring = 0; Ring < Rings; ++Ring)
	{
		for (int32 S = 0; S < Segments; ++S)
		{
			const int32 A = Ring * Segments + S;
			const int32 B = Ring * Segments + (S + 1) % Segments;
			const int32 C = A + Segments;
			const int32 D = B + Segments;
			Tris.Append({ A, B, C, B, D, C });
		}
	}
	Mound->CreateMeshSection(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
	if (DrySand) Mound->SetMaterial(0, DrySand);
}

void ASandBurrow::Dust(const FVector& Location, float SpriteSize, float Rate)
{
	if (UNiagaraComponent* Comp = UKLVFX::Play(this, EKLVFX::SpawnRise, Location, FRotator::ZeroRotator, 1.f, false))
	{
		Comp->SetVariableFloat(TEXT("Sprite Size"), SpriteSize);
		Comp->SetVariableFloat(TEXT("SpawnRate"), Rate);
	}
}

void ASandBurrow::SetPhase(EPhase NewPhase)
{
	Phase = NewPhase;
	PhaseTime = 0.f;
	NextPuff = 0.f;
}

void ASandBurrow::Puff(float Scale)
{
	const float Angle = FMath::FRandRange(0.f, 2.f * PI);
	const float R = MoundRadius * FMath::FRandRange(0.2f, 0.9f);
	Dust(Ground + FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, 8.f), 55.f * Scale, 7.f);
}

void ASandBurrow::ThrowClods(int32 Count, float Speed)
{
	if (!ClodMesh) return;
	const float MeshSize = FMath::Max(ClodMesh->GetBounds().SphereRadius * 2.f, 1.f);

	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const FVector Dir(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);

		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
		Mesh->SetUsingAbsoluteLocation(true);
		Mesh->SetUsingAbsoluteRotation(true);
		Mesh->SetUsingAbsoluteScale(true);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetStaticMesh(ClodMesh);
		if (DrySand)
		{
			for (int32 m = 0; m < Mesh->GetNumMaterials(); ++m) Mesh->SetMaterial(m, DrySand);
		}
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetWorldLocationAndRotation(Ground + Dir * MoundRadius * FMath::FRandRange(0.1f, 0.5f) + FVector(0, 0, 20.f),
			FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f));
		Mesh->SetWorldScale3D(FVector(FMath::FRandRange(9.f, 26.f) / MeshSize));
		Mesh->RegisterComponent();

		FClod& C = Clods.AddDefaulted_GetRef();
		C.Mesh = Mesh;
		C.Velocity = Dir * Speed * FMath::FRandRange(0.25f, 0.75f) + FVector(0, 0, Speed * FMath::FRandRange(0.6f, 1.2f));
		C.Spin = FRotator(FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-500.f, 500.f), 0.f);
	}
}

void ASandBurrow::TickClods(float DeltaSeconds)
{
	const FVector Up = GetActorUpVector();
	for (FClod& C : Clods)
	{
		UStaticMeshComponent* Mesh = C.Mesh.Get();
		if (!Mesh || C.bLanded) continue;

		C.Velocity.Z -= 980.f * DeltaSeconds;
		FVector P = Mesh->GetComponentLocation() + C.Velocity * DeltaSeconds;
		// Sol assimilé au plan du terrier : suffisant à cette distance
		const float Height = FVector::DotProduct(P - Ground, Up);
		if (Height <= 2.f && C.Velocity.Z < 0.f)
		{
			P -= Up * (Height - 2.f);
			C.bLanded = true;
		}
		Mesh->SetWorldLocationAndRotation(P, Mesh->GetComponentRotation() + C.Spin * DeltaSeconds);
	}
}

void ASandBurrow::SpawnBeast()
{
	if (!EnemyClass) return;

	// La bête sort face au joueur
	BeastYaw = FMath::FRandRange(0.f, 360.f);
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		BeastYaw = (Player->GetActorLocation() - Ground).Rotation().Yaw + FMath::FRandRange(-25.f, 25.f);
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Spawned = GetWorld()->SpawnActor<AActor>(EnemyClass, Ground + FVector(0, 0, 90.f), FRotator(0.f, BeastYaw, 0.f), Params);
	AEnemyBase* Enemy = Cast<AEnemyBase>(Spawned);
	if (!Enemy) return;

	BeastTarget = Ground + FVector(0, 0, Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.f);
	Enemy->BeginEmerge(BeastTarget, BeastYaw);
	Beast = Enemy;
	if (AStormSpawner* S = Storm.Get()) S->RegisterBeast(Enemy);
}

void ASandBurrow::TickEmerge(float T)
{
	using namespace BurrowTuning;
	AEnemyBase* Enemy = Beast.Get();
	if (!Enemy) return;

	const float Scaled = FMath::Clamp(T, 0.f, 0.999f) * Heaves;
	const int32 Index = FMath::FloorToInt(Scaled);
	const float U = Scaled - Index;

	if (Index != Heave)
	{
		// Nouvel effort : le sable gicle
		Heave = Index;
		Dust(Ground + FVector(0, 0, 15.f), 95.f + 20.f * Index, 26.f);
		ThrowClods(3 + Index, 230.f + 50.f * Index);
	}

	// Poussée franche, puis la bête retombe un peu avant l'effort suivant
	const float Start = Height[Index] - (Index > 0 ? SlipBack : 0.f);
	const float Push = FMath::InterpEaseOut(Start, Height[Index + 1], FMath::Clamp(U / 0.6f, 0.f, 1.f), 2.5f);
	const float Slip = Index < Heaves - 1 ? SlipBack * FMath::SmoothStep(0.65f, 1.f, U) : 0.f;
	const float H = Push - Slip;

	const float Buried = 1.f - H;
	const float Struggle = FMath::Min(1.f, Buried * 2.f) * (1.f - 0.6f * U);
	const float Time = T * EmergeTime;

	const FVector Location(BeastTarget.X, BeastTarget.Y, FMath::Lerp(Ground.Z - BuriedDepth, BeastTarget.Z, H));
	const FRotator Rotation(
		NosePitch * FMath::Pow(Buried, 0.8f),
		BeastYaw + FMath::Sin(Time * 17.f) * 7.f * Struggle,
		FMath::Sin(Time * 23.f) * 11.f * Struggle);
	Enemy->SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);
}

void ASandBurrow::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PhaseTime += DeltaSeconds;
	TickClods(DeltaSeconds);

	float MoundAlpha = 1.f; // 0 = sol plat, 1 = monticule entier
	float Shake = 0.f;

	switch (Phase)
	{
	case EPhase::Wait:
		if (PhaseTime < StartDelay) return;
		SetPhase(EPhase::Rumble);
		Mound->SetVisibility(true);
		Dust(Ground, 80.f, 14.f);
		MoundAlpha = 0.f;
		break;

	case EPhase::Rumble:
	{
		const float T = FMath::Clamp(PhaseTime / RumbleTime, 0.f, 1.f);
		MoundAlpha = FMath::SmoothStep(0.f, 1.f, T) * 0.8f;
		Shake = T;
		if (PhaseTime >= NextPuff)
		{
			NextPuff = PhaseTime + FMath::Lerp(0.4f, 0.22f, T);
			Puff(FMath::Lerp(0.6f, 1.2f, T));
		}
		if (T >= 1.f)
		{
			SpawnBeast();
			SetPhase(EPhase::Emerge);
		}
		break;
	}

	case EPhase::Emerge:
	{
		const float T = PhaseTime / EmergeTime;
		AEnemyBase* Enemy = Beast.Get();
		// Libre, ou arrachée du sol par un coup
		if (T >= 1.f || !Enemy || !Enemy->IsEmerging())
		{
			if (Enemy) Enemy->EndEmerge();
			UKLVFX::Play(this, EKLVFX::SpawnBreakout, Ground);
			UKLVFX::SpawnCrater(this, Ground, MoundRadius * 1.5f);
			ThrowClods(9, 380.f);
			SetPhase(EPhase::Settle);
			break;
		}
		TickEmerge(T);
		MoundAlpha = 0.8f + 0.2f * T;
		Shake = 1.f - T * 0.5f;
		if (PhaseTime >= NextPuff)
		{
			NextPuff = PhaseTime + 0.3f;
			Puff(1.1f);
		}
		break;
	}

	case EPhase::Settle:
	{
		const float T = FMath::Clamp(PhaseTime / SettleTime, 0.f, 1.f);
		MoundAlpha = 1.f - FMath::SmoothStep(0.f, 1.f, T);
		// Les mottes s'enfoncent sur la fin
		if (T > 0.6f)
		{
			for (FClod& C : Clods)
			{
				if (UStaticMeshComponent* Mesh = C.Mesh.Get()) Mesh->AddWorldOffset(FVector(0, 0, -22.f * DeltaSeconds));
			}
		}
		if (T >= 1.f)
		{
			Destroy();
			return;
		}
		break;
	}
	}

	// Le tas gonfle, tremble, puis s'affaisse
	const float Trembling = 1.f + 0.06f * Shake * FMath::Sin(GetWorld()->GetTimeSeconds() * 47.f);
	const float Height = MoundRadius * BurrowTuning::MoundHeight * FMath::Max(MoundAlpha, 0.01f) * Trembling;
	Mound->SetRelativeScale3D(FVector(1.f, 1.f, Height));
	// Base juste sous la surface, pour un bord fondu dans le sol
	Mound->SetRelativeLocation(FVector(FMath::FRandRange(-1.f, 1.f) * Shake, FMath::FRandRange(-1.f, 1.f) * Shake, -1.5f));
}
