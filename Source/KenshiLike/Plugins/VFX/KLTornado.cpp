#include "KLTornado.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

AKLTornado::AKLTornado()
{
	PrimaryActorTick.bCanEverTick = true;

	Effect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Effect"));
	RootComponent = Effect;
	Effect->SetAutoActivate(true);

	TornadoSystem = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/__Game/VFX/NS_KL_Tornado.NS_KL_Tornado")));
	RingSystem = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/__Game/VFX/NS_KL_TornadoRing.NS_KL_TornadoRing")));
}

void AKLTornado::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplySystem();
}

void AKLTornado::ApplySystem()
{
	if (UNiagaraSystem* Sys = TornadoSystem.LoadSynchronous())
	{
		if (Effect->GetAsset() != Sys) Effect->SetAsset(Sys);
	}
	// Le composant reste actif (les anneaux y sont attachés), seule son émission est coupée
	if (!bShowCore) Effect->SetVariableFloat(TEXT("SpawnRate"), 0.f);
}

void AKLTornado::BeginPlay()
{
	Super::BeginPlay();
	ApplySystem();
	BuildRings();
	SwayTime = FMath::FRandRange(0.f, 100.f);

	// Démarre déjà visible si on est loin, sinon au repos
	const bool bFarEnough = FVector::Dist2D(GetActorLocation(), GetPlayerLocation()) > MinPlayerDistance + RespawnMargin * 0.5f;
	Phase = bFarEnough ? EPhase::FadingIn : EPhase::Resting;
	PhaseTime = FMath::FRandRange(0.f, FadeTime * 0.5f);
	PhaseDuration = bFarEnough ? FadeTime : FMath::FRandRange(RestMin, RestMax);
	SetIntensity(0.f);

	const float A = FMath::FRandRange(0.f, 2.f * PI);
	Heading = FVector2D(FMath::Cos(A), FMath::Sin(A));
	TargetZ = GroundZ(FVector2D(GetActorLocation()));
}

void AKLTornado::BuildRings()
{
	for (UNiagaraComponent* Ring : Rings)
	{
		if (Ring) Ring->DestroyComponent();
	}
	Rings.Reset();
	RingT.Reset();

	UNiagaraSystem* Sys = RingSystem.LoadSynchronous();
	if (!Sys || RingCount <= 0) return;

	for (int32 i = 0; i < RingCount; ++i)
	{
		const float T = RingCount > 1 ? float(i) / float(RingCount - 1) : 0.f;
		UNiagaraComponent* Ring = NewObject<UNiagaraComponent>(this, NAME_None, RF_Transient);
		Ring->SetupAttachment(Effect);
		Ring->SetAsset(Sys);
		Ring->SetAutoActivate(true);
		const float S = FMath::Lerp(BottomRingScale, TopRingScale, FMath::Pow(T, FlareExponent));
		Ring->SetRelativeLocation(FVector(0.f, 0.f, 150.f + FunnelHeight * T));
		Ring->SetRelativeScale3D(FVector(S));
		Ring->RegisterComponent();
		Rings.Add(Ring);
		RingT.Add(T);
	}
}

void AKLTornado::UpdateRings(float DeltaSeconds)
{
	SwayTime += DeltaSeconds * SwaySpeed;
	for (int32 i = 0; i < Rings.Num(); ++i)
	{
		UNiagaraComponent* Ring = Rings[i];
		if (!Ring) continue;
		const float T = RingT[i];
		// Le haut serpente davantage que le bas, avec un retard de phase le long de la colonne
		const float Amp = SwayAmplitude * T * T;
		const float Wave = SwayTime * 2.f * PI - T * 2.2f;
		Ring->SetRelativeLocation(FVector(FMath::Cos(Wave) * Amp, FMath::Sin(Wave * 0.8f) * Amp, 150.f + FunnelHeight * T));
	}
}

FVector AKLTornado::GetPlayerLocation() const
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	return Player ? Player->GetActorLocation() : FVector(PlayArea.GetCenter(), 0.f);
}

float AKLTornado::GroundZ(const FVector2D& XY) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KLTornadoGround), false, this);
	const FVector Start(XY, 20000.f), End(XY, -20000.f);
	return GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params) ? Hit.ImpactPoint.Z : GetActorLocation().Z;
}

bool AKLTornado::PickFarLocation(FVector& Out) const
{
	const FVector Player = GetPlayerLocation();
	for (int32 Try = 0; Try < 30; ++Try)
	{
		const float A = FMath::FRandRange(0.f, 2.f * PI);
		const float D = FMath::FRandRange(MinPlayerDistance + RespawnMargin, FMath::Max(MaxPlayerDistance, MinPlayerDistance + RespawnMargin + 1.f));
		const FVector2D P(Player.X + FMath::Cos(A) * D, Player.Y + FMath::Sin(A) * D);
		if (PlayArea.IsInside(P))
		{
			Out = FVector(P, GroundZ(P));
			return true;
		}
	}
	return false;
}

