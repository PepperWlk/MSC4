#include "SkillBarWidget.h"
#include "../UI/ProceduralIcon.h"
#include "../UI/KLUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Spacer.h"
#include "GameFramework/Pawn.h"

// ---------------------------------------------------------------------------
// Icônes dessinées en code
// ---------------------------------------------------------------------------
namespace SkillIconDraw
{
	using namespace ProceduralIcon;

	FLinearColor Scale(const FLinearColor& C, float K) { return FLinearColor(C.R * K, C.G * K, C.B * K, 1.f); }
}

UTexture2D* USkillBarWidget::MakeSkillIcon(ETaijutsuSkillType Type, FLinearColor Color)
{
	using namespace SkillIconDraw;

	FIconCanvas C(64);
	// Fond : dégradé simple (carré sombre + disque plus clair)
	C.Fill(Scale(Color, 0.22f), [](const FVector2f& P) { return Box(P, {0.5f, 0.5f}, {0.5f, 0.5f}, 0.12f); });
	C.Fill(Scale(Color, 0.4f), [](const FVector2f& P) { return Circle(P, {0.5f, 0.45f}, 0.42f); });

	const FLinearColor G = FLinearColor::LerpUsingHSV(FLinearColor::White, Color, 0.25f); // couleur du symbole
	const FLinearColor Dark = Scale(Color, 0.25f);

	switch (Type)
	{
	case ETaijutsuSkillType::DashStrike:
		for (float Y : {0.36f, 0.5f, 0.64f})
		{
			const float X0 = (Y == 0.5f) ? 0.10f : 0.16f;
			C.Fill(G, [=](const FVector2f& P) { return Segment(P, {X0, Y}, {0.44f, Y}, 0.035f); });
		}
		C.Fill(G, [](const FVector2f& P) { return Triangle(P, {0.48f, 0.24f}, {0.88f, 0.5f}, {0.48f, 0.76f}); });
		break;

	case ETaijutsuSkillType::SpinKick:
		C.Fill(G, [](const FVector2f& P)
		{
			const float RingD = Ring(P, {0.5f, 0.52f}, 0.26f, 0.055f);
			const float Gap = -Circle(P, {0.73f, 0.3f}, 0.11f);
			return FMath::Max(RingD, Gap);
		});
		C.Fill(G, [](const FVector2f& P) { return Triangle(P, {0.58f, 0.14f}, {0.86f, 0.2f}, {0.66f, 0.4f}); });
		break;

	case ETaijutsuSkillType::RisingUppercut:
		C.Fill(G, [](const FVector2f& P) { return Segment(P, {0.5f, 0.84f}, {0.5f, 0.42f}, 0.07f); });
		C.Fill(G, [](const FVector2f& P) { return Triangle(P, {0.24f, 0.48f}, {0.76f, 0.48f}, {0.5f, 0.12f}); });
		break;

	case ETaijutsuSkillType::Flurry:
		for (int32 i = 0; i < 4; ++i)
		{
			const float O = i * 0.14f;
			C.Fill(G, [=](const FVector2f& P) { return Segment(P, {0.16f + O, 0.26f}, {0.34f + O, 0.74f}, 0.035f); });
		}
		C.Fill(G, [](const FVector2f& P) { return Circle(P, {0.82f, 0.3f}, 0.07f); });
		break;

	case ETaijutsuSkillType::AxeKick:
		C.Fill(G, [](const FVector2f& P) { return Segment(P, {0.5f, 0.12f}, {0.5f, 0.52f}, 0.07f); });
		C.Fill(G, [](const FVector2f& P) { return Triangle(P, {0.26f, 0.48f}, {0.74f, 0.48f}, {0.5f, 0.76f}); });
		C.Fill(G, [](const FVector2f& P) { return Segment(P, {0.12f, 0.86f}, {0.88f, 0.86f}, 0.035f); });
		C.Fill(G, [](const FVector2f& P) { return Segment(P, {0.2f, 0.72f}, {0.3f, 0.8f}, 0.025f); });
		C.Fill(G, [](const FVector2f& P) { return Segment(P, {0.8f, 0.72f}, {0.7f, 0.8f}, 0.025f); });
		break;

	case ETaijutsuSkillType::IronStance:
		C.Fill(G, [](const FVector2f& P)
		{
			return FMath::Min(Box(P, {0.5f, 0.38f}, {0.27f, 0.2f}, 0.05f), Triangle(P, {0.23f, 0.5f}, {0.77f, 0.5f}, {0.5f, 0.9f}));
		});
		C.Fill(Dark, [](const FVector2f& P) { return Segment(P, {0.5f, 0.26f}, {0.5f, 0.72f}, 0.035f); });
		break;

	case ETaijutsuSkillType::Lotus:
		for (int32 i = 0; i < 6; ++i)
		{
			const float A = i * 60.f;
			const float Rad = FMath::DegreesToRadians(A);
			const FVector2f Ctr(0.5f + 0.19f * FMath::Cos(Rad), 0.5f + 0.19f * FMath::Sin(Rad));
			C.Fill(G, [=](const FVector2f& P) { return Ellipse(P, Ctr, 0.17f, 0.085f, A); });
		}
		C.Fill(Dark, [](const FVector2f& P) { return Circle(P, {0.5f, 0.5f}, 0.09f); });
		break;

	case ETaijutsuSkillType::Gates:
		C.Fill(G, [](const FVector2f& P) { return Segment(P, {0.3f, 0.26f}, {0.3f, 0.88f}, 0.05f); });
		C.Fill(G, [](const FVector2f& P) { return Segment(P, {0.7f, 0.26f}, {0.7f, 0.88f}, 0.05f); });
		C.Fill(G, [](const FVector2f& P) { return Box(P, {0.5f, 0.2f}, {0.4f, 0.055f}, 0.02f); });
		C.Fill(G, [](const FVector2f& P) { return Box(P, {0.5f, 0.38f}, {0.3f, 0.035f}, 0.01f); });
		break;

	case ETaijutsuSkillType::TigerBlast:
		for (int32 i = 0; i < 8; ++i)
		{
			const float Rad = FMath::DegreesToRadians(i * 45.f);
			const FVector2f Dir(FMath::Cos(Rad), FMath::Sin(Rad));
			const FVector2f Side(-Dir.Y, Dir.X);
			const FVector2f Ctr(0.5f, 0.5f);
			C.Fill(G, [=](const FVector2f& P)
			{
				return Triangle(P, Ctr + Side * 0.08f, Ctr - Side * 0.08f, Ctr + Dir * 0.44f);
			});
		}
		C.Fill(G, [](const FVector2f& P) { return Circle(P, {0.5f, 0.5f}, 0.17f); });
		C.Fill(Dark, [](const FVector2f& P) { return Circle(P, {0.5f, 0.5f}, 0.08f); });
		break;
	}
	return C.ToTexture();
}

