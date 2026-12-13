#include "KLInteriorSubsystem.h"
#include "KLInteriorZone.h"

#include "Engine/World.h"

bool UKLInteriorSubsystem::IsPlayerSheltered() const
{
	const AKLInteriorZone* Zone = CurrentInterior.Get();
	return Zone && Zone->bShelterFromWeather;
}

void UKLInteriorSubsystem::RefreshFromLocation(const FVector& PlayerLocation)
{
	SetCurrentInterior(AKLInteriorZone::FindAt(GetWorld(), PlayerLocation));
}

void UKLInteriorSubsystem::SetCurrentInterior(AKLInteriorZone* NewInterior)
{
	AKLInteriorZone* Old = CurrentInterior.Get();
	if (Old == NewInterior) return;

	CurrentInterior = NewInterior;
	if (Old) Old->NotifyPlayerLeft();
	if (NewInterior) NewInterior->NotifyPlayerEntered();
	OnInteriorChanged.Broadcast(NewInterior, Old);
}

bool UKLInteriorSubsystem::IsPlayerSheltered(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UKLInteriorSubsystem* Sub = World ? World->GetSubsystem<UKLInteriorSubsystem>() : nullptr;
	return Sub && Sub->IsPlayerSheltered();
}

bool UKLInteriorSubsystem::IsPlayerInside(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UKLInteriorSubsystem* Sub = World ? World->GetSubsystem<UKLInteriorSubsystem>() : nullptr;
	return Sub && Sub->IsPlayerInside();
}
