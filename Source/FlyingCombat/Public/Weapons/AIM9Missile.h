// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Weapons/MissileBase.h"
#include "AIM9Missile.generated.h"

/**
 * Heat-seeking missile with Proportional Navigation guidance.
 * Steers toward target by turning proportional to the Line-Of-Sight rotation rate.
 * Vulnerable to flare countermeasures.
 */
UCLASS()
class FLYINGCOMBAT_API AAIM9Missile : public AMissileBase
{
	GENERATED_BODY()

public:
	AAIM9Missile();

	/** PN gain (3-5 typical). Higher = more aggressive tracking. */
	UPROPERTY(EditAnywhere, Category = "Guidance")
	float NavigationGain = 4.f;

protected:
	virtual void UpdateGuidance(float DT) override;

	FVector PreviousLOS = FVector::ZeroVector;
};
