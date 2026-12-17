// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Aircraft/AircraftPawn.h"

// Base + data
#include "Aircraft/AircraftFCS.h"
#include "Aircraft/AircraftDataAsset.h"
#include "Aircraft/AircraftInputConfig.h"

// Player-only components
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Aircraft/AircraftCameraManager.h"
#include "Aircraft/AircraftFeedbackFX.h"

// Weapons
#include "Weapons/AircraftWeaponBase.h"
#include "Weapons/CMDispenser.h"
#include "Weapons/MissileLockSystem.h"
#include "Weapons/MissileLauncherWeapon.h"

// HUD
#include "HUD/AircraftHUDWidget.h"
#include "Blueprint/UserWidget.h"

// Enhanced Input
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"

// Framework
#include "GameFramework/PlayerController.h"

AAircraftPawn::AAircraftPawn()
{
    AutoPossessPlayer = EAutoReceiveInput::Player0;

    SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
    SpringArm->SetupAttachment(SceneRoot);
    SpringArm->TargetArmLength = 1200.f;
    SpringArm->bUsePawnControlRotation = false;
    SpringArm->bEnableCameraLag = true;
    SpringArm->CameraLagSpeed = 6.f;
    SpringArm->bEnableCameraRotationLag = true;
    SpringArm->CameraRotationLagSpeed = 8.f;
    SpringArm->bDoCollisionTest = false;

    CameraComp = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    CameraComp->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
    CameraComp->bUsePawnControlRotation = false;

    CameraManager = CreateDefaultSubobject<UAircraftCameraManager>(TEXT("CameraManager"));
    FeedbackFX    = CreateDefaultSubobject<UAircraftFeedbackFX>(TEXT("FeedbackFX"));
}

void AAircraftPawn::BeginPlay()
{
    Super::BeginPlay();

    // Wire camera + feedback to the spring arm / camera
    if (CameraManager) CameraManager->Initialize(CameraComp, SpringArm);
    if (FeedbackFX)    FeedbackFX->Initialize(CameraComp, SpringArm);
    if (MissileLockSystem) MissileLockSystem->Initialize(CameraComp);

    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        // Enhanced Input mapping context from config asset
        if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
            ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
        {
            if (InputConfig && InputConfig->IMC_Flight)
            {
                Subsystem->AddMappingContext(InputConfig->IMC_Flight, 0);
            }
        }

        // HUD
        if (HUDClass)
        {
            HUDWidget = CreateWidget<UAircraftHUDWidget>(PC, HUDClass);
            if (HUDWidget) HUDWidget->AddToViewport();
        }
    }

    // Bootstrap flight state — same as the AI will do in its own BeginPlay
    InitializeFlight(0.7f, 350.f);
}

void AAircraftPawn::SetupPlayerInputComponent(UInputComponent* InputComp)
{
    Super::SetupPlayerInputComponent(InputComp);

    if (!InputConfig) return;

    UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComp);
    if (!EIC) return;

    // ── Flight axes ──
    if (InputConfig->IA_Pitch)
        EIC->BindAction(InputConfig->IA_Pitch, ETriggerEvent::Triggered, this, &AAircraftPawn::OnPitch);
    if (InputConfig->IA_Roll)
        EIC->BindAction(InputConfig->IA_Roll, ETriggerEvent::Triggered, this, &AAircraftPawn::OnRoll);
    if (InputConfig->IA_Yaw)
        EIC->BindAction(InputConfig->IA_Yaw, ETriggerEvent::Triggered, this, &AAircraftPawn::OnYaw);

    // ── Throttle (held) — bind Started + Completed so FCS sees press AND release ──
    if (InputConfig->IA_Accel)
    {
        EIC->BindAction(InputConfig->IA_Accel, ETriggerEvent::Started,   this, &AAircraftPawn::OnAccel);
        EIC->BindAction(InputConfig->IA_Accel, ETriggerEvent::Completed, this, &AAircraftPawn::OnAccel);
    }
    if (InputConfig->IA_Decel)
    {
        EIC->BindAction(InputConfig->IA_Decel, ETriggerEvent::Started,   this, &AAircraftPawn::OnDecel);
        EIC->BindAction(InputConfig->IA_Decel, ETriggerEvent::Completed, this, &AAircraftPawn::OnDecel);
    }
    if (InputConfig->IA_Airbrake)
    {
        EIC->BindAction(InputConfig->IA_Airbrake, ETriggerEvent::Started,   this, &AAircraftPawn::OnAirbrake);
        EIC->BindAction(InputConfig->IA_Airbrake, ETriggerEvent::Completed, this, &AAircraftPawn::OnAirbrake);
    }

    // ── Combat ──
    if (InputConfig->IA_FireCannon)
        EIC->BindAction(InputConfig->IA_FireCannon, ETriggerEvent::Triggered, this, &AAircraftPawn::OnFireCannon);
    if (InputConfig->IA_FireMissile)
        EIC->BindAction(InputConfig->IA_FireMissile, ETriggerEvent::Started, this, &AAircraftPawn::OnFireMissile);
    if (InputConfig->IA_Flare)
        EIC->BindAction(InputConfig->IA_Flare, ETriggerEvent::Started, this, &AAircraftPawn::OnFlare);
    if (InputConfig->IA_SwitchWeapon)
        EIC->BindAction(InputConfig->IA_SwitchWeapon, ETriggerEvent::Started, this, &AAircraftPawn::OnSwitchWeapon);
    if (InputConfig->IA_CycleCamera)
        EIC->BindAction(InputConfig->IA_CycleCamera, ETriggerEvent::Started, this, &AAircraftPawn::OnCycleCamera);
    if (InputConfig->IA_CycleTarget)
        EIC->BindAction(InputConfig->IA_CycleTarget, ETriggerEvent::Started, this, &AAircraftPawn::OnCycleTarget);
}

