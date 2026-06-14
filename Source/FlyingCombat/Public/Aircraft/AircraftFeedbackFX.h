// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Aircraft/AircraftTypes.h"
#include "AircraftFeedbackFX.generated.h"

class UCameraComponent;
class USpringArmComponent;
class APlayerController;
class UCameraShakeBase;

UCLASS(ClassGroup = (Aircraft), meta = (BlueprintSpawnableComponent) )
class FLYINGCOMBAT_API UAircraftFeedbackFX : public UActorComponent
{
	GENERATED_BODY()

public:
	UAircraftFeedbackFX();

	void Initialize(UCameraComponent* InCamera, USpringArmComponent* InSpringArm);
	void Update(float DeltaTime, const FAircraftState& State, float MaxSpeedKnots);

	// ── FOV ──
	UPROPERTY(EditAnywhere, Category = "FX|FOV")
	float BaseFOV = 75.f;

	UPROPERTY(EditAnywhere, Category = "FX|FOV")
	float MaxSpeedFOV = 95.f;

	UPROPERTY(EditAnywhere, Category = "FX|FOV")
	float FOVInterpSpeed = 3.f;

	// ── Spring Arm ──
	UPROPERTY(EditAnywhere, Category = "FX|Camera")
	float BaseArmLength = 1200.f;

	UPROPERTY(EditAnywhere, Category = "FX|Camera")
	float MaxSpeedArmLength = 1600.f;

	// ── G-Force Camera Shake ──
	UPROPERTY(EditAnywhere, Category = "FX|GForce")
	TSubclassOf<UCameraShakeBase> GForceShakeClass;

	UPROPERTY(EditAnywhere, Category = "FX|GForce",
		meta = (ToolTip = "G-force above which camera shake triggers"))
	float GForceShakeThreshold = 2.5f;

	// ── Tunnel Vision (post-process vignette driven in Blueprint) ──
	UPROPERTY(BlueprintReadOnly, Category = "FX|GForce")
	float VignetteIntensity = 0.f;

protected:
	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TObjectPtr<USpringArmComponent> SpringArm;
};
