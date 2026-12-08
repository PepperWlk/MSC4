#include "PlayerVitalsWidget.h"
#include "KLUIStyle.h"
#include "../Player/StatusIconsWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Pawn.h"

#define LOCTEXT_NAMESPACE "Vitals"

using namespace KLUI;

TSharedRef<SWidget> UPlayerVitalsWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

UWidget* UPlayerVitalsWidget::BuildBar(FPaintedBar& Bar, float Width, float Height, const FLinearColor& Color, int32 FontSize, bool bWithText)
{
	Bar.Width = Width;
	Bar.Color = Color;

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(Width);
	Box->SetHeightOverride(Height);
	UOverlay* O = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	Box->SetContent(O);

	auto Add = [O](UWidget* W, EHorizontalAlignment H)
	{
		UOverlaySlot* S = O->AddChildToOverlay(W);
		S->SetHorizontalAlignment(H);
		S->SetVerticalAlignment(VAlign_Fill);
	};

	// Fond sombre
	UImage* Bg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Bg->SetBrush(StrokeBrush(Height, FLinearColor(0.f, 0.f, 0.f, 0.55f)));
	Add(Bg, HAlign_Fill);

	// Traînée claire (ce qu'on vient de perdre)
	Bar.Trail = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	UImage* TrailImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	TrailImg->SetBrush(StrokeBrush(Height, FLinearColor(1.f, 0.95f, 0.9f, 0.55f)));
	Bar.Trail->SetContent(TrailImg);
	Add(Bar.Trail, HAlign_Left);

	// Remplissage
	Bar.Fill = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Bar.FillImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Bar.FillImage->SetBrush(StrokeBrush(Height, Color));
	Bar.Fill->SetContent(Bar.FillImage);
	Add(Bar.Fill, HAlign_Left);

	if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Box)) S->SetVerticalAlignment(VAlign_Center);

	if (bWithText)
	{
		Bar.Current = MakeText(WidgetTree, FText::GetEmpty(), FontSize, Text);
		if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Bar.Current))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(-Height * 2.2f, 0.f, 0.f, 0.f)); // le texte se pose sur la queue du trait
		}
		Bar.Max = MakeText(WidgetTree, FText::GetEmpty(), FontSize - 4, TextDim);
		if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Bar.Max))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(2.f, 3.f, 0.f, 0.f));
		}
	}
	return Row;
}

void UPlayerVitalsWidget::BuildTree()
{
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("VitalsRoot"));
	WidgetTree->RootWidget = Root;

	// En-tête : symbole + niveau + icônes d'état
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	UImage* Emblem = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Emblem->SetBrush(ImageBrush(GetTexture(ETex::Emblem), FVector2D(22.f, 22.f), Text));
	if (UHorizontalBoxSlot* S = Header->AddChildToHorizontalBox(Emblem))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(4.f, 0.f, 10.f, 0.f));
	}

	UTextBlock* LvLabel = MakeText(WidgetTree, LOCTEXT("Lv", "Niv."), 13, TextDim);
	if (UHorizontalBoxSlot* S = Header->AddChildToHorizontalBox(LvLabel))
	{
		S->SetVerticalAlignment(VAlign_Bottom);
		S->SetPadding(FMargin(0.f, 0.f, 4.f, 3.f));
	}
	LevelText = MakeText(WidgetTree, FText::AsNumber(1), 22, Accent);
	if (UHorizontalBoxSlot* S = Header->AddChildToHorizontalBox(LevelText)) S->SetVerticalAlignment(VAlign_Bottom);

	LevelUpText = MakeText(WidgetTree, LOCTEXT("LevelUp", "NIVEAU SUPÉRIEUR !"), 13, AccentBright);
	LevelUpText->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* S = Header->AddChildToHorizontalBox(LevelUpText))
	{
		S->SetVerticalAlignment(VAlign_Bottom);
		S->SetPadding(FMargin(12.f, 0.f, 0.f, 3.f));
	}

	UStatusIconsWidget* Status = CreateWidget<UStatusIconsWidget>(this, UStatusIconsWidget::StaticClass());
	Status->IconSize = 28.f;
	Status->IconSpacing = 4.f;
	if (UHorizontalBoxSlot* S = Header->AddChildToHorizontalBox(Status))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f));
	}

	if (UVerticalBoxSlot* S = Root->AddChildToVerticalBox(Header)) S->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	if (UVerticalBoxSlot* S = Root->AddChildToVerticalBox(BuildBar(HealthBar, HealthWidth, 26.f, Health, 17, true)))
	{
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
	}
	if (UVerticalBoxSlot* S = Root->AddChildToVerticalBox(BuildBar(StaminaBar, StaminaWidth, 20.f, Stamina, 14, true)))
	{
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	}

	UHorizontalBox* XPRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UHorizontalBoxSlot* S = XPRow->AddChildToHorizontalBox(BuildBar(XPBar, XPWidth, 10.f, Accent, 0, false)))
	{
		S->SetVerticalAlignment(VAlign_Center);
	}
	XPText = MakeText(WidgetTree, FText::GetEmpty(), 10, TextDim);
	if (UHorizontalBoxSlot* S = XPRow->AddChildToHorizontalBox(XPText))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
	}
	Root->AddChildToVerticalBox(XPRow);

	// Valeurs d'exemple dans l'éditeur
	HealthBar.Shown = 0.85f;
	StaminaBar.Shown = 0.6f;
	XPBar.Shown = 0.3f;
	for (FPaintedBar* Bar : {&HealthBar, &StaminaBar, &XPBar})
	{
		Bar->TrailPct = Bar->Shown;
		Bar->Fill->SetWidthOverride(Bar->Width * Bar->Shown);
		Bar->Trail->SetWidthOverride(Bar->Width * Bar->Shown);
	}
}

