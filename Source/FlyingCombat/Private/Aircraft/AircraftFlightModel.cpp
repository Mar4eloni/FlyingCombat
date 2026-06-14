// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Aircraft/AircraftFlightModel.h"
#include "Aircraft/AircraftDataAsset.h"
#include "Aircraft/AircraftPawnBase.h"
#include "EngineUtils.h"

// Sets default values for this component's properties
UAircraftFlightModel::UAircraftFlightModel()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = false;

	// ...
}

void UAircraftFlightModel::Update(float DeltaTime, FAircraftState& State, AAircraftPawnBase* Owner,
	const UAircraftDataAsset* Data)
{
	if (!Owner || !Data || !Data->SpeedTurnCurve) return;

	const float MaxSpeed = State.bAfterburnerOn
		? Data->MaxSpeedKnots + Data->AfterburnerSpeedBonus
		: Data->MaxSpeedKnots;

	// ══════════════════════════════════════════════════════════
	// STEP 1: Speed-based turn performance from curve (unchanged from V2)
	// ══════════════════════════════════════════════════════════
	const float SpeedFrac = FMath::Clamp(CurrentSpeedKnots / FMath::Max(MaxSpeed, 1.f), 0.f, 1.f);
	float TurnMultiplier = Data->SpeedTurnCurve->GetFloatValue(SpeedFrac);

	// ══════════════════════════════════════════════════════════
	// [IMPROVEMENT 3] SMOOTH AoA AUTHORITY
	// Instead of binary stall, AoA authority smoothly degrades.
	// The curve is hand-tuned in editor: gentle slope = forgiving, steep = punishing.
	// ══════════════════════════════════════════════════════════
	float NormalizedAoA = FMath::Clamp(FMath::Abs(State.AngleOfAttack) / FMath::Max(Data->MaxAngleOfAttack, 1.f), 0.f, 1.f);
	float AoAAuth = 1.f;

	if (Data->AoAAuthorityCurve)
	{
		AoAAuth = FMath::Clamp(Data->AoAAuthorityCurve->GetFloatValue(NormalizedAoA), 0.f, 1.f);
	}
	else
	{
		// Fallback: power curve like SaccAir (1 - x^2)
		AoAAuth = FMath::Clamp(1.f - NormalizedAoA * NormalizedAoA, 0.05f, 1.f);
	}

	State.AoAAuthority = AoAAuth;
	TurnMultiplier *= AoAAuth; // AoA authority reduces turn effectiveness

	// ══════════════════════════════════════════════════════════
	// STALL HANDLING (enhanced: uses AoA authority, not binary) +  stronger gravity + nose toward ground
	// ══════════════════════════════════════════════════════════
	if (CurrentSpeedKnots < Data->StallSpeedKnots)
	{
		State.bStalling = true;
		//TurnMultiplier *= Data->StallControlMultiplier;

		TurnMultiplier = FMath::Max(TurnMultiplier * Data->StallControlMultiplier, 0.08f);
		
		// Force nose DOWN toward the ground (world down, not local down)
		// This ensures the nose always pitches toward gravity regardless of orientation
		const FQuat CurrentQuat = Owner->GetActorQuat();
		const FVector NoseDir = CurrentQuat.GetForwardVector();
		const FVector WorldDown = FVector(0.f, 0.f, -1.f);
		
		// How much the nose needs to rotate toward ground
		const float NoseDotDown = FVector::DotProduct(NoseDir, WorldDown);
		
		// Only force nose down if not already pointing down
		if (NoseDotDown < 0.9f)
		{
			// Find the rotation axis to pitch nose toward ground
			const FVector RotAxis = FVector::CrossProduct(NoseDir, WorldDown).GetSafeNormal();
			if (!RotAxis.IsNearlyZero())
			{
				const float DropRate = Data->StallNoseDropRate * DeltaTime;
				const FQuat NoseDropQuat = FQuat(RotAxis, FMath::DegreesToRadians(DropRate));
				Owner->SetActorRotation((NoseDropQuat * CurrentQuat).GetNormalized().Rotator());
			}
		}
	}
	else
	{
		State.bStalling = false;
	}

	
	// ── SLIPSTREAM CHECK ──
	ComputeSlipstream(State, Owner, Data);
	if (State.bInSlipstream)
	{
		TurnMultiplier *= Data->SlipstreamControlPenalty;
	}
	// ══════════════════════════════════════════════════════════
	// HIGH-G SPEED CHECK (unchanged from V2)
	// ══════════════════════════════════════════════════════════
	if (State.bHighGTurn && CurrentSpeedKnots < Data->HighGMinSpeed)
	{
		State.bHighGTurn = false;
	}

	// ══════════════════════════════════════════════════════════
	// STEP 2: ROTATION VIA QUATERNIONS (V3: with rotational damping)
	// ══════════════════════════════════════════════════════════
	// [IMPROVEMENT 5] Rotational damping: angular velocity decays when no input
	// This prevents the plane from spinning after the player releases the stick.
	float TargetPitchRate = State.ControlInput.X * Data->PitchRate * TurnMultiplier;
	float TargetRollRate  = State.ControlInput.Y * Data->RollRate  * TurnMultiplier;
	float TargetYawRate   = State.ControlInput.Z * Data->YawRate   * TurnMultiplier;

	// High-G boost
	if (State.bHighGTurn)
	{
		TargetPitchRate *= Data->HighGTurnRateMultiplier;
		TargetRollRate  *= Data->HighGTurnRateMultiplier;
	}

	// Damp angular velocity toward target (not instant — feels weighty)
	AngularVelocityDegSec.X = FMath::FInterpTo(AngularVelocityDegSec.X, TargetPitchRate, DeltaTime, Data->PitchDamping);
	AngularVelocityDegSec.Y = FMath::FInterpTo(AngularVelocityDegSec.Y, TargetRollRate, DeltaTime, Data->RollDamping);
	AngularVelocityDegSec.Z = FMath::FInterpTo(AngularVelocityDegSec.Z, TargetYawRate, DeltaTime, Data->YawDamping);

	const float PitchDeg = AngularVelocityDegSec.X * DeltaTime;
	const float RollDeg  = AngularVelocityDegSec.Y * DeltaTime;
	const float YawDeg   = AngularVelocityDegSec.Z * DeltaTime;

	// Build quaternion rotation from LOCAL axes (no gimbal lock)
	const FQuat CurQuat      = Owner->GetActorQuat();
	const FVector LocalRight  = CurQuat.GetRightVector();
	const FVector LocalUp     = CurQuat.GetUpVector();
	const FVector LocalFwd    = CurQuat.GetForwardVector();

	const FQuat DeltaPitch = FQuat(LocalRight, FMath::DegreesToRadians(PitchDeg));
	const FQuat DeltaRoll  = FQuat(LocalFwd,   FMath::DegreesToRadians(RollDeg));
	const FQuat DeltaYaw   = FQuat(LocalUp,    FMath::DegreesToRadians(YawDeg));

	FQuat NewQuat = DeltaYaw * DeltaPitch * DeltaRoll * CurQuat;
	NewQuat.Normalize();

	// ══════════════════════════════════════════════════════════
	// [IMPROVEMENT 1] VELOCITY STRAIGHTENING
	// Pull the nose toward the velocity direction. This makes the plane
	// feel like it flies through air rather than sliding on ice.
	// Strength scales with speed (no effect at zero speed) and AoA authority.
	// ══════════════════════════════════════════════════════════
	if (CurrentSpeedKnots > 10.f)
	{
		// Compute velocity direction from our displacement (using forward * speed)
		// In our arcade model, velocity IS forward direction at speed, but after rotation
		// there's a lag — the velocity straightening fills that gap
		const FVector VelDir = State.WorldVelocity.IsNearlyZero()
			? LocalFwd
			: State.WorldVelocity.GetSafeNormal();

		const FVector NewFwd = NewQuat.GetForwardVector();

		// Pitch straightening: how much is velocity above/below the nose
		const float PitchError = FVector::DotProduct(VelDir, NewQuat.GetUpVector());
		// Yaw straightening: how much is velocity left/right of the nose
		const float YawError = FVector::DotProduct(VelDir, NewQuat.GetRightVector());

		// Straightening strength scales with speed and AoA authority
		const float StraightenScale = SpeedFrac * AoAAuth;

		const float PitchCorrection = PitchError * Data->VelStraightenPitch * StraightenScale * DeltaTime;
		const float YawCorrection   = YawError * Data->VelStraightenYaw * StraightenScale * DeltaTime;

		// Apply corrections as additional quaternion rotations
		const FQuat VelPitchCorrect = FQuat(NewQuat.GetRightVector(), PitchCorrection);
		const FQuat VelYawCorrect   = FQuat(NewQuat.GetUpVector(), -YawCorrection);

		NewQuat = VelYawCorrect * VelPitchCorrect * NewQuat;
		NewQuat.Normalize();
	}

	Owner->SetActorRotation(NewQuat.Rotator());

	// ══════════════════════════════════════════════════════════
	// STEP 3: SPEED MANAGEMENT (V3: with directional drag)
	// ══════════════════════════════════════════════════════════
	const float TargetSpeed = FMath::Lerp(Data->MinSpeedKnots, MaxSpeed, State.Throttle);

	// Turn-based speed bleed (unchanged)
	const float TurnIntensity = FMath::Abs(State.ControlInput.X)
		+ FMath::Abs(State.ControlInput.Y) * 0.3f;
	float SpeedBleed = TurnIntensity * Data->SpeedBleedPerG;

	if (State.bHighGTurn)
	{
		SpeedBleed *= Data->HighGSpeedBleedMultiplier;
	}

	// [IMPROVEMENT 2] DIRECTIONAL DRAG
	// Base forward drag (passive speed loss even flying straight)
	float TotalDrag = Data->DragForward;

	// Airbrake extra drag
	if (State.bAirbrakeDeployed)
	{
		TotalDrag += Data->AirbrakeExtraDrag;
	}

	// Directional drag: sideways and vertical movement costs extra speed
	// In our model, the "sideways" component comes from the angle between
	// nose direction and velocity direction (essentially AoA-related)
	if (!State.WorldVelocity.IsNearlyZero() && CurrentSpeedKnots > 5.f)
	{
		const FVector NoseFwd = Owner->GetActorForwardVector();
		const FVector VelNorm = State.WorldVelocity.GetSafeNormal();

		// How much velocity is NOT aligned with nose (sideslip)
		const float SideComponent = FMath::Abs(FVector::DotProduct(VelNorm, Owner->GetActorRightVector()));
		const float VertComponent = FMath::Abs(FVector::DotProduct(VelNorm, Owner->GetActorUpVector()));

		TotalDrag += SideComponent * Data->DragSideways;
		TotalDrag += VertComponent * Data->DragVertical;
	}

	// Accelerate/decelerate toward target
	const float InterpSpeed = (TargetSpeed > CurrentSpeedKnots) ? Data->AccelRate : Data->DecelRate;
	CurrentSpeedKnots = FMath::FInterpTo(CurrentSpeedKnots, TargetSpeed, DeltaTime, InterpSpeed);
	CurrentSpeedKnots -= (SpeedBleed + TotalDrag) * DeltaTime;
	CurrentSpeedKnots = FMath::Max(CurrentSpeedKnots, 0.f);

	// ══════════════════════════════════════════════════════════
	// GRAVITY → SPEED CONVERSION
	// When the plane is falling (losing altitude), that falling energy
	// converts into airspeed. This is how real planes recover from stalls:
	// nose drops → plane dives → dive builds speed → controls work again.
	// Works at ANY speed, not just during stall.
	// ══════════════════════════════════════════════════════════
	if (!State.WorldVelocity.IsNearlyZero())
	{
		// How much of our movement is downward (falling)
		const float FallRate = -State.WorldVelocity.Z; // Positive when falling

		if (FallRate > 100.f) // Falling at more than 1 m/s
		{
			// How much is the nose aligned with the fall direction?
			// Nose pointing down = efficient conversion (diving)
			// Nose level while falling = less efficient (belly drag)
			const float NoseDownDot = FVector::DotProduct(
				Owner->GetActorForwardVector(), FVector(0.f, 0.f, -1.f));

			// Even belly-first falling gains SOME speed (tumbling through air)
			// Nose-down diving gains a LOT of speed
			const float ConversionEfficiency = FMath::Clamp(
				FMath::Lerp(0.15f, 1.f, FMath::Max(NoseDownDot, 0.f)), 0.15f, 1.f);

			// Convert fall rate to knots gained per second
			// 100 cm/s falling ≈ 1 m/s ≈ ~2 knots equivalent energy
			const float FallRateMS = FallRate / 100.f;
			const float SpeedGain = FallRateMS * 1.5f * ConversionEfficiency;

			CurrentSpeedKnots += SpeedGain * DeltaTime;
		}
	}
	
	// Slipstream drafting speed boost
	if (State.bInSlipstream)
	{
		CurrentSpeedKnots += State.SlipstreamSpeedEffect * DeltaTime;
	}

	// ══════════════════════════════════════════════════════════
	// STEP 4: MOVE THE ACTOR
	// ══════════════════════════════════════════════════════════
	const float SpeedUU = CurrentSpeedKnots * 51.44f; // knots → cm/sec
	FVector Displacement = Owner->GetActorForwardVector() * SpeedUU * DeltaTime;

	// Gentle gravity at low speed
	// const float GravPull = FMath::GetMappedRangeValueClamped(
	// 	FVector2D(0.f, GravitySpeedThreshold),
	// 	FVector2D(LowSpeedGravityPull, 0.f),
	// 	SpeedFrac);
	// Displacement.Z -= GravPull * DeltaTime;

	// ══════════════════════════════════════════════════════════
	// GRAVITY — FIXED: plane actually falls when slow/stalled
	// At full speed: no gravity (lift compensates)
	// Below cruise: gentle sink
	// Below stall: heavy fall like a rock
	// ══════════════════════════════════════════════════════════
	float GravityStrength = 0.f;
	
	if (CurrentSpeedKnots < Data->StallSpeedKnots)
	{
		// STALL: heavy gravity — plane falls like a brick
		// The slower you are below stall speed, the harder you fall
		const float StallSeverity = 1.f - FMath::Clamp(CurrentSpeedKnots / FMath::Max(Data->StallSpeedKnots, 1.f), 0.f, 1.f);
		GravityStrength = FMath::Lerp(500.f, 2500.f, StallSeverity); // 5-25 m/s² downward
	}
	else if (SpeedFrac < GravitySpeedThreshold)
	{
		// SLOW: gentle sink — not enough speed for full "lift"
		const float SlowFrac = 1.f - (SpeedFrac / GravitySpeedThreshold);
		GravityStrength = SlowFrac * LowSpeedGravityPull;
	}
	
	Displacement.Z -= GravityStrength * DeltaTime;

	Owner->AddActorWorldOffset(Displacement, true);

	// ── TURBULENCE ──
	TurbulenceTimer += DeltaTime;
	float TurbStr = Data->TurbulenceBaseStrength;
	TurbStr *= FMath::Lerp(0.3f, 1.f, SpeedFrac * Data->TurbulenceSpeedScale);
	if (Data->TurbulenceCalmAltitudeFt > 0.f && State.AltitudeFt > 0.f)
	{
		const float AltFactor = FMath::Clamp(State.AltitudeFt / Data->TurbulenceCalmAltitudeFt, 0.f, 1.f);
		TurbStr *= FMath::Lerp(1.f, 0.2f, AltFactor);
	}
	if (State.bInSlipstream)
	{
		TurbStr *= Data->SlipstreamTurbulenceMulti;
	}
	const FVector TurbNoise = SampleTurbulence(TurbulenceTimer, Owner->GetActorLocation(), Data->TurbulenceFrequency);
	if (TurbStr > 0.01f)
	{
		const FQuat TurbQuat = Owner->GetActorQuat();
		const float TurbPitch = TurbNoise.X * Data->TurbulenceRotationJitter * TurbStr * DeltaTime;
		const float TurbRoll  = TurbNoise.Y * Data->TurbulenceRotationJitter * TurbStr * DeltaTime * 0.7f;
		const float TurbYaw   = TurbNoise.Z * Data->TurbulenceRotationJitter * TurbStr * DeltaTime * 0.5f;
		const FQuat TurbDelta =
			FQuat(TurbQuat.GetRightVector(),   FMath::DegreesToRadians(TurbPitch)) *
			FQuat(TurbQuat.GetForwardVector(), FMath::DegreesToRadians(TurbRoll)) *
			FQuat(TurbQuat.GetUpVector(),      FMath::DegreesToRadians(TurbYaw));
		Owner->SetActorRotation((TurbDelta * TurbQuat).GetNormalized().Rotator());
		Owner->AddActorWorldOffset(TurbNoise * Data->TurbulencePositionDisplacement * TurbStr * DeltaTime, false);
	}
	State.TurbulenceIntensity = TurbStr;

	// Store world velocity for next frame (used by velocity straightening + G-force)
	State.WorldVelocity = Displacement / FMath::Max(DeltaTime, 0.0001f);

	// ══════════════════════════════════════════════════════════
	// STEP 5: UPDATE STATE
	// ══════════════════════════════════════════════════════════
	State.AirspeedKnots = CurrentSpeedKnots;
	State.AltitudeFt = Owner->GetActorLocation().Z / 30.48f;

	// Cosmetic AoA (angle between nose and velocity direction)
	if (!State.WorldVelocity.IsNearlyZero())
	{
		const FVector LocalVel = Owner->GetActorQuat().UnrotateVector(State.WorldVelocity);
		if (LocalVel.Size() > 1.f)
		{
			State.AngleOfAttack = FMath::RadiansToDegrees(FMath::Atan2(-LocalVel.Z, LocalVel.X));
		}
	}

	// ══════════════════════════════════════════════════════════
	// ALTITUDE CEILING — engine performance degrades at high altitude
	// ══════════════════════════════════════════════════════════
	State.bCeilingWarning = false;
	State.bAtCeiling = false;

	if (Data->CeilingMaxAltFt > 0.f)
	{
		if (State.AltitudeFt >= Data->CeilingMaxAltFt)
		{
			// HARD CEILING: force stall, kill engine thrust
			State.bAtCeiling = true;
			State.bCeilingWarning = true;
			State.bStalling = true;
			
			// Dramatically reduce speed (thin air = no thrust)
			CurrentSpeedKnots -= 50.f * DeltaTime; // Lose 50 knots/sec at ceiling
			CurrentSpeedKnots = FMath::Max(CurrentSpeedKnots, 0.f);
		}
		else if (State.AltitudeFt >= Data->CeilingWarningAltFt)
		{
			// WARNING ZONE: gradual thrust reduction
			State.bCeilingWarning = true;
			
			const float CeilingFrac = FMath::GetMappedRangeValueClamped(
				FVector2D(Data->CeilingWarningAltFt, Data->CeilingMaxAltFt),
				FVector2D(1.f, Data->CeilingThrustMultiplier),
				State.AltitudeFt);
			
			// Reduce effective speed toward stall (engine losing power)
			const float SpeedPenalty = (1.f - CeilingFrac) * 30.f * DeltaTime;
			CurrentSpeedKnots -= SpeedPenalty;
			CurrentSpeedKnots = FMath::Max(CurrentSpeedKnots, 0.f);
		}
	}

	// ══════════════════════════════════════════════════════════
	// [IMPROVEMENT 4] PHYSICAL G-FORCE MEASUREMENT
	// Measured from actual velocity change, not estimated.
	// Gives accurate HUD readings that correlate to real maneuvering.
	// Formula: G = (acceleration dot aircraft_up) / 9.81 + 1
	// The +1 accounts for gravity (1G in level flight).
	// ══════════════════════════════════════════════════════════
	if (bFirstFrame)
	{
		LastWorldVelocity = State.WorldVelocity;
		State.GForce = 1.f;
		bFirstFrame = false;
	}
	else
	{
		const FVector Acceleration = (State.WorldVelocity - LastWorldVelocity) / FMath::Max(DeltaTime, 0.0001f);
		LastWorldVelocity = State.WorldVelocity;

		// Vertical G: acceleration projected onto aircraft's up vector, normalized by gravity
		const float VertAccel = FVector::DotProduct(Acceleration, Owner->GetActorUpVector());
		State.GForce = (VertAccel / 981.f) + 1.f; // 981 cm/s² = 9.81 m/s²

		// Clamp for sanity (avoid display jitter)
		State.GForce = FMath::Clamp(State.GForce, -5.f, 15.f);
	}
}

