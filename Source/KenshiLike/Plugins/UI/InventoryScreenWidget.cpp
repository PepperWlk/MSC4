#include "InventoryScreenWidget.h"
#include "KLUIStyle.h"
#include "../Inventory/InventoryComponent.h"
#include "../Inventory/Crafting/ItemDefinitionBase.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/DragDropOperation.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableText.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "Inventaire"

using namespace KLUI;

namespace
{
	UOverlaySlot* AddToOverlay(UOverlay* Overlay, UWidget* W, EHorizontalAlignment H, EVerticalAlignment V, FMargin Pad = FMargin(0.f))
	{
		UOverlaySlot* S = Overlay->AddChildToOverlay(W);
		S->SetHorizontalAlignment(H);
		S->SetVerticalAlignment(V);
		S->SetPadding(Pad);
		return S;
	}

	UHorizontalBoxSlot* AddToRow(UHorizontalBox* Box, UWidget* W, EVerticalAlignment V = VAlign_Center, FMargin Pad = FMargin(0.f), bool bFill = false)
	{
		UHorizontalBoxSlot* S = Box->AddChildToHorizontalBox(W);
		S->SetVerticalAlignment(V);
		S->SetPadding(Pad);
		if (bFill) S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		return S;
	}

	UVerticalBoxSlot* AddToColumn(UVerticalBox* Box, UWidget* W, EHorizontalAlignment H = HAlign_Fill, FMargin Pad = FMargin(0.f), bool bFill = false)
	{
		UVerticalBoxSlot* S = Box->AddChildToVerticalBox(W);
		S->SetHorizontalAlignment(H);
		S->SetPadding(Pad);
		if (bFill) S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		return S;
	}

	USpacer* MakeSpacer(UWidgetTree* Tree, float W, float H)
	{
		USpacer* S = Tree->ConstructWidget<USpacer>(USpacer::StaticClass());
		S->SetSize(FVector2D(W, H));
		return S;
	}

	UImage* MakeImage(UWidgetTree* Tree, const FSlateBrush& Brush)
	{
		UImage* Img = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		Img->SetBrush(Brush);
		return Img;
	}

	ETex EquipIcon(int32 Slot)
	{
		switch (Slot)
		{
		case 1:  return ETex::EqHead;
		case 2:  return ETex::EqBody;
		case 3:  return ETex::EqWeapon;
		default: return ETex::EqAccessory;
		}
	}

	FText ItemName(const UItemDefinitionBase* Item)
	{
		if (!Item) return FText::GetEmpty();
		const FText Name = Item->GetDisplayName();
		return Name.IsEmpty() ? FText::FromString(Item->GetName()) : Name;
	}

	UTexture2D* ItemIcon(const UItemDefinitionBase* Item)
	{
		return Item ? Item->GetIcon() : nullptr;
	}

	// Onglets : catégorie affichée -> E_ItemType (-1 = tout)
	constexpr int32 CategoryTypes[] = {-1, 0, 2, 1, 3};
}

// =============================================================================
// Case
// =============================================================================
void UInventorySlotTile::Setup(UInventoryScreenWidget* InOwner, int32 InIndex, float InSize, int32 InEquipSlot)
{
	Owner = InOwner;
	Index = InIndex;
	Size = InSize;
	EquipSlot = InEquipSlot;
	SetVisibility(InOwner ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);
}

TSharedRef<SWidget> UInventorySlotTile::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(Size);
		Box->SetHeightOverride(Size);
		WidgetTree->RootWidget = Box;

		UOverlay* O = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Box->SetContent(O);

		AddToOverlay(O, MakeImage(WidgetTree, BoxBrush(GetTexture(ETex::Slot), FMargin(0.3f))), HAlign_Fill, VAlign_Fill);

		Glow = MakeImage(WidgetTree, ImageBrush(GetTexture(ETex::SoftGlow), FVector2D(Size, Size)));
		AddToOverlay(O, Glow, HAlign_Fill, VAlign_Fill, FMargin(Size * 0.1f));

		const float LabelSpace = IsEquipTile() ? Size * 0.16f : 0.f;
		Placeholder = MakeImage(WidgetTree, ImageBrush(GetTexture(EquipIcon(EquipSlot)), FVector2D(Size * 0.42f, Size * 0.42f), FLinearColor(1.f, 1.f, 1.f, 0.16f)));
		AddToOverlay(O, Placeholder, HAlign_Center, VAlign_Center, FMargin(0.f, 0.f, 0.f, LabelSpace));

		Icon = MakeImage(WidgetTree, ImageBrush(nullptr, FVector2D(Size * 0.68f, Size * 0.68f)));
		AddToOverlay(O, Icon, HAlign_Center, VAlign_Center, FMargin(0.f, 0.f, 0.f, LabelSpace));

		Ring = MakeImage(WidgetTree, BoxBrush(GetTexture(ETex::SlotRing), FMargin(0.3f), FLinearColor::Transparent));
		Ring->SetVisibility(ESlateVisibility::HitTestInvisible);
		AddToOverlay(O, Ring, HAlign_Fill, VAlign_Fill);

		EquippedDot = MakeImage(WidgetTree, ImageBrush(GetTexture(ETex::Dot), FVector2D(9.f, 9.f), Accent));
		EquippedDot->SetToolTipText(LOCTEXT("EquippedTip", "Équipé"));
		AddToOverlay(O, EquippedDot, HAlign_Right, VAlign_Top, FMargin(0.f, 7.f, 7.f, 0.f));

		QuantityText = MakeText(WidgetTree, FText::GetEmpty(), 13, Text);
		AddToOverlay(O, QuantityText, HAlign_Right, VAlign_Bottom, FMargin(0.f, 0.f, 8.f, 5.f));

		LabelText = MakeText(WidgetTree, EquipSlotName(EquipSlot), 10, TextFaint, TEXT("Regular"));
		AddToOverlay(O, LabelText, HAlign_Center, VAlign_Bottom, FMargin(0.f, 0.f, 0.f, 7.f));

		UpdateVisuals();
	}
	return Super::RebuildWidget();
}

void UInventorySlotTile::SetItem(UItemDefinitionBase* InItem, int32 InQuantity, bool bInEquipped)
{
	Item = InItem;
	Quantity = InItem ? InQuantity : 0;
	bEquipped = bInEquipped;
	UpdateVisuals();
}

void UInventorySlotTile::SetSelected(bool bInSelected)
{
	bSelected = bInSelected;
}

