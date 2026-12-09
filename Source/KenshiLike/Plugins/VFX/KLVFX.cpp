#include "KLVFX.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Camera/CameraShakeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "Components/DecalComponent.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"

namespace
{
	const FKLVFXEntry* FindEntry(EKLVFX Effect)
	{
		return Effect == EKLVFX::None ? nullptr : UKLVFXSettings::Get()->Effects.Find(Effect);
	}

	UNiagaraSystem* LoadSystem(const TSoftObjectPtr<UNiagaraSystem>& Soft)
	{
		return Soft.IsNull() ? nullptr : Soft.LoadSynchronous();
	}

	void ApplyTint(UNiagaraComponent* Comp, const FKLVFXEntry& Entry)
	{
		if (Comp && !Entry.TintParameter.IsNone())
		{
			Comp->SetVariableLinearColor(Entry.TintParameter, Entry.Tint);
		}
	}

	FVector CameraLocation(const UObject* WorldContext)
	{
		const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(WorldContext, 0);
		return Cam ? Cam->GetCameraLocation() : FVector(TNumericLimits<float>::Max());
	}

	TWeakObjectPtr<UWorld> SlowMoWorld;
	FTimerHandle SlowMoTimer;
}

bool UKLVFX::IsWorthPlaying(const UObject* WorldContext, const FVector& Location)
{
	const float MaxDist = UKLVFXSettings::Get()->MaxEffectDistance;
	return MaxDist <= 0.f || FVector::DistSquared(CameraLocation(WorldContext), Location) <= FMath::Square(MaxDist);
}

UNiagaraComponent* UKLVFX::Play(const UObject* WorldContext, EKLVFX Effect, FVector Location, FRotator Rotation, float Scale, bool bShake)
{
	const FKLVFXEntry* Entry = FindEntry(Effect);
	if (!Entry || !WorldContext || !IsWorthPlaying(WorldContext, Location)) return nullptr;

	// Un effet à durée limitée n'est pas mis en pool : on modifie sa vitesse avant de le détruire
	const bool bLimited = Entry->MaxLifetime > 0.f;
	const ENCPoolMethod Pool = bLimited ? ENCPoolMethod::None : ENCPoolMethod::AutoRelease;

	UNiagaraComponent* Main = nullptr;
	if (UNiagaraSystem* Sys = LoadSystem(Entry->System))
	{
		Main = UNiagaraFunctionLibrary::SpawnSystemAtLocation(WorldContext, Sys, Location, Rotation,
			FVector(Entry->Scale * Scale), true, true, Pool);
		ApplyTint(Main, *Entry);
		if (bLimited) Expire(Main, Entry->MaxLifetime);
	}
	if (UNiagaraSystem* Sys2 = LoadSystem(Entry->SecondarySystem))
	{
		UNiagaraComponent* Second = UNiagaraFunctionLibrary::SpawnSystemAtLocation(WorldContext, Sys2, Location, Rotation,
			FVector(Entry->SecondaryScale * Scale), true, true, Pool);
		ApplyTint(Second, *Entry);
		if (bLimited) Expire(Second, Entry->MaxLifetime);
	}
	if (bShake)
	{
		PlayShake(WorldContext, Effect, Location, 1.f);
	}
	return Main;
}

UNiagaraComponent* UKLVFX::PlayAttached(EKLVFX Effect, USceneComponent* Parent, FName Socket, FVector Offset, float Scale, bool bAutoDestroy)
{
	const FKLVFXEntry* Entry = FindEntry(Effect);
	if (!Entry || !Parent) return nullptr;

	UNiagaraComponent* Main = nullptr;
	if (UNiagaraSystem* Sys = LoadSystem(Entry->System))
	{
		Main = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, Parent, Socket, Offset, FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset, bAutoDestroy, true, ENCPoolMethod::None);
		if (Main)
		{
			Main->SetRelativeScale3D(FVector(Entry->Scale * Scale));
			ApplyTint(Main, *Entry);
		}
	}
	return Main;
}

