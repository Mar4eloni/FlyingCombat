// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Aircraft/AircraftCameraManager.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"

// Sets default values for this component's properties
UAircraftCameraManager::UAircraftCameraManager()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = false;

	// ...
}

void UAircraftCameraManager::Initialize(UCameraComponent* InCamera, USpringArmComponent* InSpringArm)
{
	Camera = InCamera;
	SpringArm = InSpringArm;
	SetupChaseMode();
}

void UAircraftCameraManager::Update(float DeltaTime, const FAircraftState& State)
{
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn) return;

	// Only run camera logic for player-controlled pawns
	if (!OwnerPawn->IsPlayerControlled()) return;
	
	if (!Camera || !SpringArm) return;

	switch (CurrentMode)
	{
	case ECameraMode::Cockpit:
		{
			// Subtle G-force head bob in cockpit
			const float GOffset = FMath::Clamp((State.GForce - 1.f) * -4.f, -15.f, 5.f);
			Camera->SetRelativeLocation(CockpitOffset + FVector(0.f, 0.f, GOffset));
			break;
		}
	case ECameraMode::Chase:
	default:
		// Chase camera is driven entirely by SpringArm lag — no per-frame code needed.
		// FeedbackFX handles FOV and arm length changes.
		break;
	}
}

void UAircraftCameraManager::CycleMode()
{
	switch (CurrentMode)
	{
	case ECameraMode::Chase:
		CurrentMode = ECameraMode::Cockpit;
		SetupCockpitMode();
		break;
	case ECameraMode::Cockpit:
	case ECameraMode::MissileCam:
	default:
		CurrentMode = ECameraMode::Chase;
		SetupChaseMode();
		break;
	}
}

void UAircraftCameraManager::AttachToMissile(AActor* Missile)
{
	if (!Missile) return;
	CurrentMode = ECameraMode::MissileCam;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(Missile);
	}
}

void UAircraftCameraManager::SetupChaseMode()
{
	if (!SpringArm || !Camera) return;

	SpringArm->TargetArmLength = ChaseArmLength;
	SpringArm->bEnableCameraLag = true;
	SpringArm->bEnableCameraRotationLag = true;
	SpringArm->CameraLagSpeed = ChaseCameraLagSpeed;
	SpringArm->CameraRotationLagSpeed = ChaseRotationLagSpeed;
	SpringArm->bInheritRoll = true;         // Camera stays level — player sees roll angle vs horizon
	SpringArm->bDoCollisionTest = false;     // CRITICAL: no collision test for flight cameras!

	// Return view target to self if we were in missile cam
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTargetWithBlend(GetOwner(), 0.3f);
	}
}

void UAircraftCameraManager::SetupCockpitMode()
{
	if (!SpringArm || !Camera) return;

	SpringArm->TargetArmLength = 0.f;
	SpringArm->bEnableCameraLag = false;
	SpringArm->bEnableCameraRotationLag = false;
	SpringArm->bInheritRoll = true; // Cockpit DOES roll with the aircraft
	Camera->SetRelativeLocation(CockpitOffset);
	Camera->SetFieldOfView(CockpitFOV);
}