FVector UAircraftFlightModel::SampleTurbulence(float Time, const FVector& Position, float Frequency) const
{
	const float ScaledTime = Time * Frequency;
	const float S = 0.0001f;
	const float PX = Position.X * S;
	const float PY = Position.Y * S;
	return FVector(
		FMath::PerlinNoise3D(FVector(PX + ScaledTime, PY, 0.f)),
		FMath::PerlinNoise3D(FVector(PX, PY + ScaledTime, 100.f)),
		FMath::PerlinNoise3D(FVector(PX, PY, ScaledTime + 200.f))
	);
}

void UAircraftFlightModel::ComputeSlipstream(FAircraftState& State, const AAircraftPawnBase* Owner,
	const UAircraftDataAsset* Data)
{
	State.bInSlipstream = false;
	State.SlipstreamSpeedEffect = 0.f;
	if (!Owner || !Data) return;

	const FVector MyLoc = Owner->GetActorLocation();
	const float MaxRangeCM = Data->SlipstreamRangeM * 100.f;
	const float ConeRad = FMath::DegreesToRadians(Data->SlipstreamConeAngle);
	float BestEffect = 0.f;

	for (TActorIterator<AAircraftPawnBase> It(Owner->GetWorld()); It; ++It)
	{
		const AAircraftPawnBase* Other = *It;
		if (Other == Owner) continue;

		const FVector ToUs = MyLoc - Other->GetActorLocation();
		const float DistCM = ToUs.Size();
		if (DistCM > MaxRangeCM || DistCM < 100.f) continue;

		const float BehindDot = FVector::DotProduct(ToUs.GetSafeNormal(), -Other->GetActorForwardVector());
		if (BehindDot < 0.f) continue;

		const float AngleRad = FMath::Acos(FMath::Clamp(BehindDot, -1.f, 1.f));
		if (AngleRad > ConeRad) continue;

		const float Effect = (1.f - DistCM / MaxRangeCM) * (1.f - AngleRad / ConeRad);
		BestEffect = FMath::Max(BestEffect, Effect);
	}

	if (BestEffect > 0.01f)
	{
		State.bInSlipstream = true;
		State.SlipstreamSpeedEffect = Data->SlipstreamSpeedBoost * BestEffect;
	}
}