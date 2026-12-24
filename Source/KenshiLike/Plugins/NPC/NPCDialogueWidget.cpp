#include "NPCDialogueWidget.h"
#include "NPCBase.h"
#include "../UI/KLUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "NPCDialogue"

namespace
{
	constexpr float LetterboxHeight = 70.f;
	constexpr float PanelWidth = 980.f;
}

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------
TSharedRef<SWidget> UNPCDialogueWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) BuildTree();
	return Super::RebuildWidget();
}

UButton* UNPCDialogueWidget::MakeButton(const FText& Label, TObjectPtr<UTextBlock>& OutText)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());

	FButtonStyle Style;
	Style.SetNormal(KLUI::RoundedBrush(FLinearColor(0.08f, 0.06f, 0.05f, 0.95f), KLUI::AccentDark, 6.f, 1.5f));
	Style.SetHovered(KLUI::RoundedBrush(KLUI::AccentDark, KLUI::Accent, 6.f, 2.f));
	Style.SetPressed(KLUI::RoundedBrush(KLUI::Accent, KLUI::AccentBright, 6.f, 2.f));
	Style.SetNormalPadding(FMargin(16.f, 7.f));
	Style.SetPressedPadding(FMargin(16.f, 8.f, 16.f, 6.f));
	Button->SetStyle(Style);

	OutText = KLUI::MakeText(WidgetTree, Label, 15, KLUI::Text);
	if (UButtonSlot* BSlot = Cast<UButtonSlot>(Button->AddChild(OutText)))
	{
		BSlot->SetHorizontalAlignment(HAlign_Center);
		BSlot->SetVerticalAlignment(VAlign_Center);
	}
	return Button;
}

void UNPCDialogueWidget::BuildTree()
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("DialogueRoot"));
	WidgetTree->RootWidget = Root;

	// Bandes cinéma
	for (const bool bTop : {true, false})
	{
		USizeBox* Bar = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Bar->SetHeightOverride(LetterboxHeight);
		UImage* Black = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Black->SetColorAndOpacity(FLinearColor::Black);
		Bar->AddChild(Black);
		if (UOverlaySlot* OSlot = Root->AddChildToOverlay(Bar))
		{
			OSlot->SetHorizontalAlignment(HAlign_Fill);
			OSlot->SetVerticalAlignment(bTop ? VAlign_Top : VAlign_Bottom);
		}
	}

	// Panneau de texte
	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	PanelSize->SetWidthOverride(PanelWidth);
	PanelSize->SetMinDesiredHeight(170.f);
	if (UOverlaySlot* OSlot = Root->AddChildToOverlay(PanelSize))
	{
		OSlot->SetHorizontalAlignment(HAlign_Center);
		OSlot->SetVerticalAlignment(VAlign_Bottom);
		OSlot->SetPadding(FMargin(0.f, 0.f, 0.f, LetterboxHeight + 24.f));
	}

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrush(KLUI::RoundedBrush(FLinearColor(KLUI::Panel.R, KLUI::Panel.G, KLUI::Panel.B, 0.9f), KLUI::AccentDark, 12.f, 2.f));
	Panel->SetPadding(FMargin(30.f, 20.f, 30.f, 18.f));
	PanelSize->AddChild(Panel);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Column);

	// Nom + trait de pinceau
	SpeakerText = KLUI::MakeText(WidgetTree, FText::GetEmpty(), 22, KLUI::Accent);
	Column->AddChildToVerticalBox(SpeakerText);

	USizeBox* StrokeSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	StrokeSize->SetWidthOverride(220.f);
	StrokeSize->SetHeightOverride(7.f);
	UImage* Stroke = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Stroke->SetBrush(KLUI::StrokeBrush(7.f, KLUI::AccentDark));
	StrokeSize->AddChild(Stroke);
	if (UVerticalBoxSlot* VSlot = Column->AddChildToVerticalBox(StrokeSize))
	{
		VSlot->SetHorizontalAlignment(HAlign_Left);
		VSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 10.f));
	}

	// Réplique
	LineText = KLUI::MakeText(WidgetTree, FText::GetEmpty(), 19, KLUI::Text, TEXT("Regular"));
	LineText->SetAutoWrapText(true);
	if (UVerticalBoxSlot* VSlot = Column->AddChildToVerticalBox(LineText))
	{
		VSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		VSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
	}

	// Aide + boutons
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Column->AddChildToVerticalBox(Row);

	HintText = KLUI::MakeText(WidgetTree, LOCTEXT("Hint", "E / Espace : continuer    Échap : quitter"), 12, KLUI::TextFaint, TEXT("Regular"), false);
	if (UHorizontalBoxSlot* HSlot = Row->AddChildToHorizontalBox(HintText))
	{
		HSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		HSlot->SetVerticalAlignment(VAlign_Center);
	}

	TradeButton = MakeButton(LOCTEXT("Trade", "Commercer"), TradeLabel);
	NextButton = MakeButton(LOCTEXT("Next", "Suite"), NextLabel);
	LeaveButton = MakeButton(LOCTEXT("Leave", "Au revoir"), LeaveLabel);
	for (UButton* B : {TradeButton.Get(), NextButton.Get(), LeaveButton.Get()})
	{
		if (UHorizontalBoxSlot* HSlot = Row->AddChildToHorizontalBox(B))
			HSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	}
}

void UNPCDialogueWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	SetVisibility(ESlateVisibility::Visible); // un clic n'importe où = suite (et ne part pas dans le jeu)

	if (NextButton) NextButton->OnClicked.AddUniqueDynamic(this, &UNPCDialogueWidget::OnNextClicked);
	if (TradeButton) TradeButton->OnClicked.AddUniqueDynamic(this, &UNPCDialogueWidget::OnTradeClicked);
	if (LeaveButton) LeaveButton->OnClicked.AddUniqueDynamic(this, &UNPCDialogueWidget::OnLeaveClicked);
}

// ---------------------------------------------------------------------------
// Contenu
// ---------------------------------------------------------------------------
void UNPCDialogueWidget::Setup(ANPCBase* InNPC)
{
	NPC = InNPC;
}

void UNPCDialogueWidget::ShowLine(const FText& Speaker, const FText& Line, bool bHasNext, bool bCanTrade)
{
	if (!SpeakerText) return; // pas encore construit

	SpeakerText->SetText(Speaker);
	FullLine = Line.ToString();
	TypedChars = 0.f;
	bTyping = CharactersPerSecond > 0.f && !FullLine.IsEmpty();
	LineText->SetText(bTyping ? FText::GetEmpty() : Line);

	NextButton->SetVisibility(bHasNext ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	TradeButton->SetVisibility(bCanTrade ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	HintText->SetText(bHasNext
		? LOCTEXT("HintNext", "E / Espace : continuer    Échap : quitter")
		: LOCTEXT("HintEnd", "E / Espace : terminer    Échap : quitter"));
}

TCHAR UNPCDialogueWidget::GetSpokenChar() const
{
	// Une syllabe toutes les 5 lettres : assez lent pour que la bouche suive
	const int32 Index = FMath::FloorToInt(TypedChars) / 5 * 5;
	return bTyping && FullLine.IsValidIndex(Index) ? FullLine[Index] : TCHAR(0);
}

bool UNPCDialogueWidget::SkipTyping()
{
	if (!bTyping) return false;
	bTyping = false;
	LineText->SetText(FText::FromString(FullLine));
	return true;
}

void UNPCDialogueWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bTyping) return;

	const int32 Before = FMath::FloorToInt(TypedChars);
	TypedChars += InDeltaTime * CharactersPerSecond;
	const int32 Shown = FMath::Min(FMath::FloorToInt(TypedChars), FullLine.Len());
	if (Shown != Before) LineText->SetText(FText::FromString(FullLine.Left(Shown)));
	if (Shown >= FullLine.Len()) bTyping = false;
}

// ---------------------------------------------------------------------------
// Entrées
// ---------------------------------------------------------------------------
FReply UNPCDialogueWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape)
	{
		OnLeaveClicked();
		return FReply::Handled();
	}
	if (Key == EKeys::E || Key == EKeys::SpaceBar || Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		OnNextClicked();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UNPCDialogueWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		OnNextClicked();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UNPCDialogueWidget::OnNextClicked()
{
	if (ANPCBase* N = NPC.Get()) N->AdvanceDialogue();
}

void UNPCDialogueWidget::OnTradeClicked()
{
	if (ANPCBase* N = NPC.Get()) N->OpenTrade();
}

void UNPCDialogueWidget::OnLeaveClicked()
{
	if (ANPCBase* N = NPC.Get()) N->EndDialogue();
}

#undef LOCTEXT_NAMESPACE