void UKLVFX::Expire(UNiagaraComponent* Component, float Seconds, float FadeSpeed)
{
	if (!Component || !Component->GetWorld()) return;

	FTimerManager& Timers = Component->GetWorld()->GetTimerManager();
	TWeakObjectPtr<UNiagaraComponent> Weak = Component;

	FTimerHandle FadeHandle;
	Timers.SetTimer(FadeHandle, FTimerDelegate::CreateWeakLambda(Component, [Weak, FadeSpeed]()
	{
		if (!Weak.IsValid()) return;
		Weak->Deactivate();
		Weak->SetCustomTimeDilation(FMath::Max(FadeSpeed, 1.f));
	}), FMath::Max(Seconds * 0.5f, 0.01f), false);

	FTimerHandle KillHandle;
	Timers.SetTimer(KillHandle, FTimerDelegate::CreateWeakLambda(Component, [Weak]()
	{
		if (Weak.IsValid()) Weak->DestroyComponent();
	}), FMath::Max(Seconds, 0.02f), false);
}

namespace
{
	void SpawnMark(const UObject* WorldContext, UMaterialInterface* Mat, const FVector& Location, const FRotator& SurfaceRot, const FVector& HalfSize)
	{
		if (!Mat || !WorldContext) return;
		const UKLVFXSettings* S = UKLVFXSettings::Get();
		// Un décal projette selon son axe X : on le tourne pour qu'il regarde le sol (X vers le bas)
		const FRotator DecalRot = FRotationMatrix::MakeFromXZ(-SurfaceRot.Quaternion().GetUpVector(), SurfaceRot.Quaternion().GetForwardVector()).Rotator();
		UDecalComponent* Decal = UGameplayStatics::SpawnDecalAtLocation(WorldContext, Mat, HalfSize, Location, DecalRot,
			S->GroundMarkLifetime + S->GroundMarkFade);
		if (Decal)
		{
			Decal->SetFadeOut(S->GroundMarkLifetime, S->GroundMarkFade, false);
			Decal->SetFadeScreenSize(0.002f);
		}
	}
}

void UKLVFX::SpawnFootprint(const UObject* WorldContext, const FVector& Location, const FRotator& Rotation, bool bRightFoot, float Scale)
{
	const UKLVFXSettings* S = UKLVFXSettings::Get();
	UMaterialInterface* Mat = S->FootprintMaterial.LoadSynchronous();
	// Décal : X = profondeur de projection, Y = largeur, Z = longueur (le "haut" du décal suit la marche)
	SpawnMark(WorldContext, Mat, Location, Rotation, FVector(20.f, S->FootprintHalfSize.Y * Scale, S->FootprintHalfSize.X * Scale));
}