void UInventorySlotTile::UpdateVisuals()
{
	if (!Icon) return;

	UItemDefinitionBase* Def = Item.Get();
	UTexture2D* Tex = ItemIcon(Def);

	Icon->SetBrush(ImageBrush(Tex, FVector2D(Size * 0.68f, Size * 0.68f)));
	Icon->SetVisibility(Def && Tex ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Placeholder->SetVisibility(IsEquipTile() && !Def ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	if (Def)
	{
		const int32 Rarity = Def->GetRarityIndex();
		FLinearColor C = RarityColor(Rarity);
		C.A = Rarity > 0 ? 0.32f : 0.1f;
		Glow->SetColorAndOpacity(C);
		Glow->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		Glow->SetVisibility(ESlateVisibility::Collapsed);
	}

	QuantityText->SetText(Quantity > 1 ? Number(Quantity) : FText::GetEmpty());
	EquippedDot->SetVisibility(bEquipped && !IsEquipTile() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	LabelText->SetVisibility(IsEquipTile() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	LabelText->SetColorAndOpacity(FSlateColor(Def ? AccentBright : TextFaint));

	if (Def)
	{
		const FText Stats = Def->GetStatsText();
		SetToolTipText(Stats.IsEmpty() ? ItemName(Def) : FText::Format(LOCTEXT("TileTip", "{0}\n{1}"), ItemName(Def), Stats));
	}
	else
	{
		SetToolTipText(IsEquipTile() ? EquipSlotName(EquipSlot) : FText::GetEmpty());
	}
}

void UInventorySlotTile::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	HoverAlpha = FMath::FInterpTo(HoverAlpha, bHovered ? 1.f : 0.f, InDeltaTime, 14.f);

	if (!Ring) return;
	FLinearColor C = FLinearColor::Transparent;
	if (bSelected)
	{
		C = Accent;
	}
	else if (HoverAlpha > 0.01f)
	{
		C = FLinearColor(1.f, 0.92f, 0.85f, 0.35f * HoverAlpha);
	}
	Ring->SetColorAndOpacity(C);
}

FReply UInventorySlotTile::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!Owner.IsValid()) return FReply::Unhandled();

	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		Owner->HandleTileActivated(this);
		return FReply::Handled();
	}
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		Owner->HandleTileClicked(this);
		if (Item.IsValid() && !IsEquipTile())
		{
			return UWidgetBlueprintLibrary::DetectDragIfPressed(InMouseEvent, this, EKeys::LeftMouseButton).NativeReply;
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply UInventorySlotTile::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Owner.IsValid() && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		Owner->HandleTileActivated(this);
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

void UInventorySlotTile::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	bHovered = Owner.IsValid();
}

void UInventorySlotTile::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	bHovered = false;
}

void UInventorySlotTile::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
	UDragDropOperation* Op = NewObject<UDragDropOperation>(this);
	Op->Payload = this;
	Op->Pivot = EDragPivot::CenterCenter;

	UImage* Visual = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Visual->SetBrush(ImageBrush(ItemIcon(Item.Get()), FVector2D(Size * 0.75f, Size * 0.75f)));
	Visual->SetRenderOpacity(0.85f);
	Op->DefaultDragVisual = Visual;
	OutOperation = Op;
}

bool UInventorySlotTile::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	bHovered = false;
	UInventorySlotTile* Source = InOperation ? Cast<UInventorySlotTile>(InOperation->Payload) : nullptr;
	if (Source && Owner.IsValid())
	{
		Owner->HandleTileDrop(Source, this);
		return true;
	}
	return false;
}

void UInventorySlotTile::NativeOnDragEnter(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	bHovered = Owner.IsValid();
}

void UInventorySlotTile::NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	bHovered = false;
}

// =============================================================================
// Onglet
// =============================================================================
void UInventoryTabWidget::Setup(UInventoryScreenWidget* InOwner, int32 InCategory, UTexture2D* InIcon, const FText& InTooltip)
{
	Owner = InOwner;
	Category = InCategory;
	IconTexture = InIcon;
	SetToolTipText(InTooltip);
	SetVisibility(ESlateVisibility::Visible);
}

void UInventoryTabWidget::SetActive(bool bInActive)
{
	bActive = bInActive;
}

TSharedRef<SWidget> UInventoryTabWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(62.f);
		Box->SetHeightOverride(62.f);
		WidgetTree->RootWidget = Box;

		UOverlay* O = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Box->SetContent(O);

		// Zone cliquable transparente
		UBorder* Hit = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Hit->SetBrushColor(FLinearColor::Transparent);
		AddToOverlay(O, Hit, HAlign_Fill, VAlign_Fill);

		Halo = MakeImage(WidgetTree, ImageBrush(GetTexture(ETex::SoftGlow), FVector2D(70.f, 70.f), FLinearColor::Transparent));
		Halo->SetVisibility(ESlateVisibility::HitTestInvisible);
		AddToOverlay(O, Halo, HAlign_Center, VAlign_Center, FMargin(0.f, 0.f, 0.f, 6.f));

		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Col->SetVisibility(ESlateVisibility::HitTestInvisible);
		IconImage = MakeImage(WidgetTree, ImageBrush(IconTexture, FVector2D(34.f, 34.f), TextDim));
		AddToColumn(Col, IconImage, HAlign_Center);
		FSlateBrush UnderlineBrush = RoundedBrush(Accent, FLinearColor::Transparent, 2.f, 0.f);
		UnderlineBrush.ImageSize = FVector2D(28.f, 3.f);
		Underline = MakeImage(WidgetTree, UnderlineBrush);
		AddToColumn(Col, Underline, HAlign_Center, FMargin(0.f, 9.f, 0.f, 0.f));
		AddToOverlay(O, Col, HAlign_Center, VAlign_Center);
	}
	return Super::RebuildWidget();
}

void UInventoryTabWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Anim = FMath::FInterpTo(Anim, bActive ? 1.f : (bHovered ? 0.45f : 0.f), InDeltaTime, 12.f);
	if (!IconImage) return;

	IconImage->SetColorAndOpacity(FMath::Lerp(TextDim, Accent, Anim));
	Underline->SetRenderOpacity(bActive ? Anim : 0.f);
	FLinearColor H = Accent;
	H.A = 0.35f * Anim;
	Halo->SetColorAndOpacity(H);
}

FReply UInventoryTabWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Owner.IsValid() && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		Owner->SetCategory(Category);
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

