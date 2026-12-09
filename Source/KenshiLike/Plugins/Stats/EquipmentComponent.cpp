#include "EquipmentComponent.h"
#include "ProgressionComponent.h"
#include "../Inventory/Crafting/ItemDefinitionBase.h"
#include "GameFramework/Actor.h"

void UEquipmentComponent::BeginPlay()
{
	Super::BeginPlay();

	Equipped.SetNum(static_cast<int32>(EEquipSlot::Count));
	Progression = GetOwner() ? GetOwner()->FindComponentByClass<UProgressionComponent>() : nullptr;
}

UItemDefinitionBase* UEquipmentComponent::GetEquipped(EEquipSlot EquipSlot) const
{
	const int32 Index = static_cast<int32>(EquipSlot);
	return Equipped.IsValidIndex(Index) ? Equipped[Index].Get() : nullptr;
}

void UEquipmentComponent::EquipItem(UItemDefinitionBase* Item)
{
	if (!Item || Item->EquipSlot == EEquipSlot::None) return;

	const int32 Index = static_cast<int32>(Item->EquipSlot);
	if (!Equipped.IsValidIndex(Index)) return;

	if (const UItemDefinitionBase* Previous = Equipped[Index]; Previous && Progression)
	{
		Progression->RemoveModifiersBySource(Previous->GetFName());
	}

	Equipped[Index] = Item;

	if (Progression)
	{
		for (FStatModifier Modifier : Item->StatModifiers)
		{
			Modifier.SourceId = Item->GetFName();
			Progression->AddModifier(Modifier);
		}
	}
}
