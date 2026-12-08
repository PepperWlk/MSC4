#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Fonts/SlateFontInfo.h"

class UTexture2D;
class UTextBlock;
class UWidgetTree;
class AActor;
class UActorComponent;

/**
 * Style commun de l'interface (inventaire, HUD, barre de techniques) :
 * fond sombre chaud, accents orange, traits de pinceau, textes blancs en gras.
 * Toutes les textures sont dessinées en code au premier usage puis gardées en cache.
 */
namespace KLUI
{
	// ------------------------------------------------------------------ Couleurs
	inline const FLinearColor Accent       = FLinearColor(FColor(247, 141, 62));
	inline const FLinearColor AccentBright = FLinearColor(FColor(255, 186, 112));
	inline const FLinearColor AccentDark   = FLinearColor(FColor(150, 66, 20));
	inline const FLinearColor Text         = FLinearColor(FColor(246, 241, 234));
	inline const FLinearColor TextDim      = FLinearColor(FColor(160, 152, 144));
	inline const FLinearColor TextFaint    = FLinearColor(FColor(105, 98, 92));
	inline const FLinearColor Health       = FLinearColor(FColor(232, 52, 92));
	inline const FLinearColor Stamina      = FLinearColor(FColor(38, 184, 196));
	inline const FLinearColor Gold         = FLinearColor(FColor(255, 204, 70));
	inline const FLinearColor Panel        = FLinearColor(FColor(16, 12, 10));
	inline const FLinearColor Danger       = FLinearColor(FColor(235, 70, 55));

	/** Couleur d'une rareté (index de E_ItemRarity : Common, Uncommon, Rare, Epic, Legendary, Dev). */
	FLinearColor RarityColor(int32 Rarity);
	FText RarityName(int32 Rarity);
	FText ItemTypeName(int32 Type);
	FText EquipSlotName(int32 Slot);

	// ------------------------------------------------------------------ Textures
	enum class ETex : uint8
	{
		BrushStroke,     // trait de pinceau horizontal (blanc, à teinter)
		Backdrop,        // fond fumé orange / noir de l'inventaire
		Slot,            // case sombre (9-slice)
		SlotRing,        // contour lumineux de case (9-slice, à teinter)
		SoftGlow,        // halo doux (à teinter)
		Coin,            // pièce d'or (en couleur)
		Search,          // loupe
		Emblem,          // petit symbole devant le niveau
		CatAll, CatWeapon, CatConsumable, CatArmor, CatMaterial,
		EqHead, EqBody, EqWeapon, EqAccessory,
		Dot,
	};

	UTexture2D* GetTexture(ETex Type);

	/** Marges 9-slice du trait de pinceau : le début arrondi et la queue effilée ne sont pas étirés. */
	inline FMargin StrokeMargin() { return FMargin(0.05f, 0.f, 0.34f, 0.f); }

	/** Trait de pinceau à la hauteur voulue (les marges suivent la hauteur, la queue garde ses proportions). */
	FSlateBrush StrokeBrush(float Height, const FLinearColor& Tint);

	FSlateBrush ImageBrush(UTexture2D* Texture, const FVector2D& Size, const FLinearColor& Tint = FLinearColor::White);
	FSlateBrush BoxBrush(UTexture2D* Texture, const FMargin& Margin, const FLinearColor& Tint = FLinearColor::White);
	FSlateBrush RoundedBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Radius, float OutlineWidth);

	// ------------------------------------------------------------------ Texte
	FSlateFontInfo Font(int32 Size, FName Typeface = TEXT("Bold"));
	void StyleText(UTextBlock* Text, int32 Size, const FLinearColor& Color, FName Typeface = TEXT("Bold"), bool bShadow = true);
	UTextBlock* MakeText(UWidgetTree* Tree, const FText& Value, int32 Size, const FLinearColor& Color, FName Typeface = TEXT("Bold"), bool bShadow = true);

	/** "1 234" : nombre entier avec séparateur de milliers. */
	FText Number(double Value);

	// ------------------------------------------------------------------ Réflexion
	/** Lit une variable numérique (int, float, double, byte/enum) d'un objet, Blueprint compris. */
	bool ReadNumber(const UObject* Object, FName Property, double& OutValue);

	/** Cherche la variable sur l'acteur puis sur ses composants. */
	double ReadActorNumber(const AActor* Actor, FName Property, double Default = 0.0);

	/** Premier composant de l'acteur qui possède la fonction donnée (ex. EquipItem du BP_EquipmentComponent). */
	UActorComponent* FindComponentWithFunction(const AActor* Actor, FName Function);
}