// =============================================================================
// Écran
// =============================================================================
TSharedRef<SWidget> UInventoryScreenWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UInventoryScreenWidget::BuildTree()
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("InventoryRoot"));
	WidgetTree->RootWidget = Root;

	// Voile sur le jeu (bloque aussi les clics)
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.5f));
	AddToOverlay(Root, Dim, HAlign_Fill, VAlign_Fill);

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	AddToOverlay(Root, Scale, HAlign_Fill, VAlign_Fill, FMargin(24.f));

	USizeBox* PanelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	PanelBox->SetWidthOverride(1480.f);
	PanelBox->SetHeightOverride(820.f);
	Scale->SetContent(PanelBox);

	UOverlay* PanelO = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	PanelBox->SetContent(PanelO);

	AddToOverlay(PanelO, MakeImage(WidgetTree, ImageBrush(GetTexture(ETex::Backdrop), FVector2D(1480.f, 820.f))), HAlign_Fill, VAlign_Fill);

	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FLinearColor FrameColor = Accent;
	FrameColor.A = 0.3f;
	Frame->SetBrush(RoundedBrush(FLinearColor::Transparent, FrameColor, 16.f, 1.5f));
	Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddToOverlay(PanelO, Frame, HAlign_Fill, VAlign_Fill, FMargin(20.f));

	UHorizontalBox* Content = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToOverlay(PanelO, Content, HAlign_Fill, VAlign_Fill, FMargin(78.f, 44.f, 64.f, 40.f));

	AddToRow(Content, BuildLeftColumn(), VAlign_Fill);
	AddToRow(Content, MakeSpacer(WidgetTree, 64.f, 1.f));
	AddToRow(Content, BuildRightColumn(), VAlign_Fill, FMargin(0.f), true);

	SetCategory(0);
	RebuildGrid();
	RefreshDetails();
}

UWidget* UInventoryScreenWidget::MakeStrokeBar(float Width, float Height, const FLinearColor& Color, TObjectPtr<USizeBox>& OutFill)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(Width);
	Box->SetHeightOverride(Height);

	UOverlay* O = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	Box->SetContent(O);
	AddToOverlay(O, MakeImage(WidgetTree, StrokeBrush(Height, FLinearColor(0.f, 0.f, 0.f, 0.6f))), HAlign_Fill, VAlign_Fill);

	OutFill = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	OutFill->SetWidthOverride(0.f);
	OutFill->SetContent(MakeImage(WidgetTree, StrokeBrush(Height, Color)));
	AddToOverlay(O, OutFill, HAlign_Left, VAlign_Fill);
	return Box;
}

UWidget* UInventoryScreenWidget::BuildLeftColumn()
{
	const float GridWidth = Columns * (SlotSize + 12.f) + 22.f;

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(GridWidth);
	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Box->SetContent(Col);

	// --- Titre peint ---
	UOverlay* Header = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	UImage* Stroke = MakeImage(WidgetTree, StrokeBrush(86.f, FLinearColor(0.f, 0.f, 0.f, 0.9f)));
	Stroke->SetDesiredSizeOverride(FVector2D(GridWidth + 40.f, 86.f));
	AddToOverlay(Header, Stroke, HAlign_Left, VAlign_Center, FMargin(-46.f, 0.f, 0.f, 0.f));

	UHorizontalBox* TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock* Title = MakeText(WidgetTree, LOCTEXT("Title", "INVENTAIRE"), 50, Text, TEXT("Bold"));
	Title->SetRenderShear(FVector2D(-12.f, 0.f));
	AddToRow(TitleRow, Title, VAlign_Center);
	UTextBlock* Sub = MakeText(WidgetTree, LOCTEXT("Sub", "Objets"), 15, Accent);
	AddToRow(TitleRow, Sub, VAlign_Bottom, FMargin(18.f, 0.f, 0.f, 14.f));
	AddToOverlay(Header, TitleRow, HAlign_Left, VAlign_Center, FMargin(2.f, 0.f, 0.f, 0.f));
	AddToColumn(Col, Header, HAlign_Fill, FMargin(0.f, 0.f, 0.f, 14.f));

	// --- Poids + recherche ---
	UHorizontalBox* Tools = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	UOverlay* Weight = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	FLinearColor WeightColor = Accent;
	WeightColor.A = 0.45f;
	AddToOverlay(Weight, MakeStrokeBar(WeightBarWidth, 30.f, WeightColor, WeightFill), HAlign_Left, VAlign_Center);
	WeightText = MakeText(WidgetTree, FText::GetEmpty(), 12, Text);
	AddToOverlay(Weight, WeightText, HAlign_Right, VAlign_Center, FMargin(0.f, 0.f, 92.f, 0.f));
	Weight->SetToolTipText(LOCTEXT("WeightTip", "Poids transporté / capacité"));
	AddToRow(Tools, Weight, VAlign_Center);

	AddToRow(Tools, MakeSpacer(WidgetTree, 1.f, 1.f), VAlign_Center, FMargin(0.f), true);

	USizeBox* SearchSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	SearchSize->SetWidthOverride(210.f);
	SearchSize->SetHeightOverride(32.f);
	UBorder* SearchFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	SearchFrame->SetBrush(RoundedBrush(FLinearColor(0.f, 0.f, 0.f, 0.45f), FLinearColor(1.f, 1.f, 1.f, 0.22f), 16.f, 1.f));
	SearchFrame->SetPadding(FMargin(14.f, 0.f, 10.f, 0.f));
	SearchFrame->SetVerticalAlignment(VAlign_Center);
	UHorizontalBox* SearchRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	SearchBox = WidgetTree->ConstructWidget<UEditableText>(UEditableText::StaticClass());
	FEditableTextStyle EditStyle = FCoreStyle::Get().GetWidgetStyle<FEditableTextStyle>("NormalEditableText");
	EditStyle.SetFont(Font(12, TEXT("Regular")));
	EditStyle.SetColorAndOpacity(FSlateColor(Text));
	SearchBox->SetWidgetStyle(EditStyle);
	SearchBox->SetHintText(LOCTEXT("SearchHint", "Rechercher…"));
	SearchBox->OnTextChanged.AddDynamic(this, &UInventoryScreenWidget::HandleSearchChanged);
	AddToRow(SearchRow, SearchBox, VAlign_Center, FMargin(0.f), true);
	AddToRow(SearchRow, MakeImage(WidgetTree, ImageBrush(GetTexture(ETex::Search), FVector2D(16.f, 16.f), TextDim)), VAlign_Center, FMargin(6.f, 0.f, 0.f, 0.f));
	SearchFrame->SetContent(SearchRow);
	SearchSize->SetContent(SearchFrame);
	AddToRow(Tools, SearchSize, VAlign_Center);

	AddToColumn(Col, Tools, HAlign_Fill, FMargin(0.f, 0.f, 0.f, 14.f));

	// --- Grille ---
	USizeBox* GridSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	GridSize->SetHeightOverride(4.f * (SlotSize + 12.f) + 6.f);
	UOverlay* GridO = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	GridSize->SetContent(GridO);

	GridScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	FScrollBarStyle BarStyle = FCoreStyle::Get().GetWidgetStyle<FScrollBarStyle>("ScrollBar");
	const FSlateBrush Thumb = RoundedBrush(Accent, FLinearColor::Transparent, 3.f, 0.f);
	const FSlateBrush ThumbHover = RoundedBrush(AccentBright, FLinearColor::Transparent, 3.f, 0.f);
	BarStyle.SetNormalThumbImage(Thumb);
	BarStyle.SetHoveredThumbImage(ThumbHover);
	BarStyle.SetDraggedThumbImage(ThumbHover);
	BarStyle.SetVerticalBackgroundImage(RoundedBrush(FLinearColor(1.f, 1.f, 1.f, 0.06f), FLinearColor::Transparent, 3.f, 0.f));
	BarStyle.SetVerticalTopSlotImage(FSlateNoResource());
	BarStyle.SetVerticalBottomSlotImage(FSlateNoResource());
	GridScroll->SetWidgetBarStyle(BarStyle);
	GridScroll->SetScrollbarThickness(FVector2D(6.f, 6.f));
	GridScroll->SetScrollbarPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	GridScroll->SetAlwaysShowScrollbar(true);
	AddToOverlay(GridO, GridScroll, HAlign_Fill, VAlign_Fill);

	Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass());
	Grid->SetSlotPadding(FMargin(6.f));
	Grid->SetMinDesiredSlotWidth(SlotSize);
	Grid->SetMinDesiredSlotHeight(SlotSize);
	GridScroll->AddChild(Grid);

	EmptyText = MakeText(WidgetTree, LOCTEXT("Empty", "Aucun objet"), 14, TextDim, TEXT("Regular"));
	EmptyText->SetVisibility(ESlateVisibility::Collapsed);
	AddToOverlay(GridO, EmptyText, HAlign_Center, VAlign_Center);

	AddToColumn(Col, GridSize, HAlign_Fill, FMargin(-6.f, 0.f, 0.f, 0.f));

	// --- Onglets ---
	UHorizontalBox* TabRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	const ETex TabIcons[] = {ETex::CatAll, ETex::CatWeapon, ETex::CatConsumable, ETex::CatArmor, ETex::CatMaterial};
	const FText TabNames[] = {LOCTEXT("TabAll", "Tout"), LOCTEXT("TabWeapon", "Armes"), LOCTEXT("TabCons", "Consommables"),
	                          LOCTEXT("TabArmor", "Armures"), LOCTEXT("TabMat", "Matériaux")};
	for (int32 i = 0; i < UE_ARRAY_COUNT(TabIcons); ++i)
	{
		UInventoryTabWidget* Tab = CreateWidget<UInventoryTabWidget>(this, UInventoryTabWidget::StaticClass());
		Tab->Setup(this, i, GetTexture(TabIcons[i]), TabNames[i]);
		AddToRow(TabRow, Tab, VAlign_Center, FMargin(0.f, 0.f, 22.f, 0.f));
		Tabs.Add(Tab);
	}
	AddToColumn(Col, TabRow, HAlign_Left, FMargin(10.f, 18.f, 0.f, 0.f));

	return Box;
}

