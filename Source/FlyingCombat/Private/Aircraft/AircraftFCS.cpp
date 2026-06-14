// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Aircraft/AircraftFCS.h"
#include "Aircraft/AircraftDataAsset.h"

// Sets default values for this component's properties
UAircraftFCS::UAircraftFCS()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = false;

	// ...
}

void UAircraftFCS::Update(float DeltaTime, FAircraftState& State, const UAircraftDataAsset* Data)
{
	// ── Control input smoothing (unchanged) ──
	State.ControlInput.X = FMath::FInterpTo(State.ControlInput.X, RawPitch, DeltaTime, PitchSmoothSpeed);
	State.ControlInput.Y = FMath::FInterpTo(State.ControlInput.Y, RawRoll, DeltaTime, RollSmoothSpeed);
	State.ControlInput.Z = FMath::FInterpTo(State.ControlInput.Z, RawYaw, DeltaTime, YawSmoothSpeed);

	// ══════════════════════════════════════════════════════════
	// PERSISTENT THROTTLE
	// Throttle stays wherever you set it. Accel raises it, Decel lowers it.
	// Airbrake is a separate button (Space).
	// Both accel + decel held = High-G turn mode.
	// ══════════════════════════════════════════════════════════
	if (AIThrottleOverride >= 0.f)
	{
		// AI direct control
		ThrottlePosition = AIThrottleOverride;
		State.bAirbrakeDeployed = false;
		State.bHighGTurn = false;
	}
	else
	{
		if (bAccelHeld && bDecelHeld)
		{
			// ── BOTH HELD: High-G mode ──
			// Throttle doesn't change — player keeps current speed setting
			State.bHighGTurn = !State.bStalling && FMath::Abs(State.ControlInput.X) > 0.3f;
		}
		else if (bAccelHeld)
		{
			// ── ACCEL: raise throttle ──
			ThrottlePosition += ThrottleChangeRate * DeltaTime;
			ThrottlePosition = FMath::Clamp(ThrottlePosition, 0.f, 1.f);
			State.bHighGTurn = false;
		}
		else if (bDecelHeld)
		{
			// ── DECEL: lower throttle ──
			ThrottlePosition -= ThrottleChangeRate * DeltaTime;
			ThrottlePosition = FMath::Clamp(ThrottlePosition, 0.f, 1.f);
			State.bHighGTurn = false;
		}
		else
		{
			// ── NEITHER: throttle stays exactly where it is ──
			State.bHighGTurn = false;
		}

		// Airbrake is independent of throttle
		State.bAirbrakeDeployed = bAirbrakeHeld;
	}

	// Throttle spool (gradual engine response)
	State.Throttle = FMath::FInterpTo(State.Throttle, ThrottlePosition, DeltaTime, ThrottleSpoolSpeed);

	// Afterburner: engages above threshold
	const float ABThreshold = Data ? Data->AfterburnerThrottleZone : 0.8f;
	State.bAfterburnerOn = State.Throttle > ABThreshold && !State.bAirbrakeDeployed;
}

void UAircraftFCS::SetRawPitch(float Value)    { RawPitch = FMath::Clamp(Value, -1.f, 1.f); }
void UAircraftFCS::SetRawRoll(float Value)     { RawRoll = FMath::Clamp(Value, -1.f, 1.f); }
void UAircraftFCS::SetRawYaw(float Value)      { RawYaw = FMath::Clamp(Value, -1.f, 1.f); }
void UAircraftFCS::SetAccelHeld(bool bHeld)    { bAccelHeld = bHeld; AIThrottleOverride = -1.f; }
void UAircraftFCS::SetDecelHeld(bool bHeld)    { bDecelHeld = bHeld; AIThrottleOverride = -1.f; }
void UAircraftFCS::SetAirbrakeHeld(bool bHeld) { bAirbrakeHeld = bHeld; }

void UAircraftFCS::SetRawInputs(float Pitch, float Roll, float Yaw, float Throttle)
{
	RawPitch = FMath::Clamp(Pitch, -1.f, 1.f);
	RawRoll  = FMath::Clamp(Roll, -1.f, 1.f);
	RawYaw   = FMath::Clamp(Yaw, -1.f, 1.f);
	AIThrottleOverride = FMath::Clamp(Throttle, 0.f, 1.f);
}
