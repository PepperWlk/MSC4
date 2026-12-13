#include "CompassWidget.h"
#include "KLUIStyle.h"
#include "Camera/PlayerCameraManager.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	const TCHAR* CardinalName(int32 Degrees)
	{
		switch (Degrees)
		{
		case 0:   return TEXT("N");
		case 45:  return TEXT("NE");
		case 90:  return TEXT("E");
		case 135: return TEXT("SE");
		case 180: return TEXT("S");
		case 225: return TEXT("SO");
		case 270: return TEXT("O");
		case 315: return TEXT("NO");
		default:  return nullptr;
		}
	}

	FVector2D MeasureText(const FString& Text, const FSlateFontInfo& Font)
	{
		if (!FSlateApplication::IsInitialized()) return FVector2D(Text.Len() * Font.Size * 0.6f, Font.Size);
		return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font);
	}

	void DrawBox(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)),
			FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), ESlateDrawEffect::None, Color);
	}

	/** Texte centré sur CenterX, avec une ombre portée pour rester lisible sur le sable. */
	void DrawCenteredText(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FString& Text,
		const FSlateFontInfo& Font, float CenterX, float Top, const FLinearColor& Color)
	{
		const FVector2D Size = MeasureText(Text, Font);
		const FVector2D Pos(CenterX - Size.X * 0.5f, Top);
		FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(Pos + FVector2D(1.f, 1.5f))),
			Text, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.65f * Color.A));
		FSlateDrawElement::MakeText(Out, Layer + 1, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)),
			Text, Font, ESlateDrawEffect::None, Color);
	}
}

void UCompassWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	bHasHeading = false;
}

float UCompassWidget::ReadCameraHeading() const
{
	const APlayerController* PC = GetOwningPlayer();
	if (!PC || !PC->PlayerCameraManager) return Heading;
	// Yaw Unreal : 0 = +X, croît vers +Y (sens horaire vu du dessus) -> c'est déjà un azimut
	return FRotator::NormalizeAxis(PC->PlayerCameraManager->GetCameraRotation().Yaw - NorthOffset);
}

void UCompassWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const float Target = ReadCameraHeading();
	if (!bHasHeading || Smoothing <= 0.f)
	{
		Heading = Target;
		bHasHeading = true;
	}
	else
	{
		// Rapprochement par le plus court chemin (passage 359° -> 0° sans faire le tour)
		const float Delta = FRotator::NormalizeAxis(Target - Heading);
		Heading += Delta * FMath::Clamp(InDeltaTime * Smoothing, 0.f, 1.f);
	}
	Heading = FMath::Fmod(Heading + 360.f, 360.f);
}

int32 UCompassWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, Geo, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled);

	const FVector2D Size = Geo.GetLocalSize();
	if (Size.X <= 1.f) return LayerId;

	const float W = Size.X;
	const float CX = W * 0.5f;
	const float PxPerDeg = W / FMath::Max(VisibleDegrees, 1.f);
	const float Alpha = InWidgetStyle.GetColorAndOpacityTint().A;

	// Lignes de la règle
	const float HeadingTop = 0.f;       // cap en grand
	const float TickBase = 30.f;        // haut des graduations
	const float LabelTop = TickBase + 16.f;

	const FSlateFontInfo HeadingFont = KLUI::Font(19);
	const FSlateFontInfo CardinalFont = KLUI::Font(15);
	const FSlateFontInfo NumberFont = KLUI::Font(10, TEXT("Regular"));

	const int32 Layer = LayerId + 1;

	// ---------- Graduations : tous les 5°, de part et d'autre du cap ----------
	const float Half = VisibleDegrees * 0.5f;
	const int32 First = FMath::FloorToInt((Heading - Half) / 5.f) * 5;
	const int32 Last = FMath::CeilToInt((Heading + Half) / 5.f) * 5;
	for (int32 D = First; D <= Last; D += 5)
	{
		const float Offset = D - Heading;
		const float X = CX + Offset * PxPerDeg;
		if (X < 0.f || X > W) continue;

		// Fondu vers les bords
		const float Edge = FMath::Abs(Offset) / Half;
		const float Fade = FMath::Clamp(1.f - FMath::Pow(Edge, 2.2f), 0.f, 1.f) * Alpha;
		if (Fade <= 0.01f) continue;

		const int32 Deg = ((D % 360) + 360) % 360;
		const TCHAR* Cardinal = CardinalName(Deg);
		const bool bMajor = (Deg % 15) == 0;

		if (Cardinal)
		{
			// Point cardinal : trait plus haut, lettre blanche (le nord en orange)
			const bool bNorth = Deg == 0;
			const FLinearColor C = (bNorth ? KLUI::AccentBright : KLUI::Text).CopyWithNewOpacity(Fade);
			DrawBox(Out, Layer, Geo, FVector2D(X - 1.f, TickBase - 2.f), FVector2D(2.f, 13.f), C);
			DrawCenteredText(Out, Layer, Geo, Cardinal, CardinalFont, X, LabelTop - 2.f, C);
		}
		else if (bMajor)
		{
			const FLinearColor C = KLUI::Text.CopyWithNewOpacity(0.9f * Fade);
			DrawBox(Out, Layer, Geo, FVector2D(X - 1.f, TickBase), FVector2D(2.f, 9.f), C);
			DrawCenteredText(Out, Layer, Geo, FString::FromInt(Deg), NumberFont, X, LabelTop,
				KLUI::TextDim.CopyWithNewOpacity(Fade));
		}
		else
		{
			DrawBox(Out, Layer, Geo, FVector2D(X - 0.5f, TickBase + 2.f), FVector2D(1.f, 5.f),
				KLUI::Text.CopyWithNewOpacity(0.55f * Fade));
		}
	}

	// ---------- Repère central : trait vertical sombre bordé de blanc ----------
	const int32 Top = Layer + 3;
	DrawBox(Out, Top, Geo, FVector2D(CX - 2.5f, TickBase - 8.f), FVector2D(5.f, 30.f), FLinearColor(1.f, 1.f, 1.f, 0.9f * Alpha));
	DrawBox(Out, Top + 1, Geo, FVector2D(CX - 1.5f, TickBase - 7.f), FVector2D(3.f, 28.f), FLinearColor(0.02f, 0.02f, 0.02f, Alpha));

	// ---------- Cap actuel ----------
	const int32 Rounded = FMath::RoundToInt(Heading) % 360;
	DrawCenteredText(Out, Top, Geo, FString::FromInt(Rounded), HeadingFont, CX, HeadingTop, KLUI::Text.CopyWithNewOpacity(Alpha));

	return Top + 2;
}