UTexture2D* USkillBarWidget::MakeLockIcon()
{
	using namespace SkillIconDraw;

	FIconCanvas C(48);
	const FLinearColor Metal(0.85f, 0.8f, 0.6f);
	C.Fill(Metal, [](const FVector2f& P)
	{
		// Anse : demi-anneau au-dessus du corps
		return FMath::Max(Ring(P, {0.5f, 0.42f}, 0.17f, 0.055f), P.Y - 0.48f);
	});
	C.Fill(Metal, [](const FVector2f& P) { return Segment(P, {0.33f, 0.42f}, {0.33f, 0.52f}, 0.055f); });
	C.Fill(Metal, [](const FVector2f& P) { return Segment(P, {0.67f, 0.42f}, {0.67f, 0.52f}, 0.055f); });
	C.Fill(Metal, [](const FVector2f& P) { return Box(P, {0.5f, 0.68f}, {0.27f, 0.2f}, 0.05f); });
	const FLinearColor Hole(0.2f, 0.17f, 0.1f);
	C.Fill(Hole, [](const FVector2f& P) { return Circle(P, {0.5f, 0.64f}, 0.06f); });
	C.Fill(Hole, [](const FVector2f& P) { return Segment(P, {0.5f, 0.66f}, {0.5f, 0.78f}, 0.03f); });
	return C.ToTexture();
}

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------
namespace
{
	FSlateBrush MakeRoundedBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Radius, float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius), FSlateColor(Outline), OutlineWidth);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		return Brush;
	}

	void StyleText(UTextBlock* Text, int32 Size, const FLinearColor& Color)
	{
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Font.TypefaceFontName = TEXT("Bold");
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetShadowOffset(FVector2D(1.f, 1.f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	}
}

TSharedRef<SWidget> USkillBarWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		const UTaijutsuComponent* Defaults = GetDefault<UTaijutsuComponent>();
		BuildTree(IsDesignTime() ? FMath::Min(PreviewSlots, Defaults->Skills.Num()) : Defaults->Skills.Num());
	}
	return Super::RebuildWidget();
}

