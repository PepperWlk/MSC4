#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InventoryScreenWidget.generated.h"

class UInventoryScreenWidget;
class UInventoryComponent;
class UItemDefinitionBase;
class UImage;
class UTextBlock;
class USizeBox;
class UUniformGridPanel;
class UScrollBox;
class UEditableText;
class UButton;
class UVerticalBox;
class UHorizontalBox;
class UTexture2D;

/**
 * Une case de l'inventaire ou d'équipement : fond sombre, icône, quantité, contour orange quand sélectionnée.
 * Clic = sélection, glisser-déposer = déplacer / équiper, double-clic ou clic droit = équiper.
 */
UCLASS()
class KENSHILIKE_API UInventorySlotTile : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UInventoryScreenWidget* InOwner, int32 InIndex, float InSize, int32 InEquipSlot = 0);
	void SetItem(UItemDefinitionBase* InItem, int32 InQuantity, bool bInEquipped = false);
	void SetSelected(bool bInSelected);

	int32 GetIndex() const { return Index; }
	int32 GetEquipSlot() const { return EquipSlot; }
	bool IsEquipTile() const { return EquipSlot > 0; }
	UItemDefinitionBase* GetItem() const { return Item.Get(); }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragEnter(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

	void UpdateVisuals();

	TWeakObjectPtr<UInventoryScreenWidget> Owner;
	TWeakObjectPtr<UItemDefinitionBase> Item;
	int32 Index = INDEX_NONE;
	int32 EquipSlot = 0;
	int32 Quantity = 0;
	float Size = 76.f;
	bool bSelected = false;
	bool bHovered = false;
	bool bEquipped = false;
	float HoverAlpha = 0.f;

	UPROPERTY(Transient) TObjectPtr<UImage> Glow;
	UPROPERTY(Transient) TObjectPtr<UImage> Placeholder;
	UPROPERTY(Transient) TObjectPtr<UImage> Icon;
	UPROPERTY(Transient) TObjectPtr<UImage> Ring;
	UPROPERTY(Transient) TObjectPtr<UImage> EquippedDot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> QuantityText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LabelText;
};

/** Onglet de catégorie (icône + soulignement). */
UCLASS()
class KENSHILIKE_API UInventoryTabWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UInventoryScreenWidget* InOwner, int32 InCategory, UTexture2D* InIcon, const FText& InTooltip);
	void SetActive(bool bInActive);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override { bHovered = true; }
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override { bHovered = false; }

	TWeakObjectPtr<UInventoryScreenWidget> Owner;
	TObjectPtr<UTexture2D> IconTexture;
	int32 Category = 0;
	bool bActive = false;
	bool bHovered = false;
	float Anim = 0.f;

	UPROPERTY(Transient) TObjectPtr<UImage> IconImage;
	UPROPERTY(Transient) TObjectPtr<UImage> Underline;
	UPROPERTY(Transient) TObjectPtr<UImage> Halo;
};

/**
 * Écran d'inventaire complet, construit en C++ (il suffit de le poser dans WBP_Inventory) :
 * titre peint, poids, recherche, grille de cases, onglets de catégories, bourse d'or,
 * emplacements d'équipement, fiche de l'objet sélectionné et statistiques du personnage.
 * Se rafraîchit tout seul à l'ouverture et quand l'inventaire change.
 */
UCLASS()
class KENSHILIKE_API UInventoryScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventaire")
	int32 Columns = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventaire")
	float SlotSize = 78.f;

	/** Recharge tout l'affichage (appelé automatiquement à l'ouverture). */
	UFUNCTION(BlueprintCallable, Category = "Inventaire")
	void Refresh();

	// Appelés par les cases et les onglets
	void HandleTileClicked(UInventorySlotTile* Tile);
	void HandleTileActivated(UInventorySlotTile* Tile);   // double-clic / clic droit : équiper
	void HandleTileDrop(UInventorySlotTile* Source, UInventorySlotTile* Target);
	void SetCategory(int32 InCategory);
	bool CanDragFromGrid() const { return !IsFiltered(); }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	void BuildTree();
	UWidget* BuildLeftColumn();
	UWidget* BuildRightColumn();
	UWidget* BuildDetailsCard();
	UWidget* MakeStatRow(const FText& Label, TObjectPtr<UTextBlock>& OutValue);
	UWidget* MakeStrokeBar(float Width, float Height, const FLinearColor& Color, TObjectPtr<USizeBox>& OutFill);

	void RebuildGrid();
	void RefreshDetails();
	void RefreshStats();
	void RefreshEquipment();
	void ShowMessage(const FText& Message, bool bError);

	bool IsFiltered() const;
	bool PassesFilter(const UItemDefinitionBase* Item) const;
	bool EquipItem(UItemDefinitionBase* Item);
	UItemDefinitionBase* GetEquipped(int32 EquipSlot) const;
	UItemDefinitionBase* GetSelectedItem() const;

	APawn* GetPawn() const;
	UInventoryComponent* GetInventory();
	void BindInventory(UInventoryComponent* Inv);

	UFUNCTION() void HandleInventoryChanged();
	UFUNCTION() void HandleSearchChanged(const FText& Text);
	UFUNCTION() void HandleEquipClicked();

	TWeakObjectPtr<UInventoryComponent> Inventory;

	int32 SelectedIndex = INDEX_NONE;
	int32 Category = 0;
	FString SearchText;
	bool bDirty = true;
	uint64 LastTickFrame = 0;
	float DisplayedGold = 0.f;
	float MessageTime = 0.f;
	float Time = 0.f;

	UPROPERTY(Transient) TObjectPtr<UUniformGridPanel> Grid;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> GridScroll;
	UPROPERTY(Transient) TArray<TObjectPtr<UInventorySlotTile>> Tiles;
	UPROPERTY(Transient) TArray<TObjectPtr<UInventoryTabWidget>> Tabs;
	UPROPERTY(Transient) TMap<int32, TObjectPtr<UInventorySlotTile>> EquipTiles;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> WeightText;
	UPROPERTY(Transient) TObjectPtr<USizeBox> WeightFill;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> GoldText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> EmptyText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(Transient) TObjectPtr<UEditableText> SearchBox;

	// Fiche de l'objet
	UPROPERTY(Transient) TObjectPtr<UWidget> DetailsBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DetailsHint;
	UPROPERTY(Transient) TObjectPtr<UInventorySlotTile> DetailsTile;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DetailsName;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DetailsSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DetailsStats;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DetailsDesc;
	UPROPERTY(Transient) TObjectPtr<UButton> EquipButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> EquipButtonText;

	// Personnage
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LevelText;
	UPROPERTY(Transient) TObjectPtr<USizeBox> XPFill;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> XPText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatHealth;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatStamina;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatDamage;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatDefense;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatXPGain;

	float WeightBarWidth = 300.f;
	float XPBarWidth = 260.f;
};
