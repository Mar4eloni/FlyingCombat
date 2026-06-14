// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Aircraft/AircraftTypes.h"
#include "AircraftFlightModel.generated.h"

class AAircraftPawnBase;
class UAircraftDataAsset;

UCLASS(ClassGroup = (Aircraft), meta = (BlueprintSpawnableComponent) )
class FLYINGCOMBAT_API UAircraftFlightModel : public UActorComponent
{
	GENERATED_BODY()

public:
	UAircraftFlightModel();

	void Update(float DeltaTime, FAircraftState& State, AAircraftPawnBase* Owner, const UAircraftDataAsset* Data);

	UPROPERTY(BlueprintReadOnly, Category = "Flight")
	float CurrentSpeedKnots = 0.f;

protected:
	/** Gravity pull at low speed */
	UPROPERTY(EditAnywhere, Category = "Flight|Gravity")
	float LowSpeedGravityPull = 300.f;

	UPROPERTY(EditAnywhere, Category = "Flight|Gravity")
	float GravitySpeedThreshold = 0.5f;

	// ── Internal state for physical G-force measurement ──
	FVector LastWorldVelocity = FVector::ZeroVector;
	bool bFirstFrame = true;

	// ── Internal state for rotational damping ──
	FVector AngularVelocityDegSec = FVector::ZeroVector; // Accumulated rotation rates

	// ── Turbulence + Slipstream ──
	float TurbulenceTimer = 0.f;

	FVector SampleTurbulence(float Time, const FVector& Position, float Frequency) const;
	void ComputeSlipstream(FAircraftState& State, const AAircraftPawnBase* Owner, const UAircraftDataAsset* Data);
};