void USkillBarWidget::BuildTree(int32 NumSlots)
{
	const UTaijutsuComponent* Defaults = GetDefault<UTaijutsuComponent>();

	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SkillBarRoot"));
	WidgetTree->RootWidget = Root;

	// Espace extensible en haut : la barre reste collée au bas de sa zone
	USpacer* TopSpace = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	if (UVerticalBoxSlot* SSlot = Root->AddChildToVerticalBox(TopSpace))
	{
		SSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// Bannière "Nouvelle technique débloquée", posée sur un trait de pinceau
	UOverlay* BannerOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	UImage* BannerStroke = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	BannerStroke->SetBrush(KLUI::StrokeBrush(40.f, FLinearColor(0.f, 0.f, 0.f, 0.85f)));
	if (UOverlaySlot* OS = BannerOverlay->AddChildToOverlay(BannerStroke))
	{
		OS->SetHorizontalAlignment(HAlign_Fill);
		OS->SetVerticalAlignment(VAlign_Fill);
	}
	Banner = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("UnlockBanner"));
	StyleText(Banner, 16, KLUI::AccentBright);
	Banner->SetJustification(ETextJustify::Center);
	if (UOverlaySlot* OS = BannerOverlay->AddChildToOverlay(Banner))
	{
		OS->SetHorizontalAlignment(HAlign_Center);
		OS->SetVerticalAlignment(VAlign_Center);
		OS->SetPadding(FMargin(34.f, 8.f, 80.f, 8.f));
	}
	BannerOverlay->SetVisibility(ESlateVisibility::Collapsed);
	BannerBox = BannerOverlay;
	if (UVerticalBoxSlot* BSlot = Root->AddChildToVerticalBox(BannerOverlay))
	{
		BSlot->SetHorizontalAlignment(HAlign_Center);
		BSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}

	Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SkillRow"));
	if (UVerticalBoxSlot* RSlot = Root->AddChildToVerticalBox(Row))
	{
		RSlot->SetHorizontalAlignment(HAlign_Center);
	}

	UTexture2D* LockTex = MakeLockIcon();
	GeneratedTextures.Add(LockTex);

	for (int32 i = 0; i < NumSlots; ++i)
	{
		const FTaijutsuSkill* Skill = Defaults->Skills.IsValidIndex(i) ? &Defaults->Skills[i] : nullptr;
		const FLinearColor Color = Skill ? Skill->Color : FLinearColor::Gray;

		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(SlotSize);
		Box->SetHeightOverride(SlotSize);
		Box->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

		UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Box->SetContent(Overlay);

		auto AddToOverlay = [Overlay](UWidget* W, EHorizontalAlignment H, EVerticalAlignment V, FMargin Pad)
		{
			if (UOverlaySlot* OSlot = Overlay->AddChildToOverlay(W))
			{
				OSlot->SetHorizontalAlignment(H);
				OSlot->SetVerticalAlignment(V);
				OSlot->SetPadding(Pad);
			}
		};

		// Cadre + icône
		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Frame->SetBrush(MakeRoundedBrush(FLinearColor(0.022f, 0.016f, 0.012f, 0.9f), Color, 8.f, 2.f));
		Frame->SetPadding(FMargin(4.f));
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		if (Skill)
		{
			UTexture2D* Tex = Skill->Icon ? Skill->Icon.Get() : MakeSkillIcon(Skill->Type, Color);
			if (!Skill->Icon && Tex) GeneratedTextures.Add(Tex);
			if (Tex) Icon->SetBrushFromTexture(Tex);
		}
		Frame->SetContent(Icon);
		AddToOverlay(Frame, HAlign_Fill, VAlign_Fill, FMargin(0.f));

		// Voile de recharge (se vide du bas vers le haut)
		UProgressBar* Cooldown = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		FProgressBarStyle Style;
		Style.BackgroundImage.DrawAs = ESlateBrushDrawType::NoDrawType;
		Style.FillImage.DrawAs = ESlateBrushDrawType::Box;
		Style.FillImage.TintColor = FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.68f));
		Style.MarqueeImage.DrawAs = ESlateBrushDrawType::NoDrawType;
		Cooldown->SetWidgetStyle(Style);
		Cooldown->SetFillColorAndOpacity(FLinearColor::White);
		Cooldown->SetBarFillType(EProgressBarFillType::TopToBottom);
		Cooldown->SetPercent(0.f);
		Cooldown->SetVisibility(ESlateVisibility::HitTestInvisible);
		AddToOverlay(Cooldown, HAlign_Fill, VAlign_Fill, FMargin(4.f));

		UTextBlock* CdText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		StyleText(CdText, 15, FLinearColor::White);
		CdText->SetText(FText::GetEmpty());
		AddToOverlay(CdText, HAlign_Center, VAlign_Center, FMargin(0.f));

		// Verrou : voile sombre + cadenas + niveau requis
		UBorder* Lock = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Lock->SetBrush(MakeRoundedBrush(FLinearColor(0.f, 0.f, 0.f, 0.62f), FLinearColor::Transparent, 6.f, 0.f));
		Lock->SetHorizontalAlignment(HAlign_Center);
		Lock->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* LockContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		USizeBox* LockIconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		LockIconBox->SetWidthOverride(SlotSize * 0.38f);
		LockIconBox->SetHeightOverride(SlotSize * 0.38f);
		UImage* LockImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		if (LockTex) LockImage->SetBrushFromTexture(LockTex);
		LockIconBox->SetContent(LockImage);
		if (UVerticalBoxSlot* S = LockContent->AddChildToVerticalBox(LockIconBox)) S->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* LockText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		StyleText(LockText, 9, FLinearColor(0.95f, 0.9f, 0.75f));
		LockText->SetText(FText::Format(NSLOCTEXT("SkillBar", "Lvl", "Niv. {0}"), Skill ? Skill->UnlockLevel : 1));
		if (UVerticalBoxSlot* S = LockContent->AddChildToVerticalBox(LockText)) S->SetHorizontalAlignment(HAlign_Center);
		Lock->SetContent(LockContent);
		Lock->SetVisibility(Skill && Skill->UnlockLevel > 1 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		AddToOverlay(Lock, HAlign_Fill, VAlign_Fill, FMargin(3.f));

		// Touche (coin haut-gauche)
		UTextBlock* Key = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		StyleText(Key, 11, KLUI::AccentBright);
		Key->SetText(UTaijutsuComponent::GetSlotKeyLabel(i));
		AddToOverlay(Key, HAlign_Left, VAlign_Top, FMargin(5.f, 2.f, 0.f, 0.f));

		if (UHorizontalBoxSlot* HSlot = Row->AddChildToHorizontalBox(Box))
		{
			HSlot->SetPadding(FMargin(SlotSpacing * 0.5f, 0.f));
		}

		SlotBoxes.Add(Box);
		Frames.Add(Frame);
		Icons.Add(Icon);
		CooldownBars.Add(Cooldown);
		CooldownTexts.Add(CdText);
		LockOverlays.Add(Lock);
		LockTexts.Add(LockText);
	}

	FlashFail.Init(0.f, NumSlots);
	FlashUse.Init(0.f, NumSlots);
	FlashUnlock.Init(0.f, NumSlots);
}

