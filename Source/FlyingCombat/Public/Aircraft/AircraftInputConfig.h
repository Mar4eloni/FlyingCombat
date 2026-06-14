// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AircraftInputConfig.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * 
 */
UCLASS(BlueprintType)
class FLYINGCOMBAT_API UAircraftInputConfig : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mapping")
	TObjectPtr<UInputMappingContext> IMC_Flight;

	// Axis Inputs (Axis1D)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Axes")
	TObjectPtr<UInputAction> IA_Pitch;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Axes")
	TObjectPtr<UInputAction> IA_Roll;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Axes")
	TObjectPtr<UInputAction> IA_Yaw;

	/** Increase throttle (hold to raise). Keyboard: Left Shift. Gamepad: Right Trigger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Axes")
	TObjectPtr<UInputAction> IA_Accel;

	/** Decrease throttle (hold to lower). Keyboard: Left Ctrl. Gamepad: Left Trigger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Axes")
	TObjectPtr<UInputAction> IA_Decel;

	/** Airbrake (hold to deploy). Keyboard: Space. Gamepad: B/Circle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> IA_Airbrake;
	
	// Digital Inputs (Bool)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> IA_FireCannon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> IA_FireMissile;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> IA_Flare;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> IA_SwitchWeapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> IA_CycleCamera;

	/** Cycle through available targets */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> IA_CycleTarget;
};
