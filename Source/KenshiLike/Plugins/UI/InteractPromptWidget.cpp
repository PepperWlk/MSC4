#include "InteractPromptWidget.h"
#include "KLUIStyle.h"
#include "../Core/Interactable.h"
#include "../Hologram/HoloMessage.h"
#include "../Inventory/Crafting/Craftingstation.h"
#include "../Inventory/LootableItem.h"
#include "../NPC/NPCBase.h"
#include "../Player/KLPlayerCharacter.h"
#include "../World/KLInteriorPortal.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	// Palette « Kenshi » : panneaux brun très sombre, liserés beige sable, texte crème
	const FLinearColor KPanel(0.035f, 0.028f, 0.02f, 0.86f);
	const FLinearColor KBorder(FColor(201, 182, 140));
	const FLinearColor KBorderFaint(FColor(120, 104, 78));
	const FLinearColor KText(FColor(232, 222, 198));
	const FLinearColor KTextDim(FColor(196, 182, 152));

	FVector2D MeasurePromptText(const FString& Text, const FSlateFontInfo& Font)
	{
		if (!FSlateApplication::IsInitialized()) return FVector2D(Text.Len() * Font.Size * 0.6f, Font.Size);
		return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font);
	}

	void Fill(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)),
			FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), ESlateDrawEffect::None, Color);
	}

	/** Cadre d'1 px (4 traits), net comme les fenêtres de Kenshi. */
	void Frame(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
	{
		Fill(Out, Layer, Geo, Pos, FVector2D(Size.X, 1.f), Color);
		Fill(Out, Layer, Geo, Pos + FVector2D(0.f, Size.Y - 1.f), FVector2D(Size.X, 1.f), Color);
		Fill(Out, Layer, Geo, Pos, FVector2D(1.f, Size.Y), Color);
		Fill(Out, Layer, Geo, Pos + FVector2D(Size.X - 1.f, 0.f), FVector2D(1.f, Size.Y), Color);
	}
}

void UInteractPromptWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

FText UInteractPromptWidget::LabelFor(const AActor* Actor)
{
	if (const IInteractable* I = Cast<IInteractable>(Actor))
	{
		const FText Custom = I->GetInteractLabel();
		if (!Custom.IsEmpty()) return Custom;
	}
	if (Cast<ANPCBase>(Actor))           return NSLOCTEXT("Interact", "Talk", "Parler");
	if (Cast<ALootableItem>(Actor))      return NSLOCTEXT("Interact", "Loot", "Fouiller");
	if (Cast<ACraftingStation>(Actor))   return NSLOCTEXT("Interact", "Craft", "Fabriquer");
	if (Cast<AKLInteriorPortal>(Actor))  return NSLOCTEXT("Interact", "Enter", "Entrer");
	if (Cast<AHoloMessage>(Actor))       return NSLOCTEXT("Interact", "Listen", "Écouter");
	return NSLOCTEXT("Interact", "Use", "Utiliser");
}

void UInteractPromptWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	APlayerController* PC = GetOwningPlayer();
	const AKLPlayerCharacter* Player = PC ? Cast<AKLPlayerCharacter>(PC->GetPawn()) : nullptr;

	// Pas d'invite quand un menu (inventaire, dialogue...) a pris la souris
	AActor* NewTarget = (Player && !PC->bShowMouseCursor) ? Player->FindInteractTarget() : nullptr;

	if (NewTarget)
	{
		if (NewTarget != Target.Get())
		{
			Target = NewTarget;
			Label = LabelFor(NewTarget).ToString();
		}

		const FBox Box = NewTarget->GetComponentsBoundingBox(false, true);
		const FVector Anchor = Box.IsValid
			? FVector(Box.GetCenter().X, Box.GetCenter().Y, Box.Max.Z + HeightOffset)
			: NewTarget->GetActorLocation() + FVector(0.f, 0.f, HeightOffset + 100.f);

		FVector2D Screen;
		bOnScreen = PC->ProjectWorldLocationToScreen(Anchor, Screen, true);
		if (bOnScreen)
		{
			ScreenPos = Screen / FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
		}
	}

	const float Goal = (NewTarget && bOnScreen) ? 1.f : 0.f;
	Alpha = FMath::FInterpConstantTo(Alpha, Goal, InDeltaTime, FadeSpeed);
	if (Alpha <= 0.f) Target.Reset();
}

int32 UInteractPromptWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, Geo, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled);
	const float A = Alpha * InWidgetStyle.GetColorAndOpacityTint().A;
	if (A <= 0.01f) return LayerId;

	const FSlateFontInfo KeyFont = KLUI::Font(15);
	const FSlateFontInfo LabelFont = KLUI::Font(12, TEXT("Regular"));

	// Touche carrée [E] + plaque du libellé, l'ensemble centré au-dessus de l'objet
	const float Key = 26.f;
	const FVector2D LabelSize = MeasurePromptText(Label, LabelFont);
	const float PlateW = LabelSize.X + 16.f;
	const float PlateH = 20.f;
	const float Gap = 3.f;
	const float TotalW = Key + Gap + PlateW;
	// Petite montée à l'apparition
	const FVector2D Origin = ScreenPos + FVector2D(-TotalW * 0.5f, -Key + (1.f - Alpha) * 6.f);

	const int32 L = LayerId + 1;
	auto C = [A](const FLinearColor& Col) { return Col.CopyWithNewOpacity(Col.A * A); };

	// --- Touche ---
	Fill(Out, L, Geo, Origin, FVector2D(Key, Key), C(KPanel));
	Frame(Out, L + 1, Geo, Origin, FVector2D(Key, Key), C(KBorder));
	Frame(Out, L + 1, Geo, Origin + FVector2D(2.f, 2.f), FVector2D(Key - 4.f, Key - 4.f), C(KBorderFaint).CopyWithNewOpacity(0.55f * A));

	const FString KeyText = TEXT("E");
	const FVector2D KeySize = MeasurePromptText(KeyText, KeyFont);
	const FVector2D KeyPos = Origin + (FVector2D(Key, Key) - KeySize) * 0.5f;
	FSlateDrawElement::MakeText(Out, L + 2, Geo.ToPaintGeometry(KeySize, FSlateLayoutTransform(KeyPos)),
		KeyText, KeyFont, ESlateDrawEffect::None, C(KText));

	// --- Plaque du libellé ---
	if (!Label.IsEmpty())
	{
		const FVector2D PlatePos = Origin + FVector2D(Key + Gap, (Key - PlateH) * 0.5f);
		Fill(Out, L, Geo, PlatePos, FVector2D(PlateW, PlateH), C(KPanel));
		Fill(Out, L + 1, Geo, PlatePos, FVector2D(PlateW, 1.f), C(KBorderFaint));
		Fill(Out, L + 1, Geo, PlatePos + FVector2D(0.f, PlateH - 1.f), FVector2D(PlateW, 1.f), C(KBorderFaint));
		Fill(Out, L + 1, Geo, PlatePos, FVector2D(2.f, PlateH), C(KBorder));

		const FVector2D TextPos = PlatePos + FVector2D(9.f, (PlateH - LabelSize.Y) * 0.5f);
		FSlateDrawElement::MakeText(Out, L + 2, Geo.ToPaintGeometry(LabelSize, FSlateLayoutTransform(TextPos)),
			Label, LabelFont, ESlateDrawEffect::None, C(KTextDim));
	}

	return L + 3;
}
