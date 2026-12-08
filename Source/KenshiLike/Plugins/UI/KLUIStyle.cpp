#include "KLUIStyle.h"
#include "ProceduralIcon.h"
#include "Engine/Texture2D.h"
#include "Components/TextBlock.h"
#include "Components/ActorComponent.h"
#include "Blueprint/WidgetTree.h"
#include "GameFramework/Actor.h"
#include "Styling/CoreStyle.h"
#include "UObject/GCObject.h"
#include "UObject/UnrealType.h"

namespace KLUI
{
	// =========================================================================
	// Textes de jeu
	// =========================================================================
	FLinearColor RarityColor(int32 Rarity)
	{
		switch (Rarity)
		{
		case 1:  return FLinearColor(FColor(110, 210, 90));   // Peu commun
		case 2:  return FLinearColor(FColor(70, 150, 255));   // Rare
		case 3:  return FLinearColor(FColor(185, 95, 255));   // Épique
		case 4:  return FLinearColor(FColor(255, 160, 40));   // Légendaire
		case 5:  return FLinearColor(FColor(255, 60, 90));    // Dev
		default: return FLinearColor(FColor(170, 165, 158));  // Commun
		}
	}

	FText RarityName(int32 Rarity)
	{
		switch (Rarity)
		{
		case 1:  return NSLOCTEXT("KLUI", "Uncommon", "Peu commun");
		case 2:  return NSLOCTEXT("KLUI", "Rare", "Rare");
		case 3:  return NSLOCTEXT("KLUI", "Epic", "Épique");
		case 4:  return NSLOCTEXT("KLUI", "Legendary", "Légendaire");
		case 5:  return NSLOCTEXT("KLUI", "Dev", "Dev");
		default: return NSLOCTEXT("KLUI", "Common", "Commun");
		}
	}

	FText ItemTypeName(int32 Type)
	{
		switch (Type)
		{
		case 0:  return NSLOCTEXT("KLUI", "TWeapon", "Arme");
		case 1:  return NSLOCTEXT("KLUI", "TArmor", "Armure");
		case 2:  return NSLOCTEXT("KLUI", "TConsumable", "Consommable");
		case 3:  return NSLOCTEXT("KLUI", "TMaterial", "Matériau");
		case 4:  return NSLOCTEXT("KLUI", "TQuest", "Quête");
		default: return NSLOCTEXT("KLUI", "TMisc", "Divers");
		}
	}

	FText EquipSlotName(int32 Slot)
	{
		switch (Slot)
		{
		case 1:  return NSLOCTEXT("KLUI", "EHead", "Tête");
		case 2:  return NSLOCTEXT("KLUI", "EBody", "Torse");
		case 3:  return NSLOCTEXT("KLUI", "EWeapon", "Arme");
		case 4:  return NSLOCTEXT("KLUI", "EAcc1", "Accessoire 1");
		case 5:  return NSLOCTEXT("KLUI", "EAcc2", "Accessoire 2");
		default: return FText::GetEmpty();
		}
	}

	// =========================================================================
	// Outils de dessin
	// =========================================================================
	namespace
	{
		float Hash(int32 X, int32 Y, int32 Seed)
		{
			uint32 H = static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Y) * 668265263u + static_cast<uint32>(Seed) * 2246822519u;
			H = (H ^ (H >> 13)) * 1274126177u;
			return static_cast<float>((H ^ (H >> 16)) & 0xFFFFFF) / static_cast<float>(0xFFFFFF);
		}

		float Smooth(float T) { return T * T * (3.f - 2.f * T); }

		float SmoothStep(float A, float B, float X)
		{
			return Smooth(FMath::Clamp((X - A) / (B - A), 0.f, 1.f));
		}

		float Noise1D(float X, int32 Seed)
		{
			const int32 I = FMath::FloorToInt(X);
			return FMath::Lerp(Hash(I, 0, Seed), Hash(I + 1, 0, Seed), Smooth(X - I));
		}

