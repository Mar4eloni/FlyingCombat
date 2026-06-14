// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Aircraft/AircraftTypes.h"
#include "AircraftFCS.generated.h"

class UAircraftDataAsset;

UCLASS(ClassGroup = (Aircraft), meta = (BlueprintSpawnableComponent) )
class FLYINGCOMBAT_API UAircraftFCS : public UActorComponent
{
	GENERATED_BODY()

public:
	UAircraftFCS();

	void Update(float DeltaTime, FAircraftState& State, const UAircraftDataAsset* Data);

	// Input setters
	void SetRawPitch(float Value);
	void SetRawRoll(float Value);
	void SetRawYaw(float Value);
	void SetAccelHeld(bool bHeld);
	void SetDecelHeld(bool bHeld);
	void SetAirbrakeHeld(bool bHeld);

	/** AI direct input bypass */
	void SetRawInputs(float Pitch, float Roll, float Yaw, float Throttle);

protected:
	float RawPitch = 0.f;
	float RawRoll = 0.f;
	float RawYaw = 0.f;
	float AIThrottleOverride = -1.f;

	/** Persistent throttle position 0-1. Only changes when player presses accel/decel. */
	float ThrottlePosition = 0.5f;

	/** How fast throttle increases/decreases per second when holding accel/decel */
	UPROPERTY(EditAnywhere, Category = "FCS|Throttle")
	float ThrottleChangeRate = 0.5f;

	/** Is the player currently holding the accel button */
	bool bAccelHeld = false;

	/** Is the player currently holding the decel button */
	bool bDecelHeld = false;

	/** Is the airbrake deployed (separate button) */
	bool bAirbrakeHeld = false;

	UPROPERTY(EditAnywhere, Category = "FCS|Smoothing")
	float PitchSmoothSpeed = 3.5f;

	UPROPERTY(EditAnywhere, Category = "FCS|Smoothing")
	float RollSmoothSpeed = 5.0f;

	UPROPERTY(EditAnywhere, Category = "FCS|Smoothing")
	float YawSmoothSpeed = 2.5f;

	UPROPERTY(EditAnywhere, Category = "FCS|Smoothing")
	float ThrottleSpoolSpeed = 2.0f;

	/** Internal throttle target computed from accel/decel axes */
	float ComputedThrottleTarget = 0.5f;
		
};