void UKLVFX::SpawnCrater(const UObject* WorldContext, FVector Location, float Radius)
{
	const UKLVFXSettings* S = UKLVFXSettings::Get();
	const FRotator Rot(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
	SpawnMark(WorldContext, S->CraterMaterial.LoadSynchronous(), Location, Rot, FVector(60.f, Radius, Radius));
}

void UKLVFX::SetAtmosphereParam(const UObject* WorldContext, FName Name, float Value)
{
	if (UMaterialParameterCollection* MPC = UKLVFXSettings::Get()->AtmosphereCollection.LoadSynchronous())
	{
		UKismetMaterialLibrary::SetScalarParameterValue(const_cast<UObject*>(WorldContext), MPC, Name, Value);
	}
}

void UKLVFX::PlayShake(const UObject* WorldContext, EKLVFX Effect, FVector Location, float Scale)
{
	const FKLVFXEntry* Entry = FindEntry(Effect);
	if (!Entry || Entry->Shake.IsNull() || Entry->ShakeScale <= 0.f) return;

	APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(WorldContext, 0);
	if (!Cam) return;

	const float Dist = FVector::Dist(Cam->GetCameraLocation(), Location);
	const float Falloff = 1.f - FMath::Clamp(Dist / FMath::Max(Entry->ShakeRadius, 1.f), 0.f, 1.f);
	if (Falloff <= 0.f) return;

	if (TSubclassOf<UCameraShakeBase> ShakeClass = Entry->Shake.LoadSynchronous())
	{
		Cam->StartCameraShake(ShakeClass, Entry->ShakeScale * Scale * Falloff);
	}
}

void UKLVFX::FlashMesh(UMeshComponent* Mesh, float Duration)
{
	if (!Mesh || !Mesh->GetWorld()) return;

	const UKLVFXSettings* Settings = UKLVFXSettings::Get();
	UMaterialInterface* Flash = Settings->HitFlashMaterial.LoadSynchronous();
	if (!Flash) return;

	if (Duration < 0.f) Duration = Settings->HitFlashDuration;
	Mesh->SetOverlayMaterial(Flash);

	TWeakObjectPtr<UMeshComponent> WeakMesh = Mesh;
	FTimerHandle Handle;
	Mesh->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Mesh, [WeakMesh, Flash]()
	{
		if (WeakMesh.IsValid() && WeakMesh->GetOverlayMaterial() == Flash)
		{
			WeakMesh->SetOverlayMaterial(nullptr);
		}
	}), FMath::Max(Duration, 0.01f), false);
}

void UKLVFX::SlowMo(const UObject* WorldContext, float TimeScale, float RealSeconds)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || RealSeconds <= 0.f) return;

	TimeScale = FMath::Clamp(TimeScale, 0.01f, 1.f);
	UGameplayStatics::SetGlobalTimeDilation(World, TimeScale);

	if (SlowMoWorld.IsValid()) SlowMoWorld->GetTimerManager().ClearTimer(SlowMoTimer);
	SlowMoWorld = World;

	// Le timer est lui-même ralenti : on compense pour obtenir RealSeconds en temps réel
	TWeakObjectPtr<UWorld> WeakWorld = World;
	World->GetTimerManager().SetTimer(SlowMoTimer, FTimerDelegate::CreateWeakLambda(World, [WeakWorld]()
	{
		if (WeakWorld.IsValid()) UGameplayStatics::SetGlobalTimeDilation(WeakWorld.Get(), 1.f);
	}), FMath::Max(RealSeconds * TimeScale, 0.001f), false);
}

void UKLVFX::PreloadAll()
{
	const UKLVFXSettings* Settings = UKLVFXSettings::Get();
	for (const TPair<EKLVFX, FKLVFXEntry>& Pair : Settings->Effects)
	{
		LoadSystem(Pair.Value.System);
		LoadSystem(Pair.Value.SecondarySystem);
		if (!Pair.Value.Shake.IsNull()) Pair.Value.Shake.LoadSynchronous();
	}
	Settings->HitFlashMaterial.LoadSynchronous();
	Settings->FootprintMaterial.LoadSynchronous();
	Settings->CraterMaterial.LoadSynchronous();
}

FVector UKLVFX::GetHitPoint(const AActor* Victim, const AActor* Source, FVector* OutNormal)
{
	if (!Victim) return FVector::ZeroVector;

	float Radius = 40.f, HalfHeight = 90.f;
	if (const ACharacter* Char = Cast<ACharacter>(Victim))
	{
		Char->GetCapsuleComponent()->GetScaledCapsuleSize(Radius, HalfHeight);
	}

	const FVector Center = Victim->GetActorLocation();
	FVector ToSource = Source ? (Source->GetActorLocation() - Center).GetSafeNormal2D() : Victim->GetActorForwardVector();
	if (ToSource.IsNearlyZero()) ToSource = Victim->GetActorForwardVector();

	if (OutNormal) *OutNormal = ToSource;
	return Center + ToSource * Radius * 0.9f + FVector(0.f, 0.f, HalfHeight * 0.35f);
}