		float Noise2D(float X, float Y, int32 Seed)
		{
			const int32 IX = FMath::FloorToInt(X), IY = FMath::FloorToInt(Y);
			const float FX = Smooth(X - IX), FY = Smooth(Y - IY);
			const float A = FMath::Lerp(Hash(IX, IY, Seed), Hash(IX + 1, IY, Seed), FX);
			const float B = FMath::Lerp(Hash(IX, IY + 1, Seed), Hash(IX + 1, IY + 1, Seed), FX);
			return FMath::Lerp(A, B, FY);
		}

		float Fbm(float X, float Y, int32 Seed)
		{
			float Sum = 0.f, Amp = 0.5f;
			for (int32 O = 0; O < 5; ++O)
			{
				Sum += Amp * Noise2D(X, Y, Seed + O * 17);
				X *= 2.03f; Y *= 2.03f; Amp *= 0.5f;
			}
			return Sum;
		}

		UTexture2D* MakeTexture(int32 W, int32 H, const TArray<FLinearColor>& Pixels)
		{
			UTexture2D* Texture = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
			if (!Texture) return nullptr;
			Texture->SRGB = true;
			Texture->Filter = TF_Bilinear;
			Texture->LODGroup = TEXTUREGROUP_UI;
			Texture->AddressX = TA_Clamp;
			Texture->AddressY = TA_Clamp;

			FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
			FColor* Dest = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
			for (int32 i = 0; i < W * H; ++i)
			{
				Dest[i] = Pixels[i].ToFColor(true);
			}
			Mip.BulkData.Unlock();
			Texture->UpdateResource();
			return Texture;
		}

		// ---------------------------------------------------------------------
		// Trait de pinceau : bord irrégulier, début arrondi, queue en poils effilochés
		// ---------------------------------------------------------------------
		UTexture2D* DrawBrushStroke()
		{
			const int32 W = 512, H = 64, Seed = 7;
			const float TailStart = 0.66f;
			TArray<FLinearColor> Px;
			Px.SetNumZeroed(W * H);

			for (int32 Y = 0; Y < H; ++Y)
			{
				const float V = (Y + 0.5f) / H;
				const float DV = (V - 0.5f) * 2.f;             // -1 (haut) .. 1 (bas)
				const int32 Row = FMath::FloorToInt(V * H * 0.55f); // un "poil" tous les ~2 px

				for (int32 X = 0; X < W; ++X)
				{
					const float U = (X + 0.5f) / W;

					// Épaisseur qui ondule légèrement
					float T = 0.70f + (Noise1D(U * 6.f, Seed) - 0.5f) * 0.12f + (Noise1D(U * 29.f, Seed + 1) - 0.5f) * 0.05f;
					T *= FMath::Sqrt(FMath::Clamp(U / 0.03f, 0.f, 1.f));    // attaque arrondie
					const float Tail = SmoothStep(TailStart, 1.f, U);
					T *= 1.f - 0.4f * Tail;                                   // la queue s'amincit
					T += (Noise1D(U * 70.f, DV < 0.f ? Seed + 2 : Seed + 3) - 0.5f) * 0.06f; // bords rugueux

					float Alpha = FMath::Clamp((T - FMath::Abs(DV)) * H * 0.5f / 1.3f + 0.5f, 0.f, 1.f);

					// Poils : chaque rangée s'arrête à une distance différente
					float RowEnd = TailStart + 0.05f + (1.f - TailStart - 0.05f) * (0.25f + 0.75f * Hash(Row, 0, Seed + 4));
					RowEnd -= (1.f - TailStart) * 0.45f * DV * DV;
					Alpha *= 1.f - SmoothStep(RowEnd - 0.05f, RowEnd, U);

					// Trous de pinceau sec dans la queue
					const float Dry = Noise2D(U * 22.f, Row * 0.9f, Seed + 5);
					Alpha *= 1.f - Tail * SmoothStep(0.5f, 0.72f, Dry) * 0.85f;

					// Stries de peinture
					const float B = 0.80f + 0.20f * Noise2D(U * 3.f, Row * 0.7f, Seed + 6);
					Px[Y * W + X] = FLinearColor(B, B, B, Alpha);
				}
			}
			return MakeTexture(W, H, Px);
		}

