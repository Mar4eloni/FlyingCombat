// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Weapons/AIM120Missile.h"

AAIM120Missile::AAIM120Missile()
{
	SeekerType = ECountermeasureType::Chaff; // Vulnerable to chaff
	MaxTurnRateDegSec = 25.f;
	MaxSpeedMS = 1200.f;
	ThrustAccelMS2 = 80.f;
	ProxFuseM = 20.f;
}

void AAIM120Missile::UpdateDatalink(const FVector& TargetPos, const FVector& TargetVel)
{
	// Predict where target will be when missile arrives
	const float DistCM = FVector::Dist(GetActorLocation(), TargetPos);
	const float ToF = DistCM / FMath::Max(Velocity.Size(), 1.f);
	PredictedIntercept = TargetPos + TargetVel * ToF;
}

void AAIM120Missile::UpdateGuidance(float DT)
{
	const float Age = GetWorld()->GetTimeSeconds() - LaunchTime;

	// ── Phase transitions ──
	if (Phase == EMissilePhase::Boost && Age > BoostDurationSec)
	{
		Phase = EMissilePhase::MidCourse;
	}

	if (Phase == EMissilePhase::MidCourse && Target)
	{
		const float DistM = FVector::Dist(GetActorLocation(), Target->GetActorLocation()) / 100.f;
		if (DistM < TerminalActivationDistM)
		{
			Phase = EMissilePhase::Terminal;
		}
	}

	// ── Guidance per phase ──
	FVector AimPoint = FVector::ZeroVector;

	switch (Phase)
	{
	case EMissilePhase::Boost:
		// No guidance during boost — just fly straight
		return;

	case EMissilePhase::MidCourse:
		// Fly toward predicted intercept (datalinked from launching aircraft)
		AimPoint = PredictedIntercept;
		break;

	case EMissilePhase::Terminal:
		// Active seeker — track target directly
		if (Target)
		{
			AimPoint = Target->GetActorLocation();
		}
		else
		{
			AimPoint = PredictedIntercept; // Lost target — fly to last known
		}
		break;
	}

	if (AimPoint.IsZero()) return;

	// Proportional Navigation toward aim point
	const FVector LOS = (AimPoint - GetActorLocation()).GetSafeNormal();
	if (PreviousLOS.IsNearlyZero())
	{
		PreviousLOS = LOS;
		return;
	}

	const FVector LOSRate = (LOS - PreviousLOS) / FMath::Max(DT, 0.001f);
	PreviousLOS = LOS;

	const FVector VelDir = Velocity.GetSafeNormal();
	const FVector SteerCmd = LOSRate * NavigationGain;
	const FVector DesiredDir = (VelDir + SteerCmd * DT).GetSafeNormal();
	const FVector TurnAxis = FVector::CrossProduct(VelDir, DesiredDir);

	float TurnAngle = FMath::Asin(FMath::Clamp(TurnAxis.Size(), -1.f, 1.f));
	const float MaxTurnRad = FMath::DegreesToRadians(MaxTurnRateDegSec) * DT;
	TurnAngle = FMath::Clamp(TurnAngle, -MaxTurnRad, MaxTurnRad);

	if (!TurnAxis.IsNearlyZero())
	{
		const FQuat TurnQuat = FQuat(TurnAxis.GetSafeNormal(), TurnAngle);
		Velocity = TurnQuat.RotateVector(Velocity);
	}
}