UWidget* UInventoryScreenWidget::BuildRightColumn()
{
	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

	// --- Haut : message + bourse ---
	UHorizontalBox* Top = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	MessageText = MakeText(WidgetTree, FText::GetEmpty(), 13, Text, TEXT("Regular"));
	AddToRow(Top, MessageText, VAlign_Bottom, FMargin(0.f, 0.f, 0.f, 6.f), true);

	UVerticalBox* Wallet = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UTextBlock* WalletLabel = MakeText(WidgetTree, LOCTEXT("Wallet", "BOURSE"), 11, TextDim);
	FSlateFontInfo LabelFont = Font(11);
	LabelFont.LetterSpacing = 260;
	WalletLabel->SetFont(LabelFont);
	AddToColumn(Wallet, WalletLabel, HAlign_Right);
	UHorizontalBox* GoldRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	GoldText = MakeText(WidgetTree, FText::AsNumber(0), 28, Text);
	AddToRow(GoldRow, GoldText, VAlign_Center);
	AddToRow(GoldRow, MakeImage(WidgetTree, ImageBrush(GetTexture(ETex::Coin), FVector2D(30.f, 30.f))), VAlign_Center, FMargin(10.f, 0.f, 0.f, 0.f));
	AddToColumn(Wallet, GoldRow, HAlign_Right);
	Wallet->SetToolTipText(LOCTEXT("WalletTip", "Or possédé (ne prend pas de place dans le sac)"));
	AddToRow(Top, Wallet, VAlign_Top);
	AddToColumn(Col, Top, HAlign_Fill, FMargin(0.f, 6.f, 0.f, 22.f));

	// --- Milieu : équipement autour de la fiche ---
	UHorizontalBox* Middle = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	auto MakeEquipColumn = [this](std::initializer_list<int32> SlotsList)
	{
		UVerticalBox* EqCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		for (int32 EqSlot : SlotsList)
		{
			UInventorySlotTile* Tile = CreateWidget<UInventorySlotTile>(this, UInventorySlotTile::StaticClass());
			Tile->Setup(this, INDEX_NONE, 96.f, EqSlot);
			AddToColumn(EqCol, Tile, HAlign_Center, FMargin(0.f, 0.f, 0.f, 16.f));
			EquipTiles.Add(EqSlot, Tile);
		}
		return EqCol;
	};

	AddToRow(Middle, MakeEquipColumn({1, 2, 3}), VAlign_Top);
	AddToRow(Middle, BuildDetailsCard(), VAlign_Fill, FMargin(24.f, 0.f, 24.f, 16.f), true);
	AddToRow(Middle, MakeEquipColumn({4, 5}), VAlign_Top);
	AddToColumn(Col, Middle, HAlign_Fill, FMargin(0.f), true);

	UTextBlock* Hint = MakeText(WidgetTree,
		LOCTEXT("Hint", "Clic : sélectionner   •   Glisser : déplacer / équiper   •   Double-clic ou clic droit : équiper"),
		11, TextFaint, TEXT("Regular"), false);
	AddToColumn(Col, Hint, HAlign_Right);
	return Col;
}

