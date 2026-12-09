#include "ItemDefinitionBase.h"

FText UItemDefinitionBase::GetStatsText() const
{
	FNumberFormattingOptions Options;
	Options.SetMaximumFractionalDigits(3);
	return FText::AsNumber(Weight, &Options);
}
