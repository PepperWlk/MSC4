#include "ProgressionComponent.h"
#include "../Player/PlayerStatsComponent.h"
#include "GameFramework/Actor.h"

void UProgressionComponent::BeginPlay()
{
	Super::BeginPlay();

	RecalculateStats();
	CurrentHealth = MaxHealth;
	SyncStamina(true);
}

float UProgressionComponent::GetModifierTotal(EKLStat Stat, bool bPercent) const
{
	float Total = 0.f;
	for (const FStatModifier& Mod : StatModifiers)
	{
		if (Mod.Stat == Stat && Mod.bPercent == bPercent)
		{
			Total += Mod.Value;
		}
	}
	return Total;
}

void UProgressionComponent::RecalculateStats()
{
	const float Levels = static_cast<float>(Level - 1);
	auto Flat = [this](EKLStat Stat) { return GetModifierTotal(Stat, false); };
	auto Pct = [this](EKLStat Stat) { return GetModifierTotal(Stat, true) / 100.f; };

	MaxHealth = (BaseMaxHealth + HealthPerLevel * Levels + Flat(EKLStat::MaxHealth)) * (1.f + Pct(EKLStat::MaxHealth));
	MaxStamina = (BaseMaxStamina + StaminaPerLevel * Levels + Flat(EKLStat::MaxStamina)) * (1.f + Pct(EKLStat::MaxStamina));
	DamageMultiplier = (1.f + DamagePercentPerLevel * Levels / 100.f) * (1.f + Pct(EKLStat::Damage));
	DefensePercent = FMath::Clamp(DefensePercentPerLevel * Levels + GetModifierTotal(EKLStat::Defense, true), 0.f, 80.f);
	XPGainMultiplier = 1.f + Pct(EKLStat::XPGain);
	MoveSpeedMultiplier = FMath::Clamp(1.f + Pct(EKLStat::MoveSpeed), 0.5f, 2.f);
	CurrentHealth = FMath::Min(CurrentHealth, MaxHealth);
}

void UProgressionComponent::SyncStamina(bool bRefill)
{
	UPlayerStatsComponent* Stats = GetOwner() ? GetOwner()->FindComponentByClass<UPlayerStatsComponent>() : nullptr;
	if (!Stats) return;

	Stats->MaxStamina = MaxStamina;
	if (bRefill)
	{
		Stats->ModifyStamina(MaxStamina);
	}
}

void UProgressionComponent::CheckLevelUp()
{
	while (CurrentXP >= XPToNext && Level < MaxLevel)
	{
		CurrentXP -= XPToNext;
		++Level;
		XPToNext = static_cast<float>(FMath::FloorToInt(80.f * FMath::Pow(static_cast<float>(Level), XPCurve)));

		RecalculateStats();
		CurrentHealth = MaxHealth;
		SyncStamina(true);
		OnLevelUp.Broadcast();
	}
}

void UProgressionComponent::AddXP(float Amount)
{
	CurrentXP += Amount * XPGainMultiplier;
	CheckLevelUp();
}

float UProgressionComponent::TakeDamageAmount(float Amount)
{
	const float Applied = FMath::Max(1.f, (Amount - GetModifierTotal(EKLStat::Defense, false)) * (1.f - DefensePercent / 100.f));
	CurrentHealth = FMath::Max(0.f, CurrentHealth - Applied);
	if (CurrentHealth <= 0.f)
	{
		OnDied.Broadcast();
	}
	return Applied;
}

void UProgressionComponent::Heal(float Amount)
{
	CurrentHealth = FMath::Min(MaxHealth, CurrentHealth + Amount);
}

float UProgressionComponent::GetOutgoingDamage(float BaseDamage) const
{
	return (BaseDamage + GetModifierTotal(EKLStat::Damage, false)) * DamageMultiplier;
}

void UProgressionComponent::AddModifier(const FStatModifier& Modifier)
{
	StatModifiers.Add(Modifier);
	RecalculateStats();
	SyncStamina(false);
}

void UProgressionComponent::RemoveModifiersBySource(FName SourceId)
{
	StatModifiers.RemoveAll([SourceId](const FStatModifier& Mod) { return Mod.SourceId == SourceId; });
	RecalculateStats();
	SyncStamina(false);
}