UWidget* UInventoryScreenWidget::MakeStatRow(const FText& Label, TObjectPtr<UTextBlock>& OutValue)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(Row, MakeText(WidgetTree, Label, 13, TextDim, TEXT("Regular")), VAlign_Center, FMargin(0.f), true);
	OutValue = MakeText(WidgetTree, FText::GetEmpty(), 13, Text);
	AddToRow(Row, OutValue, VAlign_Center);
	return Row;
}

UWidget* UInventoryScreenWidget::BuildDetailsCard()
{
	UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Card->SetBrush(RoundedBrush(FLinearColor(0.f, 0.f, 0.f, 0.4f), FLinearColor(1.f, 1.f, 1.f, 0.07f), 14.f, 1.f));
	Card->SetPadding(FMargin(26.f, 22.f));

	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Card->SetContent(Col);

	// --- Objet sélectionné ---
	USizeBox* DetailsArea = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	DetailsArea->SetMinDesiredHeight(230.f);
	UOverlay* DetailsO = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	DetailsArea->SetContent(DetailsO);

	DetailsHint = MakeText(WidgetTree, LOCTEXT("NoSel", "Sélectionne un objet pour voir ses détails."), 13, TextDim, TEXT("Regular"));
	AddToOverlay(DetailsO, DetailsHint, HAlign_Center, VAlign_Center);

	UVerticalBox* Details = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	DetailsBox = Details;
	UHorizontalBox* HeadRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	DetailsTile = CreateWidget<UInventorySlotTile>(this, UInventorySlotTile::StaticClass());
	DetailsTile->Setup(nullptr, INDEX_NONE, 84.f);
	AddToRow(HeadRow, DetailsTile, VAlign_Center);
	UVerticalBox* NameCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	DetailsName = MakeText(WidgetTree, FText::GetEmpty(), 22, Text);
	AddToColumn(NameCol, DetailsName, HAlign_Left);
	DetailsSub = MakeText(WidgetTree, FText::GetEmpty(), 12, TextDim, TEXT("Regular"));
	AddToColumn(NameCol, DetailsSub, HAlign_Left, FMargin(0.f, 4.f, 0.f, 0.f));
	AddToRow(HeadRow, NameCol, VAlign_Center, FMargin(18.f, 0.f, 0.f, 0.f), true);
	AddToColumn(Details, HeadRow);

	DetailsStats = MakeText(WidgetTree, FText::GetEmpty(), 13, Text, TEXT("Regular"));
	DetailsStats->SetAutoWrapText(true);
	AddToColumn(Details, DetailsStats, HAlign_Fill, FMargin(0.f, 14.f, 0.f, 0.f));
	DetailsDesc = MakeText(WidgetTree, FText::GetEmpty(), 12, TextDim, TEXT("Italic"));
	DetailsDesc->SetAutoWrapText(true);
	AddToColumn(Details, DetailsDesc, HAlign_Fill, FMargin(0.f, 8.f, 0.f, 0.f));

	USizeBox* ButtonSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ButtonSize->SetWidthOverride(170.f);
	ButtonSize->SetHeightOverride(38.f);
	EquipButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle ButtonStyle;
	ButtonStyle.SetNormal(RoundedBrush(Accent, FLinearColor::Transparent, 6.f, 0.f));
	ButtonStyle.SetHovered(RoundedBrush(AccentBright, FLinearColor::Transparent, 6.f, 0.f));
	ButtonStyle.SetPressed(RoundedBrush(AccentDark, FLinearColor::Transparent, 6.f, 0.f));
	ButtonStyle.SetDisabled(RoundedBrush(FLinearColor(1.f, 1.f, 1.f, 0.08f), FLinearColor(1.f, 1.f, 1.f, 0.15f), 6.f, 1.f));
	ButtonStyle.SetNormalPadding(FMargin(0.f));
	ButtonStyle.SetPressedPadding(FMargin(0.f, 1.f, 0.f, 0.f));
	EquipButton->SetStyle(ButtonStyle);
	EquipButtonText = MakeText(WidgetTree, LOCTEXT("Equip", "ÉQUIPER"), 14, Panel, TEXT("Bold"), false);
	EquipButton->AddChild(EquipButtonText);
	EquipButton->OnClicked.AddDynamic(this, &UInventoryScreenWidget::HandleEquipClicked);
	ButtonSize->SetContent(EquipButton);
	AddToColumn(Details, ButtonSize, HAlign_Left, FMargin(0.f, 16.f, 0.f, 0.f));

	AddToOverlay(DetailsO, Details, HAlign_Fill, VAlign_Top);
	AddToColumn(Col, DetailsArea);

	// --- Séparateur ---
	UBorder* Line = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FLinearColor LineColor = Accent;
	LineColor.A = 0.25f;
	Line->SetBrushColor(LineColor);
	USizeBox* LineSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	LineSize->SetHeightOverride(1.f);
	LineSize->SetContent(Line);
	AddToColumn(Col, LineSize, HAlign_Fill, FMargin(0.f, 10.f, 0.f, 16.f));

	// --- Personnage ---
	UHorizontalBox* CharHead = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock* CharTitle = MakeText(WidgetTree, LOCTEXT("Char", "PERSONNAGE"), 12, Accent);
	FSlateFontInfo CharFont = Font(12);
	CharFont.LetterSpacing = 220;
	CharTitle->SetFont(CharFont);
	AddToRow(CharHead, CharTitle, VAlign_Center, FMargin(0.f), true);
	LevelText = MakeText(WidgetTree, FText::GetEmpty(), 16, Text);
	AddToRow(CharHead, LevelText, VAlign_Center);
	AddToColumn(Col, CharHead);

	UHorizontalBox* XPRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(XPRow, MakeStrokeBar(XPBarWidth, 14.f, Accent, XPFill), VAlign_Center);
	XPText = MakeText(WidgetTree, FText::GetEmpty(), 11, TextDim, TEXT("Regular"));
	AddToRow(XPRow, XPText, VAlign_Center, FMargin(12.f, 0.f, 0.f, 0.f));
	AddToColumn(Col, XPRow, HAlign_Fill, FMargin(0.f, 10.f, 0.f, 12.f));

	const FMargin RowPad(0.f, 3.f);
	AddToColumn(Col, MakeStatRow(LOCTEXT("SHealth", "Vie"), StatHealth), HAlign_Fill, RowPad);
	AddToColumn(Col, MakeStatRow(LOCTEXT("SStamina", "Endurance"), StatStamina), HAlign_Fill, RowPad);
	AddToColumn(Col, MakeStatRow(LOCTEXT("SDamage", "Dégâts"), StatDamage), HAlign_Fill, RowPad);
	AddToColumn(Col, MakeStatRow(LOCTEXT("SDefense", "Défense"), StatDefense), HAlign_Fill, RowPad);
	AddToColumn(Col, MakeStatRow(LOCTEXT("SXP", "Gain d'XP"), StatXPGain), HAlign_Fill, RowPad);

	return Card;
}

