#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"

/**
 * Petit outil de dessin d'icônes en code (formes simples anticrénelées),
 * pour avoir des icônes propres sans importer de textures.
 * Coordonnées normalisées 0-1, y vers le bas. Les fonctions de forme renvoient
 * une distance signée (négatif = dedans).
 */
namespace ProceduralIcon
{
	struct FIconCanvas
	{
		int32 Size;
		TArray<FLinearColor> Pixels;

		explicit FIconCanvas(int32 InSize = 64) : Size(InSize)
		{
			Pixels.Init(FLinearColor::Transparent, Size * Size);
		}

		template <typename FuncType>
		void Fill(const FLinearColor& Color, FuncType&& Sdf)
		{
			for (int32 Y = 0; Y < Size; ++Y)
			{
				for (int32 X = 0; X < Size; ++X)
				{
					const FVector2f P((X + 0.5f) / Size, (Y + 0.5f) / Size);
					const float Coverage = FMath::Clamp(0.5f - Sdf(P) * Size, 0.f, 1.f);
					if (Coverage <= 0.f) continue;

					FLinearColor& Dst = Pixels[Y * Size + X];
					const float A = Color.A * Coverage;
					const float OutA = A + Dst.A * (1.f - A);
					if (OutA > 0.f)
					{
						Dst.R = (Color.R * A + Dst.R * Dst.A * (1.f - A)) / OutA;
						Dst.G = (Color.G * A + Dst.G * Dst.A * (1.f - A)) / OutA;
						Dst.B = (Color.B * A + Dst.B * Dst.A * (1.f - A)) / OutA;
					}
					Dst.A = OutA;
				}
			}
		}

		/** Efface (rend transparent) ce qui est à l'intérieur de la forme. */
		template <typename FuncType>
		void Erase(FuncType&& Sdf)
		{
			for (int32 Y = 0; Y < Size; ++Y)
			{
				for (int32 X = 0; X < Size; ++X)
				{
					const FVector2f P((X + 0.5f) / Size, (Y + 0.5f) / Size);
					const float Coverage = FMath::Clamp(0.5f - Sdf(P) * Size, 0.f, 1.f);
					Pixels[Y * Size + X].A *= 1.f - Coverage;
				}
			}
		}

		UTexture2D* ToTexture() const
		{
			UTexture2D* Texture = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
			if (!Texture) return nullptr;

			Texture->SRGB = true;
			Texture->Filter = TF_Bilinear;
			Texture->LODGroup = TEXTUREGROUP_UI;

			FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
			FColor* Dest = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
			for (int32 i = 0; i < Size * Size; ++i)
			{
				Dest[i] = Pixels[i].ToFColor(true);
			}
			Mip.BulkData.Unlock();
			Texture->UpdateResource();
			return Texture;
		}
	};

	inline float Circle(const FVector2f& P, const FVector2f& C, float R) { return (P - C).Size() - R; }

	/** Anneau (cercle creux) d'épaisseur 2*HalfThickness. */
	inline float Ring(const FVector2f& P, const FVector2f& C, float R, float HalfThickness)
	{
		return FMath::Abs((P - C).Size() - R) - HalfThickness;
	}

	/** Segment épais (capsule). */
	inline float Segment(const FVector2f& P, const FVector2f& A, const FVector2f& B, float R)
	{
		const FVector2f PA = P - A, BA = B - A;
		const float H = FMath::Clamp(FVector2f::DotProduct(PA, BA) / FVector2f::DotProduct(BA, BA), 0.f, 1.f);
		return (PA - BA * H).Size() - R;
	}

	/** Rectangle à coins arrondis (centre, demi-taille, rayon). */
	inline float Box(const FVector2f& P, const FVector2f& C, const FVector2f& Half, float Radius = 0.f)
	{
		const FVector2f D(FMath::Abs(P.X - C.X) - Half.X + Radius, FMath::Abs(P.Y - C.Y) - Half.Y + Radius);
		const FVector2f Outside(FMath::Max(D.X, 0.f), FMath::Max(D.Y, 0.f));
		return Outside.Size() + FMath::Min(FMath::Max(D.X, D.Y), 0.f) - Radius;
	}

	inline float Ellipse(const FVector2f& P, const FVector2f& C, float Rx, float Ry, float AngleDeg)
	{
		const float Rad = FMath::DegreesToRadians(AngleDeg);
		const FVector2f D = P - C;
		const FVector2f L(D.X * FMath::Cos(Rad) + D.Y * FMath::Sin(Rad), -D.X * FMath::Sin(Rad) + D.Y * FMath::Cos(Rad));
		const float K = FVector2f(L.X / Rx, L.Y / Ry).Size();
		return (K - 1.f) * FMath::Min(Rx, Ry);
	}

	/** Triangle plein (sommets A, B, C). */
	inline float Triangle(const FVector2f& P, const FVector2f& A, const FVector2f& B, const FVector2f& C)
	{
		auto Edge = [](const FVector2f& P0, const FVector2f& E0, const FVector2f& E1)
		{
			const FVector2f E = E1 - E0;
			const FVector2f N = FVector2f(E.Y, -E.X).GetSafeNormal();
			return FVector2f::DotProduct(P0 - E0, N);
		};
		// Orientation indépendante : on prend le signe de l'aire
		const float Area = (B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X);
		const float S = Area > 0.f ? 1.f : -1.f;
		return FMath::Max3(S * Edge(P, A, B), S * Edge(P, B, C), S * Edge(P, C, A));
	}
}