		// ---------------------------------------------------------------------
		// Fond fumé : noir chaud avec des lueurs orange sur les bords
		// ---------------------------------------------------------------------
		UTexture2D* DrawBackdrop()
		{
			const int32 W = 480, H = 270;
			TArray<FLinearColor> Px;
			Px.SetNumZeroed(W * H);

			const FLinearColor Base(FColor(14, 10, 8));
			const FLinearColor Mid(FColor(46, 24, 14));
			const FLinearColor Glow(FColor(196, 86, 28));

			auto Blob = [](float U, float V, float CU, float CV, float RU, float RV)
			{
				const float DU = (U - CU) / RU, DVv = (V - CV) / RV;
				return FMath::Exp(-(DU * DU + DVv * DVv));
			};

			for (int32 Y = 0; Y < H; ++Y)
			{
				for (int32 X = 0; X < W; ++X)
				{
					const float U = (X + 0.5f) / W, V = (Y + 0.5f) / H;
					const float Smoke = Fbm(U * 4.f, V * 2.6f, 11);
					const float Wisps = Fbm(U * 9.f + Smoke * 2.f, V * 5.f, 23);

					float G = 0.f;
					G += 0.95f * Blob(U, V, -0.02f, 0.62f, 0.20f, 0.55f);   // bord gauche
					G += 0.40f * Blob(U, V, 0.52f, 0.48f, 0.22f, 0.30f);    // halo central
					G += 0.85f * Blob(U, V, 1.02f, 1.02f, 0.22f, 0.40f);    // coin bas droit
					G += 0.25f * Blob(U, V, 0.80f, 0.10f, 0.25f, 0.20f);    // haut droit discret
					G *= 0.45f + 0.95f * Smoke + 0.35f * (Wisps - 0.5f);
					G = FMath::Clamp(G, 0.f, 1.f);

					const float Haze = FMath::Clamp(0.55f * Smoke * (1.f - V * 0.4f), 0.f, 1.f);
					FLinearColor C = FMath::Lerp(Base, Mid, Haze);
					C = FMath::Lerp(C, Glow, G * G * 0.9f + G * 0.1f);

					// Vignette légère
					const float Vig = 1.f - 0.35f * FMath::Square(FMath::Abs(U - 0.5f) * 2.f) * FMath::Abs(V - 0.5f) * 2.f;
					C *= Vig;
					C.A = 0.97f;
					Px[Y * W + X] = C;
				}
			}
			return MakeTexture(W, H, Px);
		}

		// ---------------------------------------------------------------------
		// Case d'inventaire et son contour
		// ---------------------------------------------------------------------
		constexpr float SlotHalf = 0.44f;

		UTexture2D* DrawSlot()
		{
			const int32 S = 64;
			TArray<FLinearColor> Px;
			Px.SetNumZeroed(S * S);
			for (int32 Y = 0; Y < S; ++Y)
			{
				for (int32 X = 0; X < S; ++X)
				{
					const FVector2f P((X + 0.5f) / S, (Y + 0.5f) / S);
					const float D = ProceduralIcon::Box(P, {0.5f, 0.5f}, {SlotHalf, SlotHalf}, 0.08f) * S; // en pixels
					const float Cover = FMath::Clamp(0.5f - D, 0.f, 1.f);
					const float Shadow = FMath::Clamp(1.f - FMath::Max(D, 0.f) / 3.5f, 0.f, 1.f) * 0.35f; // ombre douce autour

					const float Grad = FMath::Lerp(1.15f, 0.8f, P.Y);
					FLinearColor C = FLinearColor(FColor(22, 18, 16)) * Grad;
					const float Edge = FMath::Clamp(1.f - FMath::Abs(D + 1.f) / 1.2f, 0.f, 1.f); // liseré intérieur
					C = FMath::Lerp(C, FLinearColor(FColor(90, 80, 72)), Edge * 0.35f);

					const float A = Cover * 0.86f + (1.f - Cover) * Shadow;
					Px[Y * S + X] = Cover > 0.f ? FLinearColor(C.R, C.G, C.B, A) : FLinearColor(0.f, 0.f, 0.f, A);
				}
			}
			return MakeTexture(S, S, Px);
		}

		UTexture2D* DrawSlotRing()
		{
			const int32 S = 64;
			TArray<FLinearColor> Px;
			Px.SetNumZeroed(S * S);
			for (int32 Y = 0; Y < S; ++Y)
			{
				for (int32 X = 0; X < S; ++X)
				{
					const FVector2f P((X + 0.5f) / S, (Y + 0.5f) / S);
					const float D = ProceduralIcon::Box(P, {0.5f, 0.5f}, {SlotHalf, SlotHalf}, 0.08f) * S;
					const float Line = FMath::Clamp(1.2f - FMath::Abs(D + 0.6f), 0.f, 1.f);
					const float Glow = FMath::Exp(-FMath::Abs(D) / 2.2f) * 0.55f;
					const float A = FMath::Clamp(FMath::Max(Line, Glow), 0.f, 1.f);
					Px[Y * S + X] = FLinearColor(1.f, 1.f, 1.f, A);
				}
			}
			return MakeTexture(S, S, Px);
		}

		UTexture2D* DrawSoftGlow()
		{
			const int32 S = 64;
			TArray<FLinearColor> Px;
			Px.SetNumZeroed(S * S);
			for (int32 Y = 0; Y < S; ++Y)
			{
				for (int32 X = 0; X < S; ++X)
				{
					const float DX = ((X + 0.5f) / S - 0.5f) * 2.f, DY = ((Y + 0.5f) / S - 0.5f) * 2.f;
					const float R = FMath::Clamp(FMath::Sqrt(DX * DX + DY * DY), 0.f, 1.f);
					Px[Y * S + X] = FLinearColor(1.f, 1.f, 1.f, FMath::Square(1.f - R));
				}
			}
			return MakeTexture(S, S, Px);
		}

		// ---------------------------------------------------------------------
		// Icônes (blanches, teintées à l'affichage)
		// ---------------------------------------------------------------------
		using namespace ProceduralIcon;
		const FLinearColor White(1.f, 1.f, 1.f, 1.f);

		void Sword(FIconCanvas& C, FVector2f From, FVector2f To, float W)
		{
			const FVector2f Dir = (To - From).GetSafeNormal();
			const FVector2f Side(-Dir.Y, Dir.X);
			const FVector2f GuardC = From + (To - From) * 0.28f;
			// lame
			C.Fill(White, [=](const FVector2f& P) { return Segment(P, GuardC, To - Dir * 0.1f, W); });
			C.Fill(White, [=](const FVector2f& P) { return Triangle(P, To - Dir * 0.12f + Side * W, To - Dir * 0.12f - Side * W, To); });
			// garde + poignée + pommeau
			C.Fill(White, [=](const FVector2f& P) { return Segment(P, GuardC + Side * 0.15f, GuardC - Side * 0.15f, W * 0.75f); });
			C.Fill(White, [=](const FVector2f& P) { return Segment(P, From + Dir * 0.04f, GuardC, W * 0.6f); });
			C.Fill(White, [=](const FVector2f& P) { return Circle(P, From, W * 1.1f); });
		}

		UTexture2D* DrawIcon(ETex Type)
		{
			FIconCanvas C(64);
			switch (Type)
			{
			case ETex::Coin:
			{
				const FLinearColor Rim(FColor(176, 104, 18)), Face(FColor(250, 196, 52)), Inner(FColor(232, 160, 30)), Shine(FColor(255, 240, 170));
				C.Fill(Rim, [](const FVector2f& P) { return Circle(P, {0.5f, 0.5f}, 0.44f); });
				C.Fill(Face, [](const FVector2f& P) { return Circle(P, {0.5f, 0.48f}, 0.39f); });
				C.Fill(Inner, [](const FVector2f& P) { return Ring(P, {0.5f, 0.48f}, 0.28f, 0.035f); });
				C.Fill(Inner, [](const FVector2f& P) { return Box(P, {0.5f, 0.48f}, {0.08f, 0.08f}, 0.02f); });
				C.Fill(FLinearColor(Shine.R, Shine.G, Shine.B, 0.8f), [](const FVector2f& P) { return Ellipse(P, {0.37f, 0.3f}, 0.11f, 0.05f, -35.f); });
				break;
			}
			case ETex::Search:
				C.Fill(White, [](const FVector2f& P) { return Ring(P, {0.42f, 0.42f}, 0.22f, 0.055f); });
				C.Fill(White, [](const FVector2f& P) { return Segment(P, {0.6f, 0.6f}, {0.82f, 0.82f}, 0.07f); });
				break;

			case ETex::Emblem:
				// Spirale stylisée : anneau ouvert + crochet + point
				C.Fill(White, [](const FVector2f& P)
				{
					return FMath::Max(Ring(P, {0.5f, 0.5f}, 0.34f, 0.06f), -Box(P, {0.78f, 0.3f}, {0.14f, 0.12f}));
				});
				C.Fill(White, [](const FVector2f& P) { return Ring(P, {0.5f, 0.5f}, 0.17f, 0.05f); });
				C.Fill(White, [](const FVector2f& P) { return Segment(P, {0.67f, 0.5f}, {0.9f, 0.18f}, 0.05f); });
				C.Fill(White, [](const FVector2f& P) { return Circle(P, {0.5f, 0.5f}, 0.05f); });
				break;

			case ETex::CatAll:
				for (const FVector2f Ctr : {FVector2f(0.32f, 0.32f), FVector2f(0.68f, 0.32f), FVector2f(0.32f, 0.68f), FVector2f(0.68f, 0.68f)})
				{
					C.Fill(White, [=](const FVector2f& P) { return Box(P, Ctr, {0.14f, 0.14f}, 0.04f); });
				}
				break;

			case ETex::CatWeapon:
			case ETex::EqWeapon:
				Sword(C, {0.2f, 0.8f}, {0.84f, 0.16f}, 0.05f);
				break;

			case ETex::CatConsumable:
				// Bol fumant
				C.Fill(White, [](const FVector2f& P) { return FMath::Max(Circle(P, {0.5f, 0.5f}, 0.34f), 0.52f - P.Y); });
				C.Fill(White, [](const FVector2f& P) { return Box(P, {0.5f, 0.86f}, {0.16f, 0.04f}, 0.02f); });
				C.Fill(White, [](const FVector2f& P) { return Box(P, {0.5f, 0.5f}, {0.38f, 0.035f}, 0.02f); });
				for (float X : {0.38f, 0.5f, 0.62f})
				{
					C.Fill(White, [=](const FVector2f& P) { return Segment(P, {X, 0.18f}, {X + 0.03f, 0.38f}, 0.025f); });
				}
				break;

			case ETex::CatArmor:
			case ETex::EqBody:
				// Plastron
				C.Fill(White, [](const FVector2f& P)
				{
					const float Body = FMath::Min(Box(P, {0.5f, 0.45f}, {0.27f, 0.22f}, 0.05f),
					                             Triangle(P, {0.23f, 0.6f}, {0.77f, 0.6f}, {0.5f, 0.88f}));
					const float Neck = Circle(P, {0.5f, 0.2f}, 0.11f);
					return FMath::Max(Body, -Neck);
				});
				C.Fill(White, [](const FVector2f& P) { return Ellipse(P, {0.2f, 0.32f}, 0.1f, 0.13f, 20.f); });
				C.Fill(White, [](const FVector2f& P) { return Ellipse(P, {0.8f, 0.32f}, 0.1f, 0.13f, -20.f); });
				C.Erase([](const FVector2f& P) { return Segment(P, {0.5f, 0.36f}, {0.5f, 0.74f}, 0.02f); });
				break;

			case ETex::CatMaterial:
				// Minerai : pierre + cristaux
				C.Fill(White, [](const FVector2f& P)
				{
					return FMath::Min(Triangle(P, {0.12f, 0.82f}, {0.36f, 0.42f}, {0.6f, 0.82f}),
					                  Triangle(P, {0.36f, 0.42f}, {0.6f, 0.82f}, {0.62f, 0.5f}));
				});
				C.Fill(White, [](const FVector2f& P) { return Triangle(P, {0.56f, 0.82f}, {0.74f, 0.2f}, {0.88f, 0.82f}); });
				C.Fill(White, [](const FVector2f& P) { return Triangle(P, {0.44f, 0.82f}, {0.5f, 0.52f}, {0.6f, 0.82f}); });
				break;

			case ETex::EqHead:
				// Casque
				C.Fill(White, [](const FVector2f& P) { return FMath::Max(Circle(P, {0.5f, 0.56f}, 0.32f), P.Y - 0.6f); });
				C.Fill(White, [](const FVector2f& P) { return Box(P, {0.5f, 0.64f}, {0.4f, 0.05f}, 0.03f); });
				C.Fill(White, [](const FVector2f& P) { return Segment(P, {0.5f, 0.16f}, {0.5f, 0.3f}, 0.04f); });
				C.Erase([](const FVector2f& P) { return Box(P, {0.5f, 0.5f}, {0.17f, 0.035f}, 0.02f); });
				break;

			case ETex::EqAccessory:
				// Anneau serti
				C.Fill(White, [](const FVector2f& P) { return Ring(P, {0.5f, 0.6f}, 0.24f, 0.05f); });
				C.Fill(White, [](const FVector2f& P)
				{
					return FMath::Min(Triangle(P, {0.36f, 0.3f}, {0.64f, 0.3f}, {0.5f, 0.42f}), Box(P, {0.5f, 0.26f}, {0.14f, 0.05f}, 0.02f));
				});
				break;

			case ETex::Dot:
				C.Fill(White, [](const FVector2f& P) { return Circle(P, {0.5f, 0.5f}, 0.4f); });
				break;

			default:
				break;
			}
			return C.ToTexture();
		}