void AAircraftPawn::UpdateDerived(float DeltaTime)
{
    // CameraManager owns the chase/cockpit FOV + arm logic that depends on flight state
    if (CameraManager)
    {
        CameraManager->Update(DeltaTime, State);
    }

    // FeedbackFX needs MaxSpeedKnots from the data asset to compute speed-based FOV / arm length
    if (FeedbackFX && AircraftData)
    {
        FeedbackFX->Update(DeltaTime, State, AircraftData->MaxSpeedKnots);
    }

    // HUD update last so it reads the freshest state
    if (HUDWidget)
    {
        HUDWidget->UpdateFromState(State, this);
    }
}

// ============================================================
// Flight axes — feed FCS via setters
// ============================================================

void AAircraftPawn::OnPitch(const FInputActionValue& V)
{
    if (!FCS) return;
    const float Val = V.Get<float>();
    
    // Set input immediately, then schedule a return-to-zero
    FCS->SetRawPitch(Val * KeyboardPulseStrength);
    
    GetWorldTimerManager().ClearTimer(PitchPulseTimer);
    GetWorldTimerManager().SetTimer(PitchPulseTimer, [this]()
    {
        if (FCS) FCS->SetRawPitch(0.f);
    }, KeyboardPulseDuration, false);
}

void AAircraftPawn::OnRoll(const FInputActionValue& V)
{
    if (!FCS) return;
    const float Val = V.Get<float>();
    
    FCS->SetRawRoll(Val * KeyboardPulseStrength);
    
    GetWorldTimerManager().ClearTimer(RollPulseTimer);
    GetWorldTimerManager().SetTimer(RollPulseTimer, [this]()
    {
        if (FCS) FCS->SetRawRoll(0.f);
    }, KeyboardPulseDuration, false);
}

void AAircraftPawn::OnYaw(const FInputActionValue& V)
{
    if (!FCS) return;
    const float Val = V.Get<float>();
    
    FCS->SetRawYaw(Val * KeyboardPulseStrength);
    
    GetWorldTimerManager().ClearTimer(YawPulseTimer);
    GetWorldTimerManager().SetTimer(YawPulseTimer, [this]()
    {
        if (FCS) FCS->SetRawYaw(0.f);
    }, KeyboardPulseDuration, false);
}

// ============================================================
// Throttle / airbrake — held-state bools
// ============================================================

void AAircraftPawn::OnAccel(const FInputActionValue& V)
{
    if (FCS) FCS->SetAccelHeld(V.Get<bool>());
}

void AAircraftPawn::OnDecel(const FInputActionValue& V)
{
    if (FCS) FCS->SetDecelHeld(V.Get<bool>());
}

void AAircraftPawn::OnAirbrake(const FInputActionValue& V)
{
    if (FCS) FCS->SetAirbrakeHeld(V.Get<bool>());
}

// ============================================================
// Combat
// ============================================================

void AAircraftPawn::OnFireCannon(const FInputActionValue& V)
{
    FireCannon();
}

void AAircraftPawn::OnFireMissile(const FInputActionValue& V)
{
    FireMissile();
}

void AAircraftPawn::OnFlare(const FInputActionValue& V)
{
    if (CMDispenser)
    {
        // 2 flares, 100ms apart — tune as desired
        CMDispenser->DispenseSalvo(2, 0.1f);
    }
}

void AAircraftPawn::OnSwitchWeapon(const FInputActionValue& V)
{
    // Cycle through missile launchers only (skip index 0 = cannon)
    TArray<UMissileLauncherWeapon*> MissileLaunchers = GetMissileLaunchers();
    if (MissileLaunchers.Num() <= 1 || !Weapons.IsValidIndex(ActiveWeaponIndex)) return;

    // Find current index in the missile launchers array
    int32 CurrentMissileIndex = -1;
    for (int32 i = 0; i < MissileLaunchers.Num(); i++)
    {
        if (MissileLaunchers[i] == Weapons[ActiveWeaponIndex])
        {
            CurrentMissileIndex = i;
            break;
        }
    }

    // If active weapon is not a missile launcher, start at index 0
    if (CurrentMissileIndex == -1)
    {
        CurrentMissileIndex = 0;
    }

    // Cycle to next missile launcher
    CurrentMissileIndex = (CurrentMissileIndex + 1) % MissileLaunchers.Num();

    // Set ActiveWeaponIndex to the corresponding weapon in the Weapons array
    for (int32 i = 0; i < Weapons.Num(); i++)
    {
        if (Weapons[i] == MissileLaunchers[CurrentMissileIndex])
        {
            ActiveWeaponIndex = i;
            break;
        }
    }

    // Update HUD-facing state immediately
    if (Weapons.IsValidIndex(ActiveWeaponIndex) && Weapons[ActiveWeaponIndex])
    {
        State.ActiveWeaponName = FText::FromString(Weapons[ActiveWeaponIndex]->WeaponName);
        State.ActiveWeaponAmmo = Weapons[ActiveWeaponIndex]->Ammo;
    }
}

void AAircraftPawn::OnCycleCamera(const FInputActionValue& V)
{
    if (CameraManager)
    {
        CameraManager->CycleMode();
    }
}

void AAircraftPawn::OnCycleTarget(const FInputActionValue& V)
{
    if (MissileLockSystem)
    {
        MissileLockSystem->CycleTarget();
    }
}

bool AAircraftPawn::IsKeyboardInputActive() const
{
    const APlayerController* PC = Cast<APlayerController>(GetController());
    return PC && !PC->bShowMouseCursor && PC->PlayerInput; // crude check
}