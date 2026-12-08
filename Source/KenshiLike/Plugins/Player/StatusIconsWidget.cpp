#include "StatusIconsWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "../UI/ProceduralIcon.h"
#include "GameFramework/Pawn.h"

// ---------------------------------------------------------------------------
// Dessin procédural des icônes (formes simples, anticrénelées)
// ---------------------------------------------------------------------------
namespace StatusIconDraw
{
	using namespace ProceduralIcon;

	void DrawHunger(FIconCanvas& C)
	{
		const FLinearColor Bone(0.95f, 0.92f, 0.85f);
		const FLinearColor Meat(0.85f, 0.42f, 0.16f);
		const FLinearColor MeatLight(0.98f, 0.62f, 0.30f);
		// Os
		C.Fill(Bone, [](const FVector2f& P) { return Segment(P, {0.50f, 0.50f}, {0.78f, 0.78f}, 0.055f); });
		C.Fill(Bone, [](const FVector2f& P) { return Circle(P, {0.83f, 0.74f}, 0.075f); });
		C.Fill(Bone, [](const FVector2f& P) { return Circle(P, {0.74f, 0.83f}, 0.075f); });
		// Viande
		C.Fill(Meat, [](const FVector2f& P) { return Ellipse(P, {0.40f, 0.40f}, 0.30f, 0.22f, 45.f); });
		C.Fill(MeatLight, [](const FVector2f& P) { return Ellipse(P, {0.33f, 0.33f}, 0.12f, 0.07f, 45.f); });
	}

	void DrawThirst(FIconCanvas& C)
	{
		const FLinearColor Water(0.30f, 0.65f, 1.0f);
		const FLinearColor Shine(0.85f, 0.95f, 1.0f);
		C.Fill(Water, [](const FVector2f& P)
		{
			const FVector2f Center(0.5f, 0.62f);
			const float R = 0.26f;
			const float Round = Circle(P, Center, R);
			// Pointe : la demi-largeur grandit du sommet (y=0.1) jusqu'au cercle
			const float TipY = 0.10f;
			float Tip = 1.f;
			if (P.Y >= TipY && P.Y <= Center.Y)
			{
				const float T = (P.Y - TipY) / (Center.Y - TipY);
				const float HalfWidth = R * FMath::Pow(T, 0.9f);
				Tip = FMath::Abs(P.X - 0.5f) - HalfWidth;
			}
			return FMath::Min(Round, Tip);
		});
		C.Fill(Shine, [](const FVector2f& P) { return Ellipse(P, {0.40f, 0.64f}, 0.05f, 0.10f, 20.f); });
	}

	void DrawTired(FIconCanvas& C)
	{
		const FLinearColor Moon(0.98f, 0.88f, 0.45f);
		const FLinearColor Zzz(0.85f, 0.90f, 1.0f);
		C.Fill(Moon, [](const FVector2f& P)
		{
			const float Outer = Circle(P, {0.42f, 0.56f}, 0.32f);
			const float Cut = Circle(P, {0.58f, 0.44f}, 0.27f);
			return FMath::Max(Outer, -Cut);
		});
		auto DrawZ = [&C, &Zzz](FVector2f O, float S)
		{
			const float T = 0.035f;
			C.Fill(Zzz, [=](const FVector2f& P) { return Segment(P, O, O + FVector2f(S, 0.f), T); });
			C.Fill(Zzz, [=](const FVector2f& P) { return Segment(P, O + FVector2f(S, 0.f), O + FVector2f(0.f, S), T); });
			C.Fill(Zzz, [=](const FVector2f& P) { return Segment(P, O + FVector2f(0.f, S), O + FVector2f(S, S), T); });
		};
		DrawZ({0.66f, 0.10f}, 0.20f);
		DrawZ({0.80f, 0.38f}, 0.11f);
	}
}

UTexture2D* UStatusIconsWidget::GenerateIconTexture(EPlayerStatus Status, UObject* Outer)
{
	using namespace StatusIconDraw;

	FIconCanvas Canvas;
	switch (Status)
	{
	case EPlayerStatus::Hungry:  DrawHunger(Canvas); break;
	case EPlayerStatus::Thirsty: DrawThirst(Canvas); break;
	case EPlayerStatus::Tired:   DrawTired(Canvas); break;
	}

	return Canvas.ToTexture();
}

