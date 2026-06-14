// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "HUD/AircraftHUDWidget.h"
#include "Aircraft/AircraftPawn.h"
#include "GameFramework/PlayerController.h"

void UAircraftHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
}

void UAircraftHUDWidget::UpdateFromState(const FAircraftState& State, const AAircraftPawn* Pawn)
{
	DisplaySpeed = State.AirspeedKnots;
	DisplayAltitude = State.AltitudeFt;
	DisplayGForce = State.GForce;
	DisplayThrottle = State.Throttle;
	DisplayAoA = State.AngleOfAttack;
	bAfterburnerActive = State.bAfterburnerOn;
	bStalling = State.bStalling;
	bHighGActive = State.bHighGTurn;
	bMissileWarning = State.bMissileWarning;
	ActiveWeaponAmmo = State.ActiveWeaponAmmo;
	ActiveWeaponName = State.ActiveWeaponName;
	bCeilingWarning = State.bCeilingWarning;
	CurrentHP = State.CurrentHP;
}

FVector2D UAircraftHUDWidget::GetCannonLeadPos(const AActor* Target, float BulletSpeedMS) const
{
	if (!Target) return FVector2D(-1.f, -1.f);

	const AAircraftPawn* OwnerPawn = Cast<AAircraftPawn>(GetOwningPlayerPawn());
	if (!OwnerPawn) return FVector2D(-1.f, -1.f);

	// Distance to target in meters
	const float DistM = FVector::Dist(OwnerPawn->GetActorLocation(), Target->GetActorLocation()) / 100.f;

	// Time of flight for bullet
	const float ToF = DistM / FMath::Max(BulletSpeedMS, 1.f);

	// Predict where target will be
	FVector PredictedPos = Target->GetActorLocation();
	if (const AAircraftPawn* TargetPawn = Cast<AAircraftPawn>(Target))
	{
		// Use target's speed and forward direction for prediction
		const float TargetSpeedCM = TargetPawn->State.AirspeedKnots * 51.44f;
		PredictedPos += Target->GetActorForwardVector() * TargetSpeedCM * ToF;
	}

	// Project to screen
	FVector2D ScreenPos = FVector2D::ZeroVector;
	if (const APlayerController* PC = GetOwningPlayer())
	{
		PC->ProjectWorldLocationToScreen(PredictedPos, ScreenPos);
	}

	return ScreenPos;
}