// -----------------------------------------------------------------------------
// Données
// -----------------------------------------------------------------------------
APawn* UInventoryScreenWidget::GetPawn() const
{
	if (APawn* Pawn = GetOwningPlayerPawn()) return Pawn;
	return GetWorld() ? UGameplayStatics::GetPlayerPawn(this, 0) : nullptr;
}

UInventoryComponent* UInventoryScreenWidget::GetInventory()
{
	if (!Inventory.IsValid())
	{
		const APawn* Pawn = GetPawn();
		BindInventory(Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr);
	}
	return Inventory.Get();
}

void UInventoryScreenWidget::BindInventory(UInventoryComponent* Inv)
{
	if (Inventory.IsValid())
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UInventoryScreenWidget::HandleInventoryChanged);
	}
	Inventory = Inv;
	if (Inv)
	{
		Inv->OnInventoryChanged.AddUniqueDynamic(this, &UInventoryScreenWidget::HandleInventoryChanged);
		DisplayedGold = Inv->Gold;
		bDirty = true;
	}
}

void UInventoryScreenWidget::HandleInventoryChanged()
{
	bDirty = true;
}

UItemDefinitionBase* UInventoryScreenWidget::GetEquipped(int32 EquipSlot) const
{
	const UActorComponent* Equipment = FindComponentWithFunction(GetPawn(), TEXT("EquipItem"));
	if (!Equipment) return nullptr;

	const FArrayProperty* ArrayProp = CastField<FArrayProperty>(Equipment->GetClass()->FindPropertyByName(TEXT("Equipped")));
	const FObjectPropertyBase* Inner = ArrayProp ? CastField<FObjectPropertyBase>(ArrayProp->Inner) : nullptr;
	if (!Inner) return nullptr;

	FScriptArrayHelper Helper(ArrayProp, ArrayProp->ContainerPtrToValuePtr<void>(Equipment));
	if (!Helper.IsValidIndex(EquipSlot)) return nullptr;
	return Cast<UItemDefinitionBase>(Inner->GetObjectPropertyValue(Helper.GetRawPtr(EquipSlot)));
}