// ---------------------------------------------------------------------------
// Liaison au composant
// ---------------------------------------------------------------------------
UTaijutsuComponent* USkillBarWidget::FindComponent() const
{
	const APawn* Pawn = GetOwningPlayerPawn();
	return Pawn ? Pawn->FindComponentByClass<UTaijutsuComponent>() : nullptr;
}

void USkillBarWidget::BindToComponent(UTaijutsuComponent* Comp)
{
	if (Taijutsu.IsValid())
	{
		Taijutsu->OnSkillUsed.RemoveDynamic(this, &USkillBarWidget::HandleSkillUsed);
		Taijutsu->OnSkillFailed.RemoveDynamic(this, &USkillBarWidget::HandleSkillFailed);
		Taijutsu->OnSkillUnlocked.RemoveDynamic(this, &USkillBarWidget::HandleSkillUnlocked);
	}

	Taijutsu = Comp;
	if (!Comp) return;

	Comp->OnSkillUsed.AddUniqueDynamic(this, &USkillBarWidget::HandleSkillUsed);
	Comp->OnSkillFailed.AddUniqueDynamic(this, &USkillBarWidget::HandleSkillFailed);
	Comp->OnSkillUnlocked.AddUniqueDynamic(this, &USkillBarWidget::HandleSkillUnlocked);

	// Les techniques du personnage peuvent différer des valeurs par défaut : on met à jour icônes et niveaux
	for (int32 i = 0; i < SlotBoxes.Num(); ++i)
	{
		const bool bHasSkill = Comp->Skills.IsValidIndex(i);
		SlotBoxes[i]->SetVisibility(bHasSkill ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (!bHasSkill) continue;

		const FTaijutsuSkill& Skill = Comp->Skills[i];
		UTexture2D* Tex = Skill.Icon ? Skill.Icon.Get() : MakeSkillIcon(Skill.Type, Skill.Color);
		if (!Skill.Icon && Tex) GeneratedTextures.Add(Tex);
		if (Tex) Icons[i]->SetBrushFromTexture(Tex);
		LockTexts[i]->SetText(FText::Format(NSLOCTEXT("SkillBar", "Lvl", "Niv. {0}"), Skill.UnlockLevel));
	}
	RefreshTooltips();
}

void USkillBarWidget::RefreshTooltips()
{
	if (!Taijutsu.IsValid()) return;
	for (int32 i = 0; i < SlotBoxes.Num() && i < Taijutsu->Skills.Num(); ++i)
	{
		const FTaijutsuSkill& S = Taijutsu->Skills[i];
		SlotBoxes[i]->SetToolTipText(FText::Format(
			NSLOCTEXT("SkillBar", "Tooltip", "{0}\n{1}\n\nNiveau requis : {2}   Recharge : {3} s   Endurance : {4}"),
			S.Name, S.Description, S.UnlockLevel, FText::AsNumber(FMath::RoundToInt(S.Cooldown)), FText::AsNumber(FMath::RoundToInt(S.StaminaCost))));
	}
}

void USkillBarWidget::NativeDestruct()
{
	BindToComponent(nullptr);
	Super::NativeDestruct();
}

void USkillBarWidget::HandleSkillUsed(int32 SkillIndex)
{
	if (FlashUse.IsValidIndex(SkillIndex)) FlashUse[SkillIndex] = 0.15f;
}

void USkillBarWidget::HandleSkillFailed(int32 SkillIndex, ETaijutsuFailReason Reason)
{
	if (FlashFail.IsValidIndex(SkillIndex)) FlashFail[SkillIndex] = 0.3f;
}

void USkillBarWidget::HandleSkillUnlocked(int32 SkillIndex)
{
	if (!Taijutsu.IsValid() || !Taijutsu->Skills.IsValidIndex(SkillIndex)) return;

	if (FlashUnlock.IsValidIndex(SkillIndex)) FlashUnlock[SkillIndex] = 3.f;
	Banner->SetText(FText::Format(NSLOCTEXT("SkillBar", "Unlocked", "Nouvelle technique : {0}  [{1}]"),
		Taijutsu->Skills[SkillIndex].Name, UTaijutsuComponent::GetSlotKeyLabel(SkillIndex)));
	BannerTime = 4.f;
}

// ---------------------------------------------------------------------------
// Mise à jour
// ---------------------------------------------------------------------------
void USkillBarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Time += InDeltaTime;

	if (!Taijutsu.IsValid())
	{
		if (UTaijutsuComponent* Comp = FindComponent()) BindToComponent(Comp);
		if (!Taijutsu.IsValid()) return;
	}
	UTaijutsuComponent* Comp = Taijutsu.Get();

	// Bannière
	if (BannerTime > 0.f)
	{
		BannerTime -= InDeltaTime;
		BannerBox->SetVisibility(BannerTime > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		BannerBox->SetRenderOpacity(FMath::Clamp(BannerTime, 0.f, 1.f));
	}

	const float Pulse = 0.5f + 0.5f * FMath::Sin(Time * 6.f);

	for (int32 i = 0; i < SlotBoxes.Num() && i < Comp->Skills.Num(); ++i)
	{
		const FTaijutsuSkill& Skill = Comp->Skills[i];
		const bool bUnlocked = Comp->IsSkillUnlocked(i);
		const float Remaining = Comp->GetCooldownRemaining(i);

		FlashFail[i] = FMath::Max(0.f, FlashFail[i] - InDeltaTime);
		FlashUse[i] = FMath::Max(0.f, FlashUse[i] - InDeltaTime);
		FlashUnlock[i] = FMath::Max(0.f, FlashUnlock[i] - InDeltaTime);

		// Verrou
		LockOverlays[i]->SetVisibility(bUnlocked ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

		// Icône : grisée si verrouillée, bleutée si pas assez d'endurance
		FLinearColor Tint = FLinearColor::White;
		if (!bUnlocked) Tint = FLinearColor(0.3f, 0.3f, 0.3f);
		else if (!Comp->HasEnoughStamina(i)) Tint = FLinearColor(0.45f, 0.5f, 0.85f);
		Icons[i]->SetColorAndOpacity(Tint);

		// Recharge
		CooldownBars[i]->SetPercent(bUnlocked ? Comp->GetCooldownPercent(i) : 0.f);
		if (bUnlocked && Remaining > 0.f)
		{
			CooldownTexts[i]->SetText(Remaining >= 10.f ? FText::AsNumber(FMath::CeilToInt(Remaining))
			                                            : FText::FromString(FString::Printf(TEXT("%.1f"), Remaining)));
		}
		else
		{
			CooldownTexts[i]->SetText(FText::GetEmpty());
		}

		// Cadre : couleur de la technique, rouge en cas d'échec, doré au déblocage, pulsation pour les portes
		FLinearColor Outline = bUnlocked ? Skill.Color : FLinearColor(0.2f, 0.17f, 0.15f);
		float Width = 2.f;
		if (bUnlocked && Remaining <= 0.f && Comp->HasEnoughStamina(i)) Width = 2.5f;
		if (Skill.Type == ETaijutsuSkillType::Gates && Comp->IsGatesActive())
		{
			Outline = FLinearColor::LerpUsingHSV(Skill.Color, FLinearColor::White, Pulse * 0.6f);
			Width = 3.5f;
		}
		if (FlashUnlock[i] > 0.f)
		{
			Outline = FLinearColor::LerpUsingHSV(KLUI::Accent, FLinearColor::White, Pulse);
			Width = 4.f;
		}
		if (FlashFail[i] > 0.f)
		{
			Outline = FLinearColor(1.f, 0.15f, 0.1f);
			Width = 3.f;
		}
		Frames[i]->SetBrush(MakeRoundedBrush(FLinearColor(0.022f, 0.016f, 0.012f, 0.9f), Outline, 8.f, Width));

		// Petit "pop" à l'appui
		const float Scale = 1.f + 0.12f * (FlashUse[i] / 0.15f);
		SlotBoxes[i]->SetRenderScale(FVector2D(Scale, Scale));
	}
}
