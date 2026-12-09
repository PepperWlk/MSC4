#include "DamageNumberWidget.h"
#include "Components/TextBlock.h"

void UDamageNumberWidget::SetDamage(float DamageAmount)
{
	if (!DamageText) return;

	FNumberFormattingOptions Options;
	Options.SetMaximumFractionalDigits(3);
	DamageText->SetText(FText::AsNumber(-DamageAmount, &Options));
}