bool UInventoryScreenWidget::EquipItem(UItemDefinitionBase* Item)
{
	if (!Item) return false;
	const int32 EquipSlot = Item->GetEquipSlotIndex();
	if (EquipSlot <= 0)
	{
		ShowMessage(LOCTEXT("NotEquip", "Cet objet ne s'équipe pas."), true);
		return false;
	}
	if (GetEquipped(EquipSlot) == Item)
	{
		ShowMessage(FText::Format(LOCTEXT("Already", "{0} est déjà équipé."), ItemName(Item)), false);
		return false;
	}

	UActorComponent* Equipment = FindComponentWithFunction(GetPawn(), TEXT("EquipItem"));
	UFunction* Func = Equipment ? Equipment->FindFunction(TEXT("EquipItem")) : nullptr;
	if (!Func)
	{
		ShowMessage(LOCTEXT("NoEquipComp", "Aucun composant d'équipement sur le personnage."), true);
		return false;
	}

	uint8* Params = static_cast<uint8*>(FMemory_Alloca(FMath::Max<int32>(Func->ParmsSize, 1)));
	FMemory::Memzero(Params, Func->ParmsSize);
	for (TFieldIterator<FProperty> It(Func); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
	{
		if (const FObjectPropertyBase* ObjProp = CastField<FObjectPropertyBase>(*It))
		{
			ObjProp->SetObjectPropertyValue_InContainer(Params, Item);
			break;
		}
	}
	Equipment->ProcessEvent(Func, Params);

	ShowMessage(FText::Format(LOCTEXT("Equipped", "Équipé : {0} ({1})"), ItemName(Item), EquipSlotName(EquipSlot)), false);
	bDirty = true;
	return true;
}

UItemDefinitionBase* UInventoryScreenWidget::GetSelectedItem() const
{
	const UInventoryComponent* Inv = Inventory.Get();
	if (!Inv || !Inv->GetSlots().IsValidIndex(SelectedIndex)) return nullptr;
	const FInventoryItem& ItemSlot = Inv->GetSlots()[SelectedIndex];
	return ItemSlot.IsEmpty() ? nullptr : ItemSlot.ItemDefinition.Get();
}

bool UInventoryScreenWidget::IsFiltered() const
{
	return Category != 0 || !SearchText.IsEmpty();
}

bool UInventoryScreenWidget::PassesFilter(const UItemDefinitionBase* Item) const
{
	if (!Item) return false;
	const int32 WantedType = CategoryTypes[FMath::Clamp(Category, 0, (int32)UE_ARRAY_COUNT(CategoryTypes) - 1)];
	if (WantedType >= 0 && Item->GetItemTypeIndex() != WantedType) return false;
	return SearchText.IsEmpty() || ItemName(Item).ToString().Contains(SearchText, ESearchCase::IgnoreCase);
}

// -----------------------------------------------------------------------------
// Rafraîchissement
// -----------------------------------------------------------------------------
void UInventoryScreenWidget::Refresh()
{
	if (UInventoryComponent* Inv = GetInventory())
	{
		Inv->MigrateCurrencyToWallet();
	}
	RebuildGrid();
	RefreshEquipment();
	RefreshDetails();
	RefreshStats();
	bDirty = false;
}

void UInventoryScreenWidget::RebuildGrid()
{
	if (!Grid) return;
	Grid->ClearChildren();

	const UInventoryComponent* Inv = Inventory.Get();
	TArray<int32> Shown;
	if (Inv)
	{
		const TArray<FInventoryItem>& Slots = Inv->GetSlots();
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			if (!IsFiltered() || (!Slots[i].IsEmpty() && PassesFilter(Slots[i].ItemDefinition)))
			{
				Shown.Add(i);
			}
		}
	}
	else
	{
		for (int32 i = 0; i < 20; ++i) Shown.Add(i); // aperçu dans l'éditeur
	}

	for (int32 Pos = 0; Pos < Shown.Num(); ++Pos)
	{
		if (!Tiles.IsValidIndex(Pos))
		{
			UInventorySlotTile* NewTile = CreateWidget<UInventorySlotTile>(this, UInventorySlotTile::StaticClass());
			NewTile->Setup(this, INDEX_NONE, SlotSize);
			Tiles.Add(NewTile);
		}
		UInventorySlotTile* Tile = Tiles[Pos];
		const int32 SlotIndex = Shown[Pos];
		Tile->Setup(this, SlotIndex, SlotSize);

		UItemDefinitionBase* Def = nullptr;
		int32 Qty = 0;
		if (Inv && Inv->GetSlots().IsValidIndex(SlotIndex) && !Inv->GetSlots()[SlotIndex].IsEmpty())
		{
			Def = Inv->GetSlots()[SlotIndex].ItemDefinition;
			Qty = Inv->GetSlots()[SlotIndex].Quantity;
		}
		const bool bIsEquipped = Def && Def->GetEquipSlotIndex() > 0 && GetEquipped(Def->GetEquipSlotIndex()) == Def;
		Tile->SetItem(Def, Qty, bIsEquipped);
		Tile->SetSelected(SlotIndex == SelectedIndex);
		Grid->AddChildToUniformGrid(Tile, Pos / Columns, Pos % Columns);
	}

	if (EmptyText)
	{
		EmptyText->SetVisibility(Inv && Shown.Num() == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UInventoryScreenWidget::RefreshEquipment()
{
	for (TPair<int32, TObjectPtr<UInventorySlotTile>>& Pair : EquipTiles)
	{
		if (Pair.Value) Pair.Value->SetItem(GetEquipped(Pair.Key), 1, true);
	}
}

void UInventoryScreenWidget::RefreshDetails()
{
	if (!DetailsBox) return;
	UItemDefinitionBase* Item = GetSelectedItem();
	DetailsHint->SetVisibility(Item ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	DetailsBox->SetVisibility(Item ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!Item) return;

	const int32 Qty = Inventory.IsValid() ? Inventory->GetSlots()[SelectedIndex].Quantity : 1;
	DetailsTile->SetItem(Item, Qty);

	const int32 Rarity = Item->GetRarityIndex();
	DetailsName->SetText(ItemName(Item));
	DetailsName->SetColorAndOpacity(FSlateColor(Rarity > 0 ? RarityColor(Rarity) : Text));

	FNumberFormattingOptions WeightFmt;
	WeightFmt.SetMaximumFractionalDigits(1);
	const float Weight = Item->GetItemWeight();
	FText Sub = FText::Format(LOCTEXT("SubLine", "{0}  •  {1}"), ItemTypeName(Item->GetItemTypeIndex()), RarityName(Rarity));
	if (Weight > 0.f)
	{
		Sub = FText::Format(LOCTEXT("SubWeight", "{0}  •  {1} kg"), Sub, FText::AsNumber(Weight, &WeightFmt));
	}
	DetailsSub->SetText(Sub);
	DetailsSub->SetColorAndOpacity(FSlateColor(Rarity > 0 ? RarityColor(Rarity) : TextDim));

	const FText Stats = Item->GetStatsText();
	DetailsStats->SetText(Stats);
	DetailsStats->SetVisibility(Stats.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	const FText Desc = Item->GetDescriptionText();
	DetailsDesc->SetText(Desc);
	DetailsDesc->SetVisibility(Desc.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

	const int32 EquipSlot = Item->GetEquipSlotIndex();
	const bool bIsEquipped = EquipSlot > 0 && GetEquipped(EquipSlot) == Item;
	EquipButton->GetParent()->SetVisibility(EquipSlot > 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	EquipButton->SetIsEnabled(!bIsEquipped);
	EquipButtonText->SetText(bIsEquipped ? LOCTEXT("IsEquipped", "ÉQUIPÉ") : LOCTEXT("Equip", "ÉQUIPER"));
	EquipButtonText->SetColorAndOpacity(FSlateColor(bIsEquipped ? TextDim : Panel));
}

void UInventoryScreenWidget::RefreshStats()
{
	const APawn* Pawn = GetPawn();
	if (!Pawn || !LevelText) return;

	const double Level = ReadActorNumber(Pawn, TEXT("Level"), 1.0);
	const double XP = ReadActorNumber(Pawn, TEXT("CurrentXP"));
	const double XPNext = FMath::Max(1.0, ReadActorNumber(Pawn, TEXT("XPToNext"), 100.0));
	LevelText->SetText(FText::Format(LOCTEXT("Lvl", "Niv. {0}"), Number(Level)));
	XPFill->SetWidthOverride(XPBarWidth * static_cast<float>(FMath::Clamp(XP / XPNext, 0.0, 1.0)));
	XPText->SetText(FText::Format(LOCTEXT("XPLine", "{0} / {1} XP"), Number(XP), Number(XPNext)));

	StatHealth->SetText(FText::Format(LOCTEXT("Frac", "{0} / {1}"),
		Number(ReadActorNumber(Pawn, TEXT("CurrentHealth"))), Number(ReadActorNumber(Pawn, TEXT("MaxHealth"), 100.0))));
	StatStamina->SetText(FText::Format(LOCTEXT("Frac", "{0} / {1}"),
		Number(ReadActorNumber(Pawn, TEXT("CurrentStamina"))), Number(ReadActorNumber(Pawn, TEXT("MaxStamina"), 100.0))));

	const double Dmg = (ReadActorNumber(Pawn, TEXT("DamageMultiplier"), 1.0) - 1.0) * 100.0;
	StatDamage->SetText(FText::Format(LOCTEXT("Pct", "{0}{1} %"), FText::FromString(Dmg >= 0 ? TEXT("+") : TEXT("")), Number(Dmg)));
	StatDefense->SetText(FText::Format(LOCTEXT("PctPlain", "{0} %"), Number(ReadActorNumber(Pawn, TEXT("DefensePercent")))));
	const double XPGain = (ReadActorNumber(Pawn, TEXT("XPGainMultiplier"), 1.0) - 1.0) * 100.0;
	StatXPGain->SetText(FText::Format(LOCTEXT("Pct", "{0}{1} %"), FText::FromString(XPGain >= 0 ? TEXT("+") : TEXT("")), Number(XPGain)));

	if (const UInventoryComponent* Inv = Inventory.Get())
	{
		const float Weight = Inv->GetTotalWeight();
		const float MaxW = FMath::Max(1.f, Inv->MaxWeight);
		FNumberFormattingOptions Fmt;
		Fmt.SetMaximumFractionalDigits(1);
		WeightText->SetText(FText::Format(LOCTEXT("Weight", "{0}   |   {1} kg"), FText::AsNumber(Weight, &Fmt), FText::AsNumber(MaxW, &Fmt)));
		WeightText->SetColorAndOpacity(FSlateColor(Weight > MaxW ? Danger : Text));
		WeightFill->SetWidthOverride(WeightBarWidth * FMath::Clamp(Weight / MaxW, 0.f, 1.f));
	}
}

void UInventoryScreenWidget::ShowMessage(const FText& Message, bool bError)
{
	if (!MessageText) return;
	MessageText->SetText(Message);
	MessageText->SetColorAndOpacity(FSlateColor(bError ? Danger : AccentBright));
	MessageTime = 3.f;
}

// -----------------------------------------------------------------------------
// Interactions
// -----------------------------------------------------------------------------
void UInventoryScreenWidget::HandleTileClicked(UInventorySlotTile* Tile)
{
	UInventoryComponent* Inv = GetInventory();
	if (!Tile || !Inv) return;

	if (Tile->IsEquipTile())
	{
		// Affiche la fiche de l'objet équipé (on cherche sa case dans le sac)
		if (UItemDefinitionBase* Item = Tile->GetItem())
		{
			SelectedIndex = Inv->GetSlots().IndexOfByPredicate([Item](const FInventoryItem& S) { return S.ItemDefinition == Item; });
		}
	}
	else
	{
		const int32 Clicked = Tile->GetIndex();
		const bool bClickedEmpty = !Inv->GetSlots().IsValidIndex(Clicked) || Inv->GetSlots()[Clicked].IsEmpty();

		if (Clicked == SelectedIndex)
		{
			SelectedIndex = INDEX_NONE;
		}
		else if (bClickedEmpty && GetSelectedItem() && !IsFiltered())
		{
			// Clic sur une case vide avec un objet sélectionné : on l'y déplace
			Inv->SwapItems(SelectedIndex, Clicked);
			SelectedIndex = Clicked;
		}
		else
		{
			SelectedIndex = bClickedEmpty ? INDEX_NONE : Clicked;
		}
	}

	for (UInventorySlotTile* T : Tiles)
	{
		if (T) T->SetSelected(T->GetIndex() == SelectedIndex);
	}
	RefreshDetails();
}

void UInventoryScreenWidget::HandleTileActivated(UInventorySlotTile* Tile)
{
	if (!Tile) return;
	if (Tile->IsEquipTile())
	{
		if (Tile->GetItem())
		{
			ShowMessage(LOCTEXT("SwapHint", "Équipe un autre objet pour le remplacer."), false);
		}
		return;
	}
	EquipItem(Tile->GetItem());
}

void UInventoryScreenWidget::HandleTileDrop(UInventorySlotTile* Source, UInventorySlotTile* Target)
{
	UInventoryComponent* Inv = GetInventory();
	if (!Source || !Target || Source == Target || !Inv) return;

	if (Target->IsEquipTile())
	{
		UItemDefinitionBase* Item = Source->GetItem();
		if (!Item) return;
		const int32 Wanted = Item->GetEquipSlotIndex();
		// Les deux emplacements d'accessoire acceptent n'importe quel accessoire
		const bool bAccessory = (Wanted == 4 || Wanted == 5) && (Target->GetEquipSlot() == 4 || Target->GetEquipSlot() == 5);
		if (Wanted == Target->GetEquipSlot() || bAccessory)
		{
			EquipItem(Item);
		}
		else
		{
			ShowMessage(Wanted > 0 ? FText::Format(LOCTEXT("WrongSlot", "Cet objet se place dans : {0}"), EquipSlotName(Wanted))
			                       : LOCTEXT("NotEquip", "Cet objet ne s'équipe pas."), true);
		}
		return;
	}

	if (Source->IsEquipTile()) return;
	if (IsFiltered())
	{
		ShowMessage(LOCTEXT("Filtered", "Choisis l'onglet « Tout » sans recherche pour réorganiser le sac."), true);
		return;
	}
	Inv->SwapItems(Source->GetIndex(), Target->GetIndex());
	SelectedIndex = Target->GetIndex();
}

void UInventoryScreenWidget::SetCategory(int32 InCategory)
{
	Category = InCategory;
	for (UInventoryTabWidget* Tab : Tabs)
	{
		if (Tab) Tab->SetActive(Tabs.IndexOfByKey(Tab) == Category);
	}
	RebuildGrid();
}

void UInventoryScreenWidget::HandleSearchChanged(const FText& InText)
{
	SearchText = InText.ToString().TrimStartAndEnd();
	RebuildGrid();
}

void UInventoryScreenWidget::HandleEquipClicked()
{
	EquipItem(GetSelectedItem());
}

// -----------------------------------------------------------------------------
// Cycle de vie
// -----------------------------------------------------------------------------
void UInventoryScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();
	bDirty = true;
}

void UInventoryScreenWidget::NativeDestruct()
{
	BindInventory(nullptr);
	Super::NativeDestruct();
}

void UInventoryScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Time += InDeltaTime;

	// Le widget ne "tick" pas quand il est caché : un trou dans les frames = il vient de s'ouvrir
	if (GFrameCounter > LastTickFrame + 1) bDirty = true;
	LastTickFrame = GFrameCounter;

	UInventoryComponent* Inv = GetInventory();
	if (bDirty) Refresh();
	RefreshStats();

	if (Inv && GoldText)
	{
		DisplayedGold = FMath::Abs(DisplayedGold - Inv->Gold) < 0.5f ? Inv->Gold
			: FMath::FInterpTo(DisplayedGold, static_cast<float>(Inv->Gold), InDeltaTime, 8.f);
		GoldText->SetText(Number(DisplayedGold));
	}

	if (MessageTime > 0.f && MessageText)
	{
		MessageTime -= InDeltaTime;
		MessageText->SetRenderOpacity(FMath::Clamp(MessageTime, 0.f, 1.f));
	}
}

#undef LOCTEXT_NAMESPACE
