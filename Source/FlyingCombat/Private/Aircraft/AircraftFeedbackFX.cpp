// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Aircraft/AircraftFeedbackFX.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"

// Sets default values for this component's properties
UAircraftFeedbackFX::UAircraftFeedbackFX()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = false;

	// ...
}

void UAircraftFeedbackFX::Initialize(UCameraComponent* InCamera, USpringArmComponent* InSpringArm)
{
	Camera = InCamera;
	SpringArm = InSpringArm;
}

void UAircraftFeedbackFX::Update(float DeltaTime, const FAircraftState& State, float MaxSpeedKnots)
{
	if (!Camera || !SpringArm) return;

	const float SpeedFrac = FMath::Clamp(State.AirspeedKnots / FMath::Max(MaxSpeedKnots, 1.f), 0.f, 1.f);

	// ── FOV widens with speed ──
	const float TargetFOV = FMath::Lerp(BaseFOV, MaxSpeedFOV, SpeedFrac);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFOV, DeltaTime, FOVInterpSpeed));

	// ── Spring arm pulls back at speed ──
	const float TargetArmLen = FMath::Lerp(BaseArmLength, MaxSpeedArmLength, SpeedFrac);
	SpringArm->TargetArmLength = FMath::FInterpTo(SpringArm->TargetArmLength, TargetArmLen, DeltaTime, 3.f);

	// ── G-force tunnel vision (vignette — read by Blueprint post-process) ──
	const float GDelta = FMath::Abs(State.GForce - 1.f);
	VignetteIntensity = FMath::GetMappedRangeValueClamped(
		FVector2D(1.f, 6.f), FVector2D(0.f, 0.8f), GDelta);

	// ── G-force camera shake ──
	if (GDelta > GForceShakeThreshold && GForceShakeClass)
	{
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			const float ShakeScale = FMath::GetMappedRangeValueClamped(
				FVector2D(GForceShakeThreshold, 7.f), FVector2D(0.2f, 1.f), GDelta);
			PC->ClientStartCameraShake(GForceShakeClass, ShakeScale);
		}
	}

	// ── Turbulence camera shake ──
	if (State.TurbulenceIntensity > 0.1f && GForceShakeClass)
	{
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			const float TurbShakeScale = FMath::GetMappedRangeValueClamped(
				FVector2D(0.1f, 1.f), FVector2D(0.05f, 0.4f), State.TurbulenceIntensity);
			PC->ClientStartCameraShake(GForceShakeClass, TurbShakeScale);
		}
	}
}



