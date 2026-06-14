// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AircraftPawnBase.h"
#include "AircraftPawn.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UAircraftCameraManager;
class UAircraftFeedbackFX;
class UAircraftHUDWidget;
class UAircraftInputConfig;

UCLASS(Blueprintable)
class FLYINGCOMBAT_API AAircraftPawn : public AAircraftPawnBase
{
    GENERATED_BODY()

public:
    AAircraftPawn();

    virtual void BeginPlay() override;
    virtual void SetupPlayerInputComponent(UInputComponent* InputComp) override;

    // ---- Player-only components ----
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player|Camera")
    TObjectPtr<USpringArmComponent> SpringArm;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player|Camera")
    TObjectPtr<UCameraComponent> CameraComp;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player|Camera")
    TObjectPtr<UAircraftCameraManager> CameraManager;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player|FX")
    TObjectPtr<UAircraftFeedbackFX> FeedbackFX;

    // ---- HUD ----
    UPROPERTY(EditDefaultsOnly, Category = "Player|HUD")
    TSubclassOf<UAircraftHUDWidget> HUDClass;

    UPROPERTY(BlueprintReadOnly, Category = "Player|HUD")
    TObjectPtr<UAircraftHUDWidget> HUDWidget;

    // ---- Input ----
    /** Data asset containing IMC + all input actions. Assign DA_AircraftInput here. */
    UPROPERTY(EditDefaultsOnly, Category = "Player|Input")
    TObjectPtr<UAircraftInputConfig> InputConfig;

protected:
    virtual void UpdateDerived(float DeltaTime) override;

    // Input handlers
    void OnPitch(const struct FInputActionValue& V);
    void OnRoll(const struct FInputActionValue& V);
    void OnYaw(const struct FInputActionValue& V);
    void OnAccel(const struct FInputActionValue& V);
    void OnDecel(const struct FInputActionValue& V);
    void OnAirbrake(const struct FInputActionValue& V);
    void OnFireCannon(const struct FInputActionValue& V);
    void OnFireMissile(const struct FInputActionValue& V);
    void OnFlare(const struct FInputActionValue& V);
    void OnSwitchWeapon(const struct FInputActionValue& V);
    void OnCycleCamera(const struct FInputActionValue& V);
    void OnCycleTarget(const struct FInputActionValue& V);

private:
    FTimerHandle PitchPulseTimer;
    FTimerHandle RollPulseTimer;
    FTimerHandle YawPulseTimer;

    bool IsKeyboardInputActive() const;
    
    UPROPERTY(EditDefaultsOnly, Category = "Player|Input")
    float KeyboardPulseDuration = 0.15f; // how long the tap "holds" before releasing
    
    UPROPERTY(EditDefaultsOnly, Category = "Player|Input")
    float KeyboardPulseStrength = 1.0f; // max input strength from a tap
};