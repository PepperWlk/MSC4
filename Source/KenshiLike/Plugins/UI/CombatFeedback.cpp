#include "CombatFeedback.h"
#include "KLUIStyle.h"
#include "ProceduralIcon.h"
#include "../EnemyPlugins/Base/EnemyBase.h"
#include "../Player/KLPlayerCharacter.h"
#include "../Stats/ProgressionComponent.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"

// ===========================================================================
// Sous-système : file des nombres de dégâts
// ===========================================================================
void UKLCombatFeedbackSubsystem::ShowDamage(const AActor* Target, float Amount, EKLDamageKind Kind)
{
	UWorld* World = Target ? Target->GetWorld() : nullptr;
	UKLCombatFeedbackSubsystem* Self = World ? World->GetSubsystem<UKLCombatFeedbackSubsystem>() : nullptr;
	if (!Self) return;
	if (Amount <= 0.f && Kind != EKLDamageKind::Dodged) return;

	// Au-dessus de la tête, légèrement décalé pour que les coups rapprochés ne se superposent pas
	float HalfHeight = 90.f;
	if (const ACharacter* Char = Cast<ACharacter>(Target))
	{
		HalfHeight = Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}

	FKLDamagePopup& P = Self->Popups.AddDefaulted_GetRef();
	P.WorldLocation = Target->GetActorLocation() + FVector(0.f, 0.f, HalfHeight + 25.f);
	P.Amount = Amount;
	P.Kind = Kind;
	P.SpawnTime = FPlatformTime::Seconds();
	P.JitterX = FMath::FRandRange(-28.f, 28.f);

	// Pas d'accumulation infinie
	if (Self->Popups.Num() > 48) Self->Popups.RemoveAt(0, Self->Popups.Num() - 48);
}

void UKLCombatFeedbackSubsystem::FlashPlayerHurt(const UObject* WorldContext, float Strength)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	UKLCombatFeedbackSubsystem* Self = World ? World->GetSubsystem<UKLCombatFeedbackSubsystem>() : nullptr;
	if (!Self) return;
	Self->HurtFlashTime = FPlatformTime::Seconds();
	Self->HurtFlashStrength = FMath::Clamp(Strength, 0.f, 1.f);
}

// ===========================================================================
// Widget
// ===========================================================================
namespace
{
	constexpr float KLHurtFlashDuration = 0.45f;

	FVector2D MeasurePopupText(const FString& Text, const FSlateFontInfo& Font)
	{
		if (!FSlateApplication::IsInitialized()) return FVector2D(Text.Len() * Font.Size * 0.6f, Font.Size);
		return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font);
	}

	/** Sigle « au bord de la mort » : crâne rouge dans un losange cerclé. */
	UTexture2D* MakeSigilTexture()
	{
		using namespace ProceduralIcon;
		FIconCanvas C(96);
		const FLinearColor Red(0.86f, 0.04f, 0.03f, 1.f);
		const FLinearColor Dark(0.07f, 0.f, 0.f, 0.85f);
		const FVector2f Mid(0.5f, 0.5f);

		// Losange sombre bordé de rouge
		auto Diamond = [Mid](const FVector2f& P, float R)
		{
			return (FMath::Abs(P.X - Mid.X) + FMath::Abs(P.Y - Mid.Y) - R) * 0.7071f;
		};
		C.Fill(Red, [&](const FVector2f& P) { return Diamond(P, 0.48f); });
		C.Fill(Dark, [&](const FVector2f& P) { return Diamond(P, 0.41f); });

		// Crâne
		C.Fill(Red, [](const FVector2f& P) { return Circle(P, FVector2f(0.5f, 0.45f), 0.17f); });
		C.Fill(Red, [](const FVector2f& P) { return Box(P, FVector2f(0.5f, 0.6f), FVector2f(0.1f, 0.07f), 0.02f); });
		C.Fill(Dark, [](const FVector2f& P) { return Circle(P, FVector2f(0.435f, 0.46f), 0.045f); });
		C.Fill(Dark, [](const FVector2f& P) { return Circle(P, FVector2f(0.565f, 0.46f), 0.045f); });
		C.Fill(Dark, [](const FVector2f& P)
		{
			return Triangle(P, FVector2f(0.5f, 0.51f), FVector2f(0.475f, 0.56f), FVector2f(0.525f, 0.56f));
		});
		C.Fill(Dark, [](const FVector2f& P) { return Segment(P, FVector2f(0.465f, 0.6f), FVector2f(0.465f, 0.665f), 0.01f); });
		C.Fill(Dark, [](const FVector2f& P) { return Segment(P, FVector2f(0.535f, 0.6f), FVector2f(0.535f, 0.665f), 0.01f); });
		return C.ToTexture();
	}

	/** Voile : transparent au centre, rouge sur les bords. */
	UTexture2D* MakeVignetteTexture()
	{
		ProceduralIcon::FIconCanvas C(128);
		for (int32 Y = 0; Y < C.Size; ++Y)
		{
			for (int32 X = 0; X < C.Size; ++X)
			{
				const float U = ((X + 0.5f) / C.Size) * 2.f - 1.f;
				const float V = ((Y + 0.5f) / C.Size) * 2.f - 1.f;
				// Distance « carré arrondi » pour coller aux bords de l'écran
				const float D = FMath::Pow(FMath::Pow(FMath::Abs(U), 4.f) + FMath::Pow(FMath::Abs(V), 4.f), 0.25f);
				const float A = FMath::Pow(FMath::Clamp((D - 0.68f) / 0.32f, 0.f, 1.f), 2.2f);
				C.Pixels[Y * C.Size + X] = FLinearColor(0.75f, 0.02f, 0.02f, A);
			}
		}
		return C.ToTexture();
	}

	FSlateFontInfo OutlinedFont(int32 Size)
	{
		FSlateFontInfo F = KLUI::Font(FMath::Max(Size, 4));
		F.OutlineSettings.OutlineSize = FMath::Max(1, FMath::RoundToInt(Size / 11.f));
		F.OutlineSettings.OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.9f);
		return F;
	}
}

void UCombatFeedbackWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);

	if (!SigilTexture) SigilTexture = MakeSigilTexture();
	if (!VignetteTexture) VignetteTexture = MakeVignetteTexture();

	SigilBrush.SetResourceObject(SigilTexture);
	SigilBrush.ImageSize = FVector2D(96.f, 96.f);
	SigilBrush.DrawAs = ESlateBrushDrawType::Image;

	VignetteBrush.SetResourceObject(VignetteTexture);
	VignetteBrush.ImageSize = FVector2D(128.f, 128.f);
	VignetteBrush.DrawAs = ESlateBrushDrawType::Image;
}

bool UCombatFeedbackWidget::ProjectToWidget(const FVector& World, FVector2D& OutLocal) const
{
	const APlayerController* PC = GetOwningPlayer();
	FVector2D Screen;
	if (!PC || !PC->ProjectWorldLocationToScreen(World, Screen, true)) return false;
	const float Scale = UWidgetLayoutLibrary::GetViewportScale(const_cast<UCombatFeedbackWidget*>(this));
	OutLocal = Screen / FMath::Max(Scale, 0.01f);
	return true;
}

void UCombatFeedbackWidget::AddMark(const AActor* Actor, float HealthRatio, const FVector& CameraLocation)
{
	if (HealthRatio <= 0.f || HealthRatio > NearDeathThreshold) return;

	float HalfHeight = 90.f;
	if (const ACharacter* Char = Cast<ACharacter>(Actor))
	{
		HalfHeight = Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	const FVector Head = Actor->GetActorLocation() + FVector(0.f, 0.f, HalfHeight + 55.f);
	const float Dist = FVector::Dist(Head, CameraLocation);
	if (Dist > MarkMaxDistance) return;

	FVector2D Local;
	if (!ProjectToWidget(Head, Local)) return;

	FKLDeathMark& M = Marks.AddDefaulted_GetRef();
	M.Screen = Local;
	// Un peu plus petit au loin, et plus nerveux quand il ne reste presque rien
	M.Scale = FMath::GetMappedRangeValueClamped(FVector2D(600.f, MarkMaxDistance), FVector2D(1.f, 0.6f), Dist);
	M.Phase = 1.f - HealthRatio / FMath::Max(NearDeathThreshold, 0.01f);
}

void UCombatFeedbackWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	Marks.Reset();
	PopupSnapshot.Reset();
	PopupScreens.Reset();

	UWorld* World = GetWorld();
	APlayerController* PC = GetOwningPlayer();
	if (!World || !PC || !PC->PlayerCameraManager) return;

	const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
	const double Now = FPlatformTime::Seconds();

	// ---- Sigles « presque mort » ----
	PlayerHealthRatio = 1.f;
	if (const AKLPlayerCharacter* Player = Cast<AKLPlayerCharacter>(PC->GetPawn()))
	{
		if (const UProgressionComponent* Prog = Player->FindComponentByClass<UProgressionComponent>())
		{
			PlayerHealthRatio = Prog->MaxHealth > 0.f ? FMath::Clamp(Prog->CurrentHealth / Prog->MaxHealth, 0.f, 1.f) : 1.f;
			if (!Player->IsDead()) AddMark(Player, PlayerHealthRatio, CamLoc);
		}
	}
	for (TActorIterator<AEnemyBase> It(World); It; ++It)
	{
		if (!It->IsDead()) AddMark(*It, It->GetHealthRatio(), CamLoc);
	}

	// ---- Nombres de dégâts ----
	if (UKLCombatFeedbackSubsystem* Sub = World->GetSubsystem<UKLCombatFeedbackSubsystem>())
	{
		Sub->Popups.RemoveAll([&](const FKLDamagePopup& P) { return Now - P.SpawnTime > PopupDuration; });
		for (const FKLDamagePopup& P : Sub->Popups)
		{
			FVector2D Local;
			if (!ProjectToWidget(P.WorldLocation, Local)) continue;
			PopupSnapshot.Add(P);
			PopupScreens.Add(Local);
		}

		const float Age = static_cast<float>(Now - Sub->HurtFlashTime);
		HurtFlashAlpha = Age < KLHurtFlashDuration ? Sub->HurtFlashStrength * (1.f - Age / KLHurtFlashDuration) : 0.f;
	}
}

