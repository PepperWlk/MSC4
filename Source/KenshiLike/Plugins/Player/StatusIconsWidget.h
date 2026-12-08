#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerStatsComponent.h"
#include "StatusIconsWidget.generated.h"

class UHorizontalBox;
class UImage;
class UTexture2D;
class UWidget;

/**
 * Rangée de petites icônes d'état (faim, fatigue, soif) à placer à côté de la barre de vie.
 * Entièrement construit en C++ : il suffit de l'ajouter dans WBP_HUD.
 * Les icônes sont dessinées par le code ; on peut les remplacer par des textures dans les réglages.
 */
UCLASS()
class KENSHILIKE_API UStatusIconsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Taille d'une icône (pixels). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Status")
	float IconSize = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Status")
	float IconSpacing = 6.f;

	/** Textures optionnelles : si vides, une icône générée est utilisée. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Status|Icons")
	TObjectPtr<UTexture2D> HungerIcon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Status|Icons")
	TObjectPtr<UTexture2D> TiredIcon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Status|Icons")
	TObjectPtr<UTexture2D> ThirstIcon;

	/** Affiche aussi l'icône de soif. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Status")
	bool bShowThirst = true;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	void BuildTree();
	UWidget* MakeIcon(EPlayerStatus Status, UTexture2D* Texture, FLinearColor Accent, const FText& Tooltip);
	UPlayerStatsComponent* FindStats() const;

	static UTexture2D* GenerateIconTexture(EPlayerStatus Status, UObject* Outer);

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Row;

	UPROPERTY(Transient)
	TMap<EPlayerStatus, TObjectPtr<UWidget>> Icons;

	/** Garde les textures générées en vie. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> GeneratedTextures;

	UPROPERTY(Transient)
	TWeakObjectPtr<UPlayerStatsComponent> Stats;

	TMap<EPlayerStatus, float> Alphas;
	float PulseTime = 0.f;
};
