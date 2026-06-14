// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Aircraft/AircraftTypes.h"
#include "MissileBase.generated.h"

class USphereComponent;
class UNiagaraComponent;

/**
 * Shared missile logic: thrust, max speed, proximity fuse, smoke trail, explosion.
 * AIM9 and AIM120 override UpdateGuidance() for their specific seeker behavior.
 */
UCLASS(Abstract)
class FLYINGCOMBAT_API AMissileBase : public AActor
{
	GENERATED_BODY()

public:
	AMissileBase();
	virtual void Tick(float DeltaTime) override;

	void InitMissile(AActor* InTarget, const FVector& LaunchVelocity);

	UPROPERTY(EditAnywhere, Category = "Missile")
	float ThrustAccelMS2 = 60.f;

	UPROPERTY(EditAnywhere, Category = "Missile")
	float MaxSpeedMS = 900.f;

	UPROPERTY(EditAnywhere, Category = "Missile")
	float MaxTurnRateDegSec = 30.f;

	UPROPERTY(EditAnywhere, Category = "Missile")
	float ProxFuseM = 15.f;

	UPROPERTY(EditAnywhere, Category = "Missile")
	float LifetimeSeconds = 40.f;

	UPROPERTY(EditAnywhere, Category = "Missile")
	int32 Damage = 80;

	UPROPERTY(EditAnywhere, Category = "Missile")
	float SeekerFieldM = 500.f;

	UPROPERTY(EditAnywhere, Category = "Missile")
	ECountermeasureType SeekerType = ECountermeasureType::Flare;

	UPROPERTY()
	TObjectPtr<AActor> Target;

protected:
	virtual void UpdateGuidance(float DT) {}
	void CheckCountermeasures();
	void Detonate();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> CollisionSphere;

	FVector Velocity;
	float LaunchTime = 0.f;
	bool bArmed = false;
	float ArmDelay = 0.5f; // Arm after 0.5s to not self-hit
};