		/** Garde les textures générées en vie (une seule fois pour tout le jeu). */
		class FTextureCache : public FGCObject
		{
		public:
			TMap<uint8, TObjectPtr<UTexture2D>> Textures;

			virtual void AddReferencedObjects(FReferenceCollector& Collector) override
			{
				for (TPair<uint8, TObjectPtr<UTexture2D>>& Pair : Textures)
				{
					Collector.AddReferencedObject(Pair.Value);
				}
			}
			virtual FString GetReferencerName() const override { return TEXT("KLUI::FTextureCache"); }
		};

		FTextureCache& Cache()
		{
			// Volontairement jamais détruit : évite les soucis d'ordre de destruction à la fermeture
			static FTextureCache* Instance = new FTextureCache();
			return *Instance;
		}
	}

	UTexture2D* GetTexture(ETex Type)
	{
		FTextureCache& C = Cache();
		if (TObjectPtr<UTexture2D>* Found = C.Textures.Find(static_cast<uint8>(Type)))
		{
			if (*Found) return Found->Get();
		}

		UTexture2D* Tex = nullptr;
		switch (Type)
		{
		case ETex::BrushStroke: Tex = DrawBrushStroke(); break;
		case ETex::Backdrop:    Tex = DrawBackdrop(); break;
		case ETex::Slot:        Tex = DrawSlot(); break;
		case ETex::SlotRing:    Tex = DrawSlotRing(); break;
		case ETex::SoftGlow:    Tex = DrawSoftGlow(); break;
		default:                Tex = DrawIcon(Type); break;
		}
		C.Textures.Add(static_cast<uint8>(Type), Tex);
		return Tex;
	}

	// =========================================================================
	// Brushes
	// =========================================================================
	FSlateBrush ImageBrush(UTexture2D* Texture, const FVector2D& Size, const FLinearColor& Tint)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = Size;
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.TintColor = FSlateColor(Tint);
		return Brush;
	}

	FSlateBrush BoxBrush(UTexture2D* Texture, const FMargin& Margin, const FLinearColor& Tint)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		if (Texture) Brush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.Margin = Margin;
		Brush.TintColor = FSlateColor(Tint);
		return Brush;
	}

	FSlateBrush StrokeBrush(float Height, const FLinearColor& Tint)
	{
		FSlateBrush Brush = BoxBrush(GetTexture(ETex::BrushStroke), StrokeMargin(), Tint);
		Brush.ImageSize = FVector2D(Height * 8.f, Height);
		return Brush;
	}

	FSlateBrush RoundedBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Radius, float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius), FSlateColor(Outline), OutlineWidth);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		return Brush;
	}

	// =========================================================================
	// Texte
	// =========================================================================
	FSlateFontInfo Font(int32 Size, FName Typeface)
	{
		return FCoreStyle::GetDefaultFontStyle(Typeface, Size);
	}

	void StyleText(UTextBlock* TextBlock, int32 Size, const FLinearColor& Color, FName Typeface, bool bShadow)
	{
		if (!TextBlock) return;
		TextBlock->SetFont(Font(Size, Typeface));
		TextBlock->SetColorAndOpacity(FSlateColor(Color));
		TextBlock->SetShadowOffset(bShadow ? FVector2D(1.f, 1.5f) : FVector2D::ZeroVector);
		TextBlock->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, bShadow ? 0.75f : 0.f));
	}

	UTextBlock* MakeText(UWidgetTree* Tree, const FText& Value, int32 Size, const FLinearColor& Color, FName Typeface, bool bShadow)
	{
		UTextBlock* TextBlock = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		TextBlock->SetText(Value);
		StyleText(TextBlock, Size, Color, Typeface, bShadow);
		return TextBlock;
	}

	FText Number(double Value)
	{
		FNumberFormattingOptions Options;
		Options.SetUseGrouping(true);
		Options.SetMaximumFractionalDigits(0);
		return FText::AsNumber(FMath::RoundToInt64(Value), &Options);
	}

	// =========================================================================
	// Réflexion
	// =========================================================================
	bool ReadNumber(const UObject* Object, FName Property, double& OutValue)
	{
		if (!Object) return false;
		const FProperty* Prop = Object->GetClass()->FindPropertyByName(Property);
		if (!Prop) return false;

		const void* Addr = Prop->ContainerPtrToValuePtr<void>(Object);
		if (const FNumericProperty* Num = CastField<FNumericProperty>(Prop))
		{
			OutValue = Num->IsFloatingPoint() ? Num->GetFloatingPointPropertyValue(Addr)
			                                  : static_cast<double>(Num->GetSignedIntPropertyValue(Addr));
			return true;
		}
		if (const FEnumProperty* Enum = CastField<FEnumProperty>(Prop))
		{
			OutValue = static_cast<double>(Enum->GetUnderlyingProperty()->GetSignedIntPropertyValue(Addr));
			return true;
		}
		if (const FBoolProperty* Bool = CastField<FBoolProperty>(Prop))
		{
			OutValue = Bool->GetPropertyValue(Addr) ? 1.0 : 0.0;
			return true;
		}
		return false;
	}

	double ReadActorNumber(const AActor* Actor, FName Property, double Default)
	{
		if (!Actor) return Default;
		double Value = Default;
		if (ReadNumber(Actor, Property, Value)) return Value;
		for (const UActorComponent* Comp : Actor->GetComponents())
		{
			if (ReadNumber(Comp, Property, Value)) return Value;
		}
		return Default;
	}

	UActorComponent* FindComponentWithFunction(const AActor* Actor, FName Function)
	{
		if (!Actor) return nullptr;
		for (UActorComponent* Comp : Actor->GetComponents())
		{
			if (Comp && Comp->FindFunction(Function)) return Comp;
		}
		return nullptr;
	}
}
