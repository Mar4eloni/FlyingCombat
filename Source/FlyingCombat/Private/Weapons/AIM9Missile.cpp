// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Weapons/AIM9Missile.h"

AAIM9Missile::AAIM9Missile()
{
	SeekerType = ECountermeasureType::Flare; // Vulnerable to flares
	MaxTurnRateDegSec = 30.f;
	MaxSpeedMS = 850.f;
	ProxFuseM = 12.f;
}

void AAIM9Missile::UpdateGuidance(float DT)
{
	if (!Target) return;

	// Line-of-sight vector
	const FVector LOS = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal();

	// LOS rate (how fast the line-of-sight is rotating)
	if (PreviousLOS.IsNearlyZero())
	{
		PreviousLOS = LOS;
		return;
	}

	const FVector LOSRate = (LOS - PreviousLOS) / FMath::Max(DT, 0.001f);
	PreviousLOS = LOS;

	// Proportional Navigation: command = N * Vc * LOS_rate
	// Simplified: steer perpendicular to current velocity in the direction of LOS rate
	const FVector VelDir = Velocity.GetSafeNormal();
	const FVector SteerCmd = LOSRate * NavigationGain;

	// Compute turn axis and angle
	const FVector DesiredDir = (VelDir + SteerCmd * DT).GetSafeNormal();
	const FVector TurnAxis = FVector::CrossProduct(VelDir, DesiredDir);
	float TurnAngle = FMath::Asin(FMath::Clamp(TurnAxis.Size(), -1.f, 1.f));

	// Clamp to max turn rate
	const float MaxTurnRad = FMath::DegreesToRadians(MaxTurnRateDegSec) * DT;
	TurnAngle = FMath::Clamp(TurnAngle, -MaxTurnRad, MaxTurnRad);

	if (!TurnAxis.IsNearlyZero())
	{
		const FQuat TurnQuat = FQuat(TurnAxis.GetSafeNormal(), TurnAngle);
		Velocity = TurnQuat.RotateVector(Velocity);
	}
}
