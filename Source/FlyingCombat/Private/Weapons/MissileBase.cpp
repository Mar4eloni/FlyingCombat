// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Weapons/MissileBase.h"
#include "Weapons/Countermeasure.h"
#include "Aircraft/AircraftPawnBase.h"
#include "Components/SphereComponent.h"
#include "Kismet/GameplayStatics.h"

AMissileBase::AMissileBase()
{
	PrimaryActorTick.bCanEverTick = true;

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	CollisionSphere->SetSphereRadius(20.f);
	CollisionSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	SetRootComponent(CollisionSphere);

	InitialLifeSpan = 45.f;
}

void AMissileBase::InitMissile(AActor* InTarget, const FVector& LaunchVelocity)
{
	Target = InTarget;
	Velocity = LaunchVelocity;
	LaunchTime = GetWorld()->GetTimeSeconds();
	bArmed = false;
}

void AMissileBase::Tick(float DT)
{
	Super::Tick(DT);

	const float Age = GetWorld()->GetTimeSeconds() - LaunchTime;

	// Arm after delay
	if (!bArmed && Age > ArmDelay)
	{
		bArmed = true;
	}

	// Guidance (overridden by AIM9/AIM120)
	if (bArmed)
	{
		UpdateGuidance(DT);
		CheckCountermeasures();
	}

	// Thrust
	const float CurrentSpeedCM = Velocity.Size();
	if (CurrentSpeedCM < MaxSpeedMS * 100.f)
	{
		Velocity += GetActorForwardVector() * ThrustAccelMS2 * 100.f * DT;
	}

	// Move
	SetActorLocation(GetActorLocation() + Velocity * DT, true);
	if (!Velocity.IsNearlyZero())
	{
		SetActorRotation(Velocity.Rotation());
	}

	// Proximity fuse
	if (bArmed && Target)
	{
		const float DistM = FVector::Dist(GetActorLocation(), Target->GetActorLocation()) / 100.f;
		if (DistM < ProxFuseM)
		{
			Detonate();
			return;
		}
	}

	// Lifetime
	if (Age > LifetimeSeconds)
	{
		Destroy();
	}
}

void AMissileBase::CheckCountermeasures()
{
	TArray<AActor*> CMs;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ACountermeasure::StaticClass(), CMs);

	for (AActor* A : CMs)
	{
		ACountermeasure* CM = Cast<ACountermeasure>(A);
		if (!CM) continue;

		const float DistM = FVector::Dist(GetActorLocation(), CM->GetActorLocation()) / 100.f;
		if (DistM > SeekerFieldM) continue;

		if (CM->IsEffective(SeekerType))
		{
			// Missile is fooled — lose target, steer toward countermeasure
			Target = nullptr;
			const FVector ToCM = (CM->GetActorLocation() - GetActorLocation()).GetSafeNormal();
			Velocity = ToCM * Velocity.Size();
			return;
		}
	}
}

void AMissileBase::Detonate()
{
	// Apply damage to target
	if (AAircraftPawnBase* TargetPawn = Cast<AAircraftPawnBase>(Target))
	{
		TargetPawn->ApplyDamage(Damage, GetInstigator());
	}

	// TODO: Spawn explosion Niagara FX here

	Destroy();
}