void AKLTornado::SetIntensity(float Value)
{
	Intensity = FMath::Clamp(Value, 0.f, 1.f);
	Effect->SetVariableFloat(TEXT("Intensity"), Intensity);
	// NS_KL_Tornado : la colonne se forme / se dissipe en suivant le débit
	static constexpr float FullSpawnRate = 110.f;
	Effect->SetVariableFloat(TEXT("SpawnRate"), bShowCore ? Intensity * FullSpawnRate : 0.f);

	// Anneaux : la taille des particules ne suit pas l'échelle du composant, on la compense
	const float ActorScale = GetActorScale3D().X;
	for (int32 i = 0; i < Rings.Num(); ++i)
	{
		if (UNiagaraComponent* Ring = Rings[i])
		{
			const float S = Ring->GetRelativeScale3D().X * ActorScale;
			Ring->SetVariableFloat(TEXT("Sprite Size"), 300.f + 380.f * S);
			Ring->SetVariableFloat(TEXT("SpawnRate"), Intensity * (60.f + 45.f * S));
		}
	}
}

void AKLTornado::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Intensity > 0.f) UpdateRings(DeltaSeconds);

	const FVector Player = GetPlayerLocation();
	const float PlayerDist = FVector::Dist2D(GetActorLocation(), Player);
	PhaseTime += DeltaSeconds;

	// Le joueur s'approche : on se dissipe
	if (PlayerDist < MinPlayerDistance && (Phase == EPhase::Alive || Phase == EPhase::FadingIn))
	{
		Phase = EPhase::FadingOut;
		PhaseTime = (1.f - Intensity) * FadeTime;
		PhaseDuration = FadeTime;
	}

	switch (Phase)
	{
	case EPhase::Resting:
		if (PhaseTime >= PhaseDuration)
		{
			FVector NewLoc;
			if (PickFarLocation(NewLoc))
			{
				SetActorLocation(NewLoc);
				TargetZ = NewLoc.Z;
				SetActorScale3D(FVector(FMath::FRandRange(SizeMin, SizeMax)));
				Phase = EPhase::FadingIn;
				PhaseTime = 0.f;
				PhaseDuration = FadeTime;
			}
			else
			{
				PhaseTime = 0.f; // réessaie plus tard
			}
		}
		return;

	case EPhase::FadingIn:
		SetIntensity(PhaseTime / FadeTime);
		if (PhaseTime >= PhaseDuration)
		{
			Phase = EPhase::Alive;
			PhaseTime = 0.f;
			PhaseDuration = FMath::FRandRange(LifeMin, LifeMax);
		}
		break;

	case EPhase::Alive:
		if (PhaseTime >= PhaseDuration)
		{
			Phase = EPhase::FadingOut;
			PhaseTime = 0.f;
			PhaseDuration = FadeTime;
		}
		break;

	case EPhase::FadingOut:
		SetIntensity(1.f - PhaseTime / FadeTime);
		if (PhaseTime >= PhaseDuration)
		{
			SetIntensity(0.f);
			Phase = EPhase::Resting;
			PhaseTime = 0.f;
			PhaseDuration = FMath::FRandRange(RestMin, RestMax);
		}
		break;
	}

	// Errance : cap qui dérive doucement, repoussé par le joueur et par les bords de la zone
	const float Drift = FMath::FRandRange(-0.6f, 0.6f) * DeltaSeconds;
	Heading = Heading.GetRotated(FMath::RadiansToDegrees(Drift));

	const FVector2D Pos(GetActorLocation());
	FVector2D Away = Pos - FVector2D(Player);
	if (PlayerDist < MinPlayerDistance + RespawnMargin && !Away.IsNearlyZero())
	{
		Heading = FMath::Lerp(Heading, Away.GetSafeNormal(), FMath::Min(1.f, DeltaSeconds * 0.8f)).GetSafeNormal();
	}
	if (!PlayArea.IsInside(Pos))
	{
		Heading = FMath::Lerp(Heading, (PlayArea.GetCenter() - Pos).GetSafeNormal(), FMath::Min(1.f, DeltaSeconds)).GetSafeNormal();
	}

	GroundTimer -= DeltaSeconds;
	const FVector2D NewXY = Pos + Heading * MoveSpeed * DeltaSeconds;
	if (GroundTimer <= 0.f)
	{
		GroundTimer = 0.25f;
		TargetZ = GroundZ(NewXY);
	}
	const float Z = FMath::FInterpTo(GetActorLocation().Z, TargetZ, DeltaSeconds, 2.f);
	SetActorLocation(FVector(NewXY, Z));
}
