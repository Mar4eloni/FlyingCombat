// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Aircraft/AircraftTypes.h"
#include "AircraftCameraManager.generated.h"

class UCameraComponent;
class USpringArmComponent;

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class FLYINGCOMBAT_API UAircraftCameraManager : public UActorComponent
{
	GENERATED_BODY()

public:
	UAircraftCameraManager();

	void Initialize(UCameraComponent* InCamera, USpringArmComponent* InSpringArm);
	void Update(float DeltaTime, const FAircraftState& State);
	void CycleMode();
	void AttachToMissile(AActor* Missile);

	UPROPERTY(BlueprintReadOnly, Category = "Camera")
	ECameraMode CurrentMode = ECameraMode::Chase;

	// ── Chase Settings ──
	UPROPERTY(EditAnywhere, Category = "Camera|Chase")
	float ChaseCameraLagSpeed = 6.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Chase")
	float ChaseRotationLagSpeed = 8.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Chase")
	float ChaseArmLength = 1200.f;

	// ── Cockpit Settings ──
	UPROPERTY(EditAnywhere, Category = "Camera|Cockpit")
	FVector CockpitOffset = FVector(400.f, 0.f, 80.f);

	UPROPERTY(EditAnywhere, Category = "Camera|Cockpit")
	float CockpitFOV = 90.f;

protected:
	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TObjectPtr<USpringArmComponent> SpringArm;

	void SetupChaseMode();
	void SetupCockpitMode();	
};