int32 UCombatFeedbackWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, Geo, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled);

	const FVector2D Size = Geo.GetLocalSize();
	const double Now = FPlatformTime::Seconds();
	const float T = static_cast<float>(FMath::Fmod(Now, 1000.0));
	int32 Layer = LayerId + 1;

	// ---------- Voile rouge sur les bords ----------
	float Vignette = HurtFlashAlpha * 0.7f;
	if (PlayerHealthRatio > 0.f && PlayerHealthRatio <= NearDeathThreshold)
	{
		// Battement de cœur : deux pulsations rapprochées par seconde
		const float Beat = FMath::Pow(FMath::Max(0.f, FMath::Sin(T * 2.f * PI * 1.1f)), 6.f);
		Vignette = FMath::Max(Vignette, 0.18f + 0.3f * Beat);
	}
	if (Vignette > 0.01f && VignetteTexture)
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform()),
			&VignetteBrush, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(Vignette, 0.f, 1.f)));
	}
	++Layer;

	// ---------- Sigles au-dessus des têtes ----------
	if (SigilTexture)
	{
		for (const FKLDeathMark& M : Marks)
		{
			const float Speed = 5.f + 7.f * M.Phase;
			const float Pulse = 0.5f + 0.5f * FMath::Sin(T * Speed);
			const float S = 34.f * M.Scale * (1.f + 0.1f * Pulse);

			// Halo
			const float H = S * 1.55f;
			FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2D(H, H), FSlateLayoutTransform(M.Screen - FVector2D(H, H) * 0.5f)),
				&SigilBrush, ESlateDrawEffect::None, FLinearColor(1.f, 0.2f, 0.15f, 0.18f + 0.22f * Pulse));
			FSlateDrawElement::MakeBox(Out, Layer + 1, Geo.ToPaintGeometry(FVector2D(S, S), FSlateLayoutTransform(M.Screen - FVector2D(S, S) * 0.5f)),
				&SigilBrush, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.85f + 0.15f * Pulse));
		}
	}
	Layer += 2;

	// ---------- Nombres de dégâts ----------
	for (int32 i = 0; i < PopupSnapshot.Num(); ++i)
	{
		const FKLDamagePopup& P = PopupSnapshot[i];
		const float Age = FMath::Clamp(static_cast<float>(Now - P.SpawnTime) / FMath::Max(PopupDuration, 0.05f), 0.f, 1.f);

		FString Label = FString::FromInt(FMath::Max(1, FMath::RoundToInt(P.Amount)));
		FLinearColor Color = KLUI::Text;
		int32 BaseSize = 22;
		switch (P.Kind)
		{
		case EKLDamageKind::DealtHeavy: Color = KLUI::AccentBright; BaseSize = 30; Label += TEXT("!"); break;
		case EKLDamageKind::Kill:       Color = KLUI::Accent;       BaseSize = 34; break;
		case EKLDamageKind::Taken:      Color = KLUI::Danger;       BaseSize = 26; Label = TEXT("-") + Label; break;
		case EKLDamageKind::Blocked:    Color = KLUI::TextDim;      BaseSize = 20; Label = FString::Printf(TEXT("Bloqué  -%s"), *Label); break;
		case EKLDamageKind::Dodged:     Color = KLUI::Stamina;      BaseSize = 20; Label = TEXT("Esquive"); break;
		default: break;
		}

		// Jaillit (grossit puis se pose), monte en ralentissant, s'estompe sur la fin
		const float Pop = Age < 0.12f ? FMath::Lerp(1.7f, 1.f, Age / 0.12f) : 1.f;
		const float Rise = 70.f * (1.f - FMath::Pow(1.f - Age, 2.5f));
		const float Fade = Age < 0.6f ? 1.f : 1.f - (Age - 0.6f) / 0.4f;
		// Le coup fatal flashe en blanc au départ
		if (P.Kind == EKLDamageKind::Kill && Age < 0.15f) Color = FLinearColor::LerpUsingHSV(FLinearColor::White, Color, Age / 0.15f);

		const FSlateFontInfo Font = OutlinedFont(FMath::RoundToInt(BaseSize * Pop));
		const FVector2D TextSize = MeasurePopupText(Label, Font);
		const FVector2D Pos = PopupScreens[i] + FVector2D(P.JitterX, -Rise) - TextSize * 0.5f;

		FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(TextSize, FSlateLayoutTransform(Pos)),
			Label, Font, ESlateDrawEffect::None, Color.CopyWithNewOpacity(Fade * InWidgetStyle.GetColorAndOpacityTint().A));
	}

	return Layer + 1;
}
