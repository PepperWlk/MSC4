#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TaijutsuComponent.h"
#include "SkillBarWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UProgressBar;
class USizeBox;
class UHorizontalBox;
class UTexture2D;

/**
 * Barre de techniques façon MMO : une case par technique, avec la touche,
 * un cadenas + le niveau requis tant qu'elle est verrouillée, et le temps de recharge.
 * Entièrement construite en C++ : il suffit de l'ajouter dans WBP_HUD.
 */
UCLASS()
class KENSHILIKE_API USkillBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkillBar")
	float SlotSize = 58.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkillBar")
	float SlotSpacing = 6.f;

	/** Nombre de cases affichées dans l'éditeur (en jeu : une par technique). */
	UPROPERTY(EditAnywhere, Category = "SkillBar")
	int32 PreviewSlots = 9;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

	void BuildTree(int32 NumSlots);
	void BindToComponent(UTaijutsuComponent* Comp);
	UTaijutsuComponent* FindComponent() const;
	void RefreshTooltips();

	UFUNCTION()
	void HandleSkillUsed(int32 SkillIndex);

	UFUNCTION()
	void HandleSkillFailed(int32 SkillIndex, ETaijutsuFailReason Reason);

	UFUNCTION()
	void HandleSkillUnlocked(int32 SkillIndex);

	static UTexture2D* MakeSkillIcon(ETaijutsuSkillType Type, FLinearColor Color);
	static UTexture2D* MakeLockIcon();

	UPROPERTY(Transient)
	TWeakObjectPtr<UTaijutsuComponent> Taijutsu;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Banner;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> BannerBox;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Row;

	// Éléments de chaque case
	UPROPERTY(Transient) TArray<TObjectPtr<USizeBox>> SlotBoxes;
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> Frames;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> Icons;
	UPROPERTY(Transient) TArray<TObjectPtr<UProgressBar>> CooldownBars;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> CooldownTexts;
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> LockOverlays;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> LockTexts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> GeneratedTextures;

	TArray<float> FlashFail;     // temps restant du flash rouge
	TArray<float> FlashUse;      // temps restant de l'effet d'appui
	TArray<float> FlashUnlock;   // temps restant de la lueur de déblocage
	float BannerTime = 0.f;
	float Time = 0.f;
	bool bIconsBuilt = false;
};
