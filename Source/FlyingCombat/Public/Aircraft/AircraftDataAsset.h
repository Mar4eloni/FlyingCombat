// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AircraftDataAsset.generated.h"

/**
 * 
 */
UCLASS(BlueprintType)
class FLYINGCOMBAT_API UAircraftDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()
	public:
	// ── Identity ──
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Info")
	FString AircraftName = TEXT("F-15C Eagle");

	// ═══════════════════════════════════════════════════════════
	// SPEED
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed")
	float MaxSpeedKnots = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed")
	float MinSpeedKnots = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed")
	float StallSpeedKnots = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed")
	float AccelRate = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed")
	float DecelRate = 3.0f;

	// ═══════════════════════════════════════════════════════════
	// HANDLING (existing V2)
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handling")
	float PitchRate = 65.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handling")
	float RollRate = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handling")
	float YawRate = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handling",
		meta = (ToolTip = "X = speed fraction (0-1), Y = turn multiplier (0-1). Peak at corner speed."))
	TObjectPtr<UCurveFloat> SpeedTurnCurve;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handling")
	float SpeedBleedPerG = 15.f;

	// ═══════════════════════════════════════════════════════════
	// [IMPROVEMENT 1] VELOCITY STRAIGHTENING
	// Pulls the nose toward the velocity vector — makes the plane
	// feel like it flies through air rather than sliding on ice.
	// Inspired by SaccAirVehicle VelStraightenStr. Higher = snappier alignment.
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VelocityStraightening",
		meta = (ToolTip = "How strongly the pitch axis aligns with velocity. 2.0-5.0 recommended."))
	float VelStraightenPitch = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VelocityStraightening",
		meta = (ToolTip = "How strongly the yaw axis aligns with velocity. 3.0-6.0 recommended."))
	float VelStraightenYaw = 4.0f;

	// ═══════════════════════════════════════════════════════════
	// [IMPROVEMENT 2] DIRECTIONAL DRAG
	// Different drag per axis — belly-first flight is way draggier than nose-first.
	// Inspired by Vazgriz Scale6 approach. Values are fraction of speed lost per second.
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drag",
		meta = (ToolTip = "Base forward drag (passive speed loss even when flying straight). 0.5-2.0 knots/sec."))
	float DragForward = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drag",
		meta = (ToolTip = "Sideways drag (sideslip resistance). Much higher than forward. 15-30 knots/sec."))
	float DragSideways = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drag",
		meta = (ToolTip = "Vertical drag (belly-first resistance). 10-25 knots/sec."))
	float DragVertical = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drag",
		meta = (ToolTip = "Extra drag when airbrake is deployed. Added to forward drag. 8-15 knots/sec."))
	float AirbrakeExtraDrag = 12.f;

	// ═══════════════════════════════════════════════════════════
	// [IMPROVEMENT 3] AoA AUTHORITY CURVE
	// Smooth control degradation as angle of attack increases.
	// Replaces the V2 binary stall check with a gradual curve.
	// Inspired by SaccAir's 1-pow(aoa, curveStrength) approach.
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AoA",
		meta = (ToolTip = "X = normalized AoA (0=aligned, 1=max AoA), Y = control authority (0-1). Gentle falloff = forgiving stall."))
	TObjectPtr<UCurveFloat> AoAAuthorityCurve;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AoA",
		meta = (ToolTip = "Max AoA in degrees before full authority loss. 25-35 for arcade."))
	float MaxAngleOfAttack = 30.f;

	// ═══════════════════════════════════════════════════════════
	// [IMPROVEMENT 5] ROTATIONAL DAMPING
	// Stops the plane from spinning after player releases input.
	// Inspired by SaccAir PitchFriction/RollFriction/YawFriction.
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damping",
		meta = (ToolTip = "How quickly pitch rotation decays when no input. Higher = snappier stop. 3-6 recommended."))
	float PitchDamping = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damping")
	float RollDamping = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damping")
	float YawDamping = 3.5f;

	// ═══════════════════════════════════════════════════════════
	// [IMPROVEMENT 6] SPLIT THROTTLE ZONES (from Prototype Tasks)
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine",
		meta = (ToolTip = "Throttle percentage at which afterburner engages. 0.8 = AB starts at 80% throttle."))
	float AfterburnerThrottleZone = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
	float AfterburnerSpeedBonus = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine",
		meta = (ToolTip = "Cruise speed as fraction of max. Player at 0% accel input flies at this fraction."))
	float CruiseSpeedFraction = 0.5f;

	// ═══════════════════════════════════════════════════════════
	// HIGH-G TURN (unchanged from V2)
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "High-G")
	float HighGTurnRateMultiplier = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "High-G")
	float HighGMinSpeed = 350.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "High-G")
	float HighGSpeedBleedMultiplier = 3.0f;

	// ═══════════════════════════════════════════════════════════
	// STALL (enhanced from V2)
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stall")
	float StallNoseDropRate = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stall")
	float StallControlMultiplier = 0.15f;


	// ═══════════════════════════════════════════════════════════
	// TURBULENCE
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Turbulence")
	float TurbulenceBaseStrength = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Turbulence")
	float TurbulenceFrequency = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Turbulence")
	float TurbulenceRotationJitter = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Turbulence")
	float TurbulencePositionDisplacement = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Turbulence")
	float TurbulenceCalmAltitudeFt = 35000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Turbulence")
	float TurbulenceSpeedScale = 0.5f;

	// ═══════════════════════════════════════════════════════════
	// SLIPSTREAM
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream")
	float SlipstreamRangeM = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream")
	float SlipstreamConeAngle = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream")
	float SlipstreamSpeedBoost = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream")
	float SlipstreamTurbulenceMulti = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream")
	float SlipstreamControlPenalty = 0.85f;

	// ═══════════════════════════════════════════════════════════
	// ALTITUDE CEILING
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ceiling",
		meta = (ToolTip = "Altitude in feet where warning starts. 0 = no ceiling."))
	float CeilingWarningAltFt = 45000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ceiling",
		meta = (ToolTip = "Altitude in feet where hard ceiling forces stall."))
	float CeilingMaxAltFt = 50000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ceiling",
		meta = (ToolTip = "Engine thrust multiplier at max ceiling. 0.0 = engine dies completely."))
	float CeilingThrustMultiplier = 0.1f;
	
	// ═══════════════════════════════════════════════════════════
	// COMBAT
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	int32 BaseHP = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	int32 FlareCount = 20;

	// ═══════════════════════════════════════════════════════════
	// [IMPROVEMENT 5] MISSILE LOCK-ON (from Prototype Tasks spec)
	// ═══════════════════════════════════════════════════════════
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LockOn",
		meta = (ToolTip = "Maximum distance in meters for missile lock-on"))
	float LockOnRangeM = 5000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LockOn",
		meta = (ToolTip = "Half-angle of the lock-on scan cone in degrees"))
	float LockOnConeAngle = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LockOn",
		meta = (ToolTip = "Time in seconds to achieve full lock when target is at screen center"))
	float LockOnTimeCenterSec = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LockOn",
		meta = (ToolTip = "Time in seconds to achieve full lock when target is at edge of cone"))
	float LockOnTimeEdgeSec = 4.0f;
};
