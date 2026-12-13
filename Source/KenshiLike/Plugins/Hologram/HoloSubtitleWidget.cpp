#include "HoloSubtitleWidget.h"
#include "../UI/KLUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

namespace
{
	// Bleu d'hologramme pour le nom de l'émetteur
	const FLinearColor HoloCyan = FLinearColor(FColor(130, 225, 255));

	constexpr float SlideDistance = 10.f; // une ligne qui apparaît remonte de ces quelques pixels
}

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------
TSharedRef<SWidget> UHoloSubtitleWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) BuildTree();
	return Super::RebuildWidget();
}

void UHoloSubtitleWidget::BuildTree()
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("SubtitleRoot"));
	WidgetTree->RootWidget = Root;

	// Bloc centré en bas : halo + textes. Il épouse la taille du texte.
	Block = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	if (UOverlaySlot* OSlot = Root->AddChildToOverlay(Block))
	{
		OSlot->SetHorizontalAlignment(HAlign_Center);
		OSlot->SetVerticalAlignment(VAlign_Bottom);
	}

	// Halo sombre et doux qui déborde un peu du texte
	Backdrop = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Backdrop->SetBrush(KLUI::ImageBrush(KLUI::GetTexture(KLUI::ETex::SoftGlow), FVector2D(64.f, 64.f), FLinearColor(0.f, 0.f, 0.f, 0.7f)));
	if (UOverlaySlot* OSlot = Block->AddChildToOverlay(Backdrop))
	{
		OSlot->SetHorizontalAlignment(HAlign_Fill);
		OSlot->SetVerticalAlignment(VAlign_Fill);
		OSlot->SetPadding(FMargin(-90.f, -30.f)); // déborde : le bord du halo reste invisible
	}

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UOverlaySlot* OSlot = Block->AddChildToOverlay(Column))
	{
		OSlot->SetHorizontalAlignment(HAlign_Center);
		OSlot->SetVerticalAlignment(VAlign_Center);
		OSlot->SetPadding(FMargin(24.f, 10.f));
	}

	// Nom de l'émetteur : capitales espacées, cyan
	SpeakerText = KLUI::MakeText(WidgetTree, FText::GetEmpty(), 13, HoloCyan);
	FSlateFontInfo SpeakerFont = SpeakerText->GetFont();
	SpeakerFont.LetterSpacing = 260;
	SpeakerText->SetFont(SpeakerFont);
	SpeakerText->SetJustification(ETextJustify::Center);
	SpeakerText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.25f, 0.4f, 0.8f));
	if (UVerticalBoxSlot* VSlot = Column->AddChildToVerticalBox(SpeakerText))
	{
		VSlot->SetHorizontalAlignment(HAlign_Center);
		VSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}

	// Réplique : coupure aux mots uniquement, largeur fixée par ApplyLayout
	LineText = KLUI::MakeText(WidgetTree, FText::GetEmpty(), TextSize, FLinearColor::White, TEXT("Regular"));
	LineText->SetJustification(ETextJustify::Center);
	LineText->SetAutoWrapText(false);
	LineText->SetLineHeightPercentage(1.1f);
	LineText->SetShadowOffset(FVector2D(1.5f, 2.f));
	LineText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.95f));
	if (UVerticalBoxSlot* VSlot = Column->AddChildToVerticalBox(LineText))
		VSlot->SetHorizontalAlignment(HAlign_Center);

	Block->SetRenderOpacity(0.f);
}

void UHoloSubtitleWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible); // n'intercepte aucun clic
}

// ---------------------------------------------------------------------------
// Mise en page : la largeur de coupure suit la taille de l'écran
// ---------------------------------------------------------------------------
void UHoloSubtitleWidget::ApplyLayout(const FVector2D& ScreenSize)
{
	if (!LineText || ScreenSize.X <= 1.f) return;
	LastScreenSize = ScreenSize;

	// WrapTextAt coupe entre les mots ; l'auto-wrap, lui, se calcule sur la taille
	// déjà allouée au bloc, qui est trop étroite au premier affichage → mots tronqués.
	LineText->SetWrapTextAt(FMath::Max(300.f, ScreenSize.X * WidthFraction));

	if (UOverlaySlot* OSlot = Cast<UOverlaySlot>(Block->Slot))
		OSlot->SetPadding(FMargin(0.f, 0.f, 0.f, ScreenSize.Y * BottomFraction));
}

// ---------------------------------------------------------------------------
// Contenu
// ---------------------------------------------------------------------------
void UHoloSubtitleWidget::SetTexts(const FText& Speaker, const FText& Line)
{
	SpeakerText->SetText(FText::FromString(Speaker.ToString().ToUpper()));
	SpeakerText->SetVisibility(Speaker.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	LineText->SetText(Line);
}

void UHoloSubtitleWidget::ShowLine(const FText& Speaker, const FText& Line)
{
	if (!LineText) return;
	bRemoving = false;

	if (Alpha <= 0.01f)
	{
		// Rien d'affiché : on écrit directement et on fait apparaître
		SetTexts(Speaker, Line);
		bHasPending = false;
		TargetAlpha = 1.f;
	}
	else
	{
		// Une ligne est à l'écran : fondu de sortie d'abord
		PendingSpeaker = Speaker;
		PendingLine = Line;
		bHasPending = true;
		TargetAlpha = 0.f;
	}
}

void UHoloSubtitleWidget::HideAndRemove()
{
	bRemoving = true;
	bHasPending = false;
	TargetAlpha = 0.f;
	if (Alpha <= 0.01f) RemoveFromParent();
}

void UHoloSubtitleWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Block) return;

	const FVector2D Screen = MyGeometry.GetLocalSize();
	if (!Screen.Equals(LastScreenSize, 1.f)) ApplyLayout(Screen);

	// Fondu
	const float Step = FadeTime > 0.f ? InDeltaTime / FadeTime : 1.f;
	Alpha = (TargetAlpha > Alpha) ? FMath::Min(Alpha + Step, TargetAlpha) : FMath::Max(Alpha - Step, TargetAlpha);

	// Apparition : la ligne remonte un peu en arrivant (ease-out)
	const float Eased = 1.f - FMath::Square(1.f - Alpha);
	Block->SetRenderOpacity(Alpha);
	Block->SetRenderTranslation(FVector2D(0.f, TargetAlpha > 0.f ? (1.f - Eased) * SlideDistance : 0.f));

	// Léger scintillement d'hologramme sur le nom
	Time += InDeltaTime;
	const float Flicker = 0.85f + 0.1f * FMath::Sin(Time * 7.3f) + 0.05f * FMath::Sin(Time * 23.f);
	SpeakerText->SetRenderOpacity(Flicker);

	if (Alpha <= 0.f)
	{
		if (bRemoving)
		{
			RemoveFromParent();
			return;
		}
		if (bHasPending)
		{
			SetTexts(PendingSpeaker, PendingLine);
			bHasPending = false;
			TargetAlpha = 1.f;
		}
	}
}
