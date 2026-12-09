#include "SandBubble.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "../../VFX/KLVFX.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"

ASandBubble::ASandBubble()
{
	PrimaryActorTick.bCanEverTick = true;
	// La lueur est créée en BeginPlay : un composant natif ici prendrait la place de la racine du Blueprint
}

void ASandBubble::BeginPlay()
{
	Super::BeginPlay();

	for (USceneComponent* Comp : TInlineComponentArray<USceneComponent*>(this))
	{
		const FName Name = Comp->GetFName();
		if (Name == TEXT("Shell")) CachedShell = Comp;
		else if (Name == TEXT("Core")) CachedCore = Comp;
		else if (Name == TEXT("Swirl")) CachedSwirl = Comp;
	}
	if (CachedShell) ShellBase = CachedShell->GetRelativeLocation();
	if (CachedCore) CoreBase = CachedCore->GetRelativeLocation();
	if (CachedSwirl) SwirlBase = CachedSwirl->GetRelativeLocation();

	if (RootComponent)
	{
		Glow = NewObject<UPointLightComponent>(this, TEXT("Glow"));
		Glow->SetMobility(EComponentMobility::Movable);
		Glow->SetupAttachment(RootComponent);
		Glow->SetIntensityUnits(ELightUnits::Candelas);
		Glow->SetIntensity(0.f);
		Glow->SetAttenuationRadius(900.f);
		Glow->SetCastShadows(false);
		Glow->SetLightColor(GlowColor);
		Glow->RegisterComponent();
	}

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SandBubbleGround), false, this);
	const FVector Loc = GetActorLocation();
	GroundPoint = GetWorld()->LineTraceSingleByChannel(Hit, Loc, Loc - FVector(0.f, 0.f, 600.f), ECC_Visibility, Params)
		? FVector(Hit.ImpactPoint) : Loc - FVector(0.f, 0.f, 95.f);

	const float Scale = BubbleRadius / 170.f;

	// Le sable se soulève, et un vortex tourne sous l'orbe tant qu'elle grossit
	UKLVFX::Play(this, EKLVFX::SpawnRise, GroundPoint, FRotator::ZeroRotator, Scale, false);
	if (RootComponent)
	{
		Vortex = UKLVFX::PlayAttached(EKLVFX::SpawnOrb, RootComponent, NAME_None,
			GroundPoint - Loc + FVector(0.f, 0.f, 10.f), Scale, false);
	}
}

void ASandBubble::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;

	const float Grow = FMath::Clamp(Elapsed / GrowTime, 0.f, 1.f);

	if (!bSpawned)
	{
		// Montée hors du sable pendant le premier tiers, puis charge : la pulsation accélère
		const float Rise = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Grow / 0.35f, 0.f, 1.f), 2.f);
		const FVector Offset(0.f, 0.f, -RiseDepth * (1.f - Rise));
		PulsePhase += DeltaSeconds * FMath::Lerp(5.f, 26.f, Grow * Grow);
		const float Pulse = 1.f + FMath::Lerp(0.03f, 0.09f, Grow) * FMath::Sin(PulsePhase);
		// Gonflement bref juste avant l'éclatement
		const float Swell = 1.f + 0.25f * FMath::SmoothStep(0.85f, 1.f, Grow);
		const float Scale = (BubbleRadius / 50.f) * FMath::InterpEaseOut(0.1f, 1.f, Grow, 2.f) * Pulse * Swell;

		if (CachedShell)
		{
			CachedShell->SetRelativeLocation(ShellBase + Offset);
			CachedShell->SetRelativeScale3D(FVector(Scale, Scale, Scale * 0.85f));
			CachedShell->SetRelativeRotation(FRotator(0.f, Elapsed * 90.f, 0.f));
		}
		if (CachedCore)
		{
			CachedCore->SetRelativeLocation(CoreBase + Offset);
			CachedCore->SetRelativeRotation(FRotator(Elapsed * 70.f, Elapsed * -230.f, 0.f));
		}
		if (CachedSwirl)
		{
			CachedSwirl->SetRelativeLocation(SwirlBase + Offset);
			CachedSwirl->SetRelativeRotation(FRotator(0.f, Elapsed * FMath::Lerp(300.f, 900.f, Grow), 0.f));
		}
		if (Glow)
		{
			Glow->SetRelativeLocation(Offset);
			const float Flicker = 0.75f + 0.25f * FMath::Sin(PulsePhase);
			Glow->SetIntensity(GlowIntensity * Grow * Grow * Flicker);
		}

		if (Elapsed >= GrowTime) Pop();
		return;
	}

	// Après l'éclatement : l'orbe se résorbe vite, le flash décroît, puis on attend que les effets s'estompent
	const float AfterPop = Elapsed - GrowTime;
	const float Shrink = 1.f - FMath::Clamp(AfterPop / PopTime, 0.f, 1.f);
	const float Scale = (BubbleRadius / 50.f) * 1.25f * Shrink * Shrink;
	if (CachedShell) CachedShell->SetRelativeScale3D(FVector(Scale, Scale, Scale * 0.85f));
	if (CachedCore) CachedCore->SetRelativeScale3D(FVector(FMath::Max(Shrink, 0.001f)));
	if (CachedSwirl) CachedSwirl->SetRelativeScale3D(FVector(FMath::Max(Shrink, 0.001f)));
	if (Shrink <= 0.f)
	{
		if (CachedShell) CachedShell->SetVisibility(false, true);
		if (CachedCore) CachedCore->SetVisibility(false, true);
		if (CachedSwirl) CachedSwirl->SetVisibility(false, true);
	}
	if (Glow)
	{
		Glow->SetIntensity(PopFlashIntensity * FMath::Exp(-AfterPop * 9.f));
	}

	if (AfterPop >= PopTime + DissipateTime)
	{
		Destroy();
	}
}

void ASandBubble::Pop()
{
	bSpawned = true;

	if (EnemyClass)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		GetWorld()->SpawnActor<AActor>(EnemyClass, GetActorLocation(), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Params);
	}
	UKLVFX::Play(this, EKLVFX::SpawnPop, GetActorLocation(), FRotator::ZeroRotator, BubbleRadius / 170.f);
	if (PopEffect)
	{
		if (UNiagaraComponent* Extra = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, PopEffect, GetActorLocation(),
			FRotator::ZeroRotator, FVector(1.f), true, true, ENCPoolMethod::None))
		{
			UKLVFX::Expire(Extra, PopTime + DissipateTime);
		}
	}

	// Le vortex cesse d'aspirer du sable : ses particules s'estompent vite
	if (Vortex)
	{
		Vortex->Deactivate();
		Vortex->SetCustomTimeDilation(3.f);
	}
}
