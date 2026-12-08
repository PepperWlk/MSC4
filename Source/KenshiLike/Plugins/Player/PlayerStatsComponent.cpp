#include "PlayerStatsComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"

UPlayerStatsComponent::UPlayerStatsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UPlayerStatsComponent::BeginPlay()
{
	Super::BeginPlay();

	CurrentThirst = MaxThirst;
	CurrentHunger = MaxHunger;
	CurrentStamina = MaxStamina;
	CurrentFatigue = 0.0f;
	UpdateStatusFlags();
}

void UPlayerStatsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// 1. Soif et faim baissent avec le temps
	CurrentThirst = FMath::Clamp(CurrentThirst - ThirstDecreaseRate * DeltaTime, 0.0f, MaxThirst);
	CurrentHunger = FMath::Clamp(CurrentHunger - HungerDecreaseRate * DeltaTime, 0.0f, MaxHunger);

	// 2. Fatigue : monte doucement, redescend quand le joueur reste immobile
	const AActor* Owner = GetOwner();
	const bool bIdle = Owner && Owner->GetVelocity().SizeSquared2D() < FMath::Square(10.f);
	const float FatigueDelta = bIdle ? -FatigueRecoveryWhenIdle : FatigueIncreaseRate;
	CurrentFatigue = FMath::Clamp(CurrentFatigue + FatigueDelta * DeltaTime, 0.0f, MaxFatigue);

	// 3. Régénération de l'endurance après un court délai sans effort
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (CurrentStamina < MaxStamina && Now - LastStaminaSpendTime >= StaminaRegenDelay)
	{
		const float Regen = StaminaRegenRate * (isTired ? TiredStaminaRegenMultiplier : 1.f);
		CurrentStamina = FMath::Min(CurrentStamina + Regen * DeltaTime, MaxStamina);
	}

	UpdateStatusFlags();
}

void UPlayerStatsComponent::SetStatusFlag(bool& Flag, bool bNewValue, EPlayerStatus Status)
{
	if (Flag == bNewValue) return;
	Flag = bNewValue;
	OnStatusChanged.Broadcast(Status, bNewValue);
}

void UPlayerStatsComponent::UpdateStatusFlags()
{
	SetStatusFlag(isHungry, GetHungerPercent() <= HungryThreshold, EPlayerStatus::Hungry);
	SetStatusFlag(isThirsty, GetThirstPercent() <= ThirstyThreshold, EPlayerStatus::Thirsty);
	SetStatusFlag(isTired, GetFatiguePercent() >= TiredThreshold, EPlayerStatus::Tired);

	isStarving = CurrentHunger <= 0.f;
	isDehydrated = CurrentThirst <= 0.f;
}

bool UPlayerStatsComponent::HasStatus(EPlayerStatus Status) const
{
	switch (Status)
	{
	case EPlayerStatus::Hungry:  return isHungry;
	case EPlayerStatus::Tired:   return isTired;
	case EPlayerStatus::Thirsty: return isThirsty;
	default:                     return false;
	}
}

float UPlayerStatsComponent::GetMovementSpeedMultiplier() const
{
	float Mult = 1.f;
	if (isTired)    Mult *= TiredSpeedMultiplier;
	if (isStarving) Mult *= StarvingSpeedMultiplier;
	return Mult;
}

void UPlayerStatsComponent::ModifyThirst(float Amount)
{
	CurrentThirst = FMath::Clamp(CurrentThirst + Amount, 0.0f, MaxThirst);
	UpdateStatusFlags();
}

void UPlayerStatsComponent::ModifyHunger(float Amount)
{
	CurrentHunger = FMath::Clamp(CurrentHunger + Amount, 0.0f, MaxHunger);
	UpdateStatusFlags();
}

void UPlayerStatsComponent::ModifyStamina(float Amount)
{
	if (Amount < 0.f)
	{
		LastStaminaSpendTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		CurrentFatigue = FMath::Clamp(CurrentFatigue - Amount * FatiguePerStaminaSpent, 0.0f, MaxFatigue);
	}
	CurrentStamina = FMath::Clamp(CurrentStamina + Amount, 0.0f, MaxStamina);
}

void UPlayerStatsComponent::ModifyFatigue(float Amount)
{
	CurrentFatigue = FMath::Clamp(CurrentFatigue + Amount, 0.0f, MaxFatigue);
	UpdateStatusFlags();
}
