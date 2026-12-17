// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once
#include "CoreMinimal.h"
#include "AircraftTypes.generated.h"

USTRUCT(BlueprintType)
struct FAircraftState
{
	GENERATED_BODY()

	// Kinematics 
	UPROPERTY(BlueprintReadOnly, Category = "State")
	float AirspeedKnots = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "State")
	float AltitudeFt = 0.f;

	/** World-space velocity in UE cm/s — used for G-force measurement and velocity straightening */
	UPROPERTY(BlueprintReadOnly, Category = "State")
	FVector WorldVelocity = FVector::ZeroVector;

	// ── Control (written by FCS, read by FlightModel) ──
	UPROPERTY(BlueprintReadOnly, Category = "State")
	FVector ControlInput = FVector::ZeroVector; // X=Pitch, Y=Roll, Z=Yaw (-1 to 1)

	UPROPERTY(BlueprintReadOnly, Category = "State")
	float Throttle = 0.f; // 0 to 1

	// ── Flight Modes ──
	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bHighGTurn = false;

	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bStalling = false;

	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bAfterburnerOn = false;

	// ── Environment Effects ──
	UPROPERTY(BlueprintReadOnly, Category = "State")
	float TurbulenceIntensity = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bInSlipstream = false;

	UPROPERTY(BlueprintReadOnly, Category = "State")
	float SlipstreamSpeedEffect = 0.f;

	/** NEW V3: Airbrake deployed when decel axis at 100% */
	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bAirbrakeDeployed = false;

	// ── Aerodynamic State (V3: now meaningful, not just cosmetic) ──
	/** Physical G-force measured from actual acceleration (vertical Gs) */
	UPROPERTY(BlueprintReadOnly, Category = "State")
	float GForce = 1.f;

	/** Angle of attack in degrees — still primarily for HUD but also feeds AoA authority curve */
	UPROPERTY(BlueprintReadOnly, Category = "State")
	float AngleOfAttack = 0.f;

	/** V3: AoA-based control authority multiplier (0-1). Smoothly degrades as AoA increases. */
	UPROPERTY(BlueprintReadOnly, Category = "State")
	float AoAAuthority = 1.f;

	// ── Weapon State ──
	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bMissileWarning = false;

	UPROPERTY(BlueprintReadOnly, Category = "State")
	int32 ActiveWeaponAmmo = 0;

	UPROPERTY(BlueprintReadOnly, Category = "State")
	FText ActiveWeaponName;

	// ── Lock-On State (V3: written by MissileLockSystem, read by HUD) ──
	/** 0.0 = no lock, 1.0 = locked on. Drives the lock reticle animation. */
	UPROPERTY(BlueprintReadOnly, Category = "State")
	float LockOnProgress = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bTargetLocked = false;

	/** Currently tracked target (can be nullptr) */
	UPROPERTY(BlueprintReadOnly, Category = "State")
	TWeakObjectPtr<AActor> LockedTarget;

	// ── Warning System (V3: for stall/lock/missile warnings) ──
	/** An enemy is currently locking onto us */
	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bEnemyLocking = false;

	/** An enemy missile has been launched at us */
	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bEnemyMissileLaunched = false;

	/** Approaching service ceiling — drives HUD warning */
	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bCeilingWarning = false;

	/** At or above hard ceiling — engine failing, forced stall */
	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bAtCeiling = false;

	// ── Health ──
	UPROPERTY(BlueprintReadOnly, Category = "State")
	int32 CurrentHP = 100;
};

// ── Delegates ──

// Multicast = can be a UPROPERTY(BlueprintAssignable) and fired with .Broadcast()

// Lock-on (UMissileLockSystem)
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLockAcquired, AActor*, LockTarget);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLockLost, AActor*, LockTarget, float, Progress);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTargetChanged, AActor*, NewTarget);

// Damage / death (AAircraftPawnBase)
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnAircraftDamaged, float, Amount, AActor*, DamageInstigator, int32, NewHP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAircraftDeath, AActor*, Killer);

// ── Enums (unchanged from V2) ──

UENUM(BlueprintType)
enum class EFlightPhase : uint8
{
	Airborne, Parked, Taxiing, TakeoffRoll, Approach, LandingRoll
};

UENUM(BlueprintType)
enum class ECameraMode : uint8
{
	Chase, Cockpit, HUDView, MissileCam
};

UENUM(BlueprintType)
enum class ECountermeasureType : uint8
{
	Flare, Chaff
};

UENUM(BlueprintType)
enum class EMissilePhase : uint8
{
	Boost, MidCourse, Terminal
};