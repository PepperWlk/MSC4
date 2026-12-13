#include "KLInteriorZone.h"

#include "Components/BoxComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AKLInteriorZone::AKLInteriorZone()
{
	PrimaryActorTick.bCanEverTick = false;

	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	Bounds->SetBoxExtent(FVector(2000.f, 2000.f, 800.f));
	// Pas de blocage, mais un corps de requête : le post-process s'en sert pour savoir si la caméra est dedans
	Bounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Bounds->SetCollisionResponseToAllChannels(ECR_Ignore);
	Bounds->SetGenerateOverlapEvents(false);
	Bounds->SetCanEverAffectNavigation(false);
	Bounds->ShapeColor = FColor(90, 170, 255);
	Bounds->SetLineThickness(6.f);
	Bounds->SetHiddenInGame(true);
	RootComponent = Bounds;

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Bounds);
	PostProcess->bUnbound = false;
	PostProcess->Priority = 10.f;
	PostProcess->BlendRadius = 50.f;

	Backdrop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Backdrop"));
	Backdrop->SetupAttachment(Bounds);
	Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Backdrop->SetCastShadow(false);
	Backdrop->SetCanEverAffectNavigation(false);
	Backdrop->bAffectDistanceFieldLighting = false;
}

void AKLInteriorZone::BeginPlay()
{
	Super::BeginPlay();

	if (bShowBackdropOnlyWhenInside && Backdrop)
	{
		Backdrop->SetVisibility(false);
	}
}

bool AKLInteriorZone::IsInside(const FVector& Location) const
{
	if (!Bounds) return false;
	const FVector Local = Bounds->GetComponentTransform().InverseTransformPosition(Location);
	const FVector Ext = Bounds->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Ext.X && FMath::Abs(Local.Y) <= Ext.Y && FMath::Abs(Local.Z) <= Ext.Z;
}

AKLInteriorZone* AKLInteriorZone::FindAt(const UWorld* World, const FVector& Location)
{
	if (!World) return nullptr;
	for (TActorIterator<AKLInteriorZone> It(World); It; ++It)
	{
		if (It->IsInside(Location)) return *It;
	}
	return nullptr;
}

void AKLInteriorZone::NotifyPlayerEntered()
{
	if (bShowBackdropOnlyWhenInside && Backdrop)
	{
		Backdrop->SetVisibility(true);
	}
	OnPlayerEntered();
}

void AKLInteriorZone::NotifyPlayerLeft()
{
	if (bShowBackdropOnlyWhenInside && Backdrop)
	{
		Backdrop->SetVisibility(false);
	}
	OnPlayerLeft();
}
