// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Weapons/MissileBase.h"
#include "AIM120Missile.generated.h"

/**
 * Active radar missile with three flight phases:
 *   Boost → MidCourse (datalink to predicted intercept) → Terminal (onboard seeker)
 * Vulnerable to chaff countermeasures.
 */
UCLASS()
class FLYINGCOMBAT_API AAIM120Missile : public AMissileBase
{
	GENERATED_BODY()

public:
	AAIM120Missile();

	/** Called by launching aircraft to update predicted intercept point */
	void UpdateDatalink(const FVector& TargetPos, const FVector& TargetVel);

	UPROPERTY(EditAnywhere, Category = "Guidance")
	float TerminalActivationDistM = 1000.f;

	UPROPERTY(EditAnywhere, Category = "Guidance")
	float BoostDurationSec = 2.f;

	UPROPERTY(EditAnywhere, Category = "Guidance")
	float NavigationGain = 4.f;

protected:
	virtual void UpdateGuidance(float DT) override;

	EMissilePhase Phase = EMissilePhase::Boost;
	FVector PredictedIntercept = FVector::ZeroVector;
	FVector PreviousLOS = FVector::ZeroVector;
};