// ---------------------------------------------------------------------------
// Widget
// ---------------------------------------------------------------------------

TSharedRef<SWidget> UStatusIconsWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UStatusIconsWidget::BuildTree()
{
	Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("StatusRow"));
	WidgetTree->RootWidget = Row;
	Icons.Reset();

	auto Add = [this](EPlayerStatus Status, UTexture2D* Tex, FLinearColor Accent, const TCHAR* Label)
	{
		UWidget* Icon = MakeIcon(Status, Tex, Accent, FText::FromString(Label));
		if (UHorizontalBoxSlot* HSlot = Row->AddChildToHorizontalBox(Icon))
		{
			HSlot->SetPadding(FMargin(0.f, 0.f, IconSpacing, 0.f));
			HSlot->SetVerticalAlignment(VAlign_Center);
		}
		Icons.Add(Status, Icon);
	};

	Add(EPlayerStatus::Hungry, HungerIcon, FLinearColor(0.95f, 0.55f, 0.2f), TEXT("Faim"));
	Add(EPlayerStatus::Tired, TiredIcon, FLinearColor(0.6f, 0.65f, 1.f), TEXT("Fatigue"));
	if (bShowThirst)
	{
		Add(EPlayerStatus::Thirsty, ThirstIcon, FLinearColor(0.3f, 0.65f, 1.f), TEXT("Soif"));
	}
}

UWidget* UStatusIconsWidget::MakeIcon(EPlayerStatus Status, UTexture2D* Texture, FLinearColor Accent, const FText& Tooltip)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(IconSize);
	Box->SetHeightOverride(IconSize);
	Box->SetToolTipText(Tooltip);

	// Fond rond sombre avec un liseré de la couleur de l'état
	UBorder* Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.75f));
	Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(IconSize * 0.5f, IconSize * 0.5f, IconSize * 0.5f, IconSize * 0.5f), FSlateColor(Accent), 2.f);
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	Background->SetBrush(Brush);
	Background->SetPadding(FMargin(IconSize * 0.14f));
	Background->SetHorizontalAlignment(HAlign_Fill);
	Background->SetVerticalAlignment(VAlign_Fill);

	if (!Texture)
	{
		Texture = GenerateIconTexture(Status, this);
		if (Texture) GeneratedTextures.Add(Texture);
	}

	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (Texture) Image->SetBrushFromTexture(Texture);

	Background->SetContent(Image);
	Box->SetContent(Background);

	// Masqué en jeu tant que l'état n'est pas actif ; visible dans l'éditeur pour la mise en page.
	const bool bPreview = IsDesignTime();
	Box->SetVisibility(bPreview ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Box->SetRenderOpacity(bPreview ? 1.f : 0.f);
	return Box;
}

void UStatusIconsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Stats = FindStats();
}

UPlayerStatsComponent* UStatusIconsWidget::FindStats() const
{
	const APawn* Pawn = GetOwningPlayerPawn();
	return Pawn ? Pawn->FindComponentByClass<UPlayerStatsComponent>() : nullptr;
}

void UStatusIconsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!Stats.IsValid())
	{
		Stats = FindStats(); // le pion peut changer (mort / respawn)
		if (!Stats.IsValid()) return;
	}

	PulseTime += InDeltaTime;
	const float Pulse = 0.55f + 0.45f * (0.5f + 0.5f * FMath::Sin(PulseTime * 6.f));

	for (const TPair<EPlayerStatus, TObjectPtr<UWidget>>& Pair : Icons)
	{
		UWidget* Icon = Pair.Value;
		if (!Icon) continue;

		const bool bActive = Stats->HasStatus(Pair.Key);
		float& Alpha = Alphas.FindOrAdd(Pair.Key);
		Alpha = FMath::FInterpConstantTo(Alpha, bActive ? 1.f : 0.f, InDeltaTime, 4.f);

		// Clignote quand l'état devient critique
		bool bCritical = false;
		switch (Pair.Key)
		{
		case EPlayerStatus::Hungry:  bCritical = Stats->isStarving; break;
		case EPlayerStatus::Thirsty: bCritical = Stats->isDehydrated; break;
		case EPlayerStatus::Tired:   bCritical = Stats->GetFatiguePercent() >= 0.95f; break;
		}

		Icon->SetRenderOpacity(bCritical && bActive ? Alpha * Pulse : Alpha);
		Icon->SetVisibility(Alpha > 0.01f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}