void UPlayerVitalsWidget::UpdateBar(FPaintedBar& Bar, float Current, float Max, float DeltaTime, bool bPulse)
{
	if (!Bar.Fill) return;
	const float Pct = Max > 0.f ? FMath::Clamp(Current / Max, 0.f, 1.f) : 0.f;

	// La barre glisse vers la valeur ; la traînée attend un peu puis rattrape
	if (Pct < Bar.Shown - 0.001f)
	{
		Bar.TrailPct = FMath::Max(Bar.TrailPct, Bar.Shown);
		Bar.TrailDelay = 0.45f;
	}
	Bar.Shown = FMath::FInterpTo(Bar.Shown, Pct, DeltaTime, 14.f);
	if (Bar.TrailDelay > 0.f) Bar.TrailDelay -= DeltaTime;
	else Bar.TrailPct = FMath::FInterpTo(Bar.TrailPct, Bar.Shown, DeltaTime, 4.f);
	Bar.TrailPct = FMath::Max(Bar.TrailPct, Bar.Shown);

	const float FillW = Bar.Width * Bar.Shown;
	Bar.Fill->SetWidthOverride(FillW);
	Bar.Fill->SetVisibility(FillW > 3.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	const float TrailW = Bar.Width * Bar.TrailPct;
	Bar.Trail->SetWidthOverride(TrailW);
	Bar.Trail->SetVisibility(TrailW > FillW + 1.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	FLinearColor C = Bar.Color;
	if (bPulse)
	{
		C = FMath::Lerp(C, FLinearColor::White, 0.35f * (0.5f + 0.5f * FMath::Sin(Time * 8.f)));
	}
	Bar.FillImage->SetColorAndOpacity(C);

	if (Bar.Current)
	{
		Bar.Current->SetText(Number(Current));
		Bar.Max->SetText(FText::Format(LOCTEXT("Max", "/{0}"), Number(Max)));
	}
}

void UPlayerVitalsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Time += InDeltaTime;

	const APawn* Pawn = GetOwningPlayerPawn();
	if (!Pawn) return;

	const float HP = static_cast<float>(ReadActorNumber(Pawn, TEXT("CurrentHealth")));
	const float MaxHP = static_cast<float>(ReadActorNumber(Pawn, TEXT("MaxHealth"), 100.0));
	const float SP = static_cast<float>(ReadActorNumber(Pawn, TEXT("CurrentStamina")));
	const float MaxSP = static_cast<float>(ReadActorNumber(Pawn, TEXT("MaxStamina"), 100.0));
	const float XP = static_cast<float>(ReadActorNumber(Pawn, TEXT("CurrentXP")));
	const float XPNext = static_cast<float>(ReadActorNumber(Pawn, TEXT("XPToNext"), 100.0));
	const int32 Level = static_cast<int32>(FMath::RoundToInt64(ReadActorNumber(Pawn, TEXT("Level"), 1.0)));

	UpdateBar(HealthBar, HP, MaxHP, InDeltaTime, MaxHP > 0.f && HP / MaxHP < 0.25f);
	UpdateBar(StaminaBar, SP, MaxSP, InDeltaTime, false);
	UpdateBar(XPBar, XP, XPNext, InDeltaTime, false);

	LevelText->SetText(FText::AsNumber(Level));
	XPText->SetText(FText::Format(LOCTEXT("XP", "{0} / {1} XP"), Number(XP), Number(XPNext)));

	// Petit éclat au passage de niveau
	if (LastLevel >= 0 && Level > LastLevel) LevelUpTime = 3.f;
	LastLevel = Level;
	if (LevelUpTime > 0.f)
	{
		LevelUpTime -= InDeltaTime;
		LevelUpText->SetVisibility(ESlateVisibility::HitTestInvisible);
		LevelUpText->SetRenderOpacity(FMath::Clamp(LevelUpTime, 0.f, 1.f));
		const float Pop = 1.f + 0.25f * FMath::Clamp(LevelUpTime - 2.5f, 0.f, 0.5f) * 2.f;
		LevelText->SetRenderScale(FVector2D(Pop, Pop));
	}
	else
	{
		LevelUpText->SetVisibility(ESlateVisibility::Collapsed);
		LevelText->SetRenderScale(FVector2D(1.f, 1.f));
	}
}

#undef LOCTEXT_NAMESPACE
