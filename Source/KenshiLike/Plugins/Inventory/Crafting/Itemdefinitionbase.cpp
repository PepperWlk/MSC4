#include "ItemDefinitionBase.h"
#include "UObject/UnrealType.h"
#include "UObject/TextProperty.h"

namespace
{
	bool ReadNumberVariable(const UObject* Object, FName Name, double& Out)
	{
		const FProperty* Prop = Object->GetClass()->FindPropertyByName(Name);
		if (!Prop) return false;
		const void* Addr = Prop->ContainerPtrToValuePtr<void>(Object);

		if (const FNumericProperty* Num = CastField<FNumericProperty>(Prop))
		{
			Out = Num->IsFloatingPoint() ? Num->GetFloatingPointPropertyValue(Addr)
			                             : static_cast<double>(Num->GetSignedIntPropertyValue(Addr));
			return true;
		}
		if (const FEnumProperty* Enum = CastField<FEnumProperty>(Prop))
		{
			Out = static_cast<double>(Enum->GetUnderlyingProperty()->GetSignedIntPropertyValue(Addr));
			return true;
		}
		return false;
	}
}

int32 UItemDefinitionBase::ReadIntVariable(FName Name, int32 Default) const
{
	double Value = 0.0;
	return ReadNumberVariable(this, Name, Value) ? static_cast<int32>(FMath::RoundToInt64(Value)) : Default;
}

float UItemDefinitionBase::GetItemWeight() const
{
	double Value = 0.0;
	return ReadNumberVariable(this, TEXT("Weight"), Value) ? static_cast<float>(Value) : 0.f;
}

int32 UItemDefinitionBase::GetEquipSlotIndex() const { return ReadIntVariable(TEXT("EquipSlot"), 0); }
int32 UItemDefinitionBase::GetItemTypeIndex() const { return ReadIntVariable(TEXT("ItemType"), 5); }
int32 UItemDefinitionBase::GetRarityIndex() const { return ReadIntVariable(TEXT("Rarity"), 0); }

FText UItemDefinitionBase::GetDescriptionText() const
{
	if (const FTextProperty* Prop = CastField<FTextProperty>(GetClass()->FindPropertyByName(TEXT("Description"))))
	{
		return Prop->GetPropertyValue_InContainer(this);
	}
	return FText::GetEmpty();
}
