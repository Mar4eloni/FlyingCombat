// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "AI/AircraftPawnAI.h"
#include "Aircraft/AircraftFCS.h"
#include "Weapons/MissileLockSystem.h"
#include "DrawDebugHelpers.h"

AAircraftPawnAI::AAircraftPawnAI()
{
    // Force AI controller possession when placed in level OR spawned at runtime
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AutoPossessPlayer = EAutoReceiveInput::Disabled;

    // No camera, no spring arm, no HUD — by construction.
    // Nothing for the player's camera manager to find/switch to.
}

void AAircraftPawnAI::BeginPlay()
{
    Super::BeginPlay();

    // AI's MissileLockSystem doesn't have a camera — pass nullptr.
    // The system uses screen-center proximity as a lock-speed factor; without a camera,
    // it falls back to cone scanning only. That's fine for AI — they don't need a HUD reticle.
    if (MissileLockSystem)
    {
        MissileLockSystem->Initialize(nullptr);
    }

    // Bootstrap with forward velocity so the plane doesn't stall + pancake on spawn
    InitializeFlight(SpawnThrottle, SpawnCruiseSpeedKnots);

    UE_LOG(LogTemp, Log,
        TEXT("AI Aircraft %s spawned at %s — throttle=%.2f, speed=%.0f kts"),
        *GetName(), *GetActorLocation().ToString(),
        SpawnThrottle, SpawnCruiseSpeedKnots);
}

void AAircraftPawnAI::UpdateDerived(float DeltaTime)
{
    if (!bShowDebugVisualization) return;

#if ENABLE_DRAW_DEBUG
    const FVector Loc = GetActorLocation();

    // Sphere around the plane so you can spot it from across the level
    DrawDebugSphere(GetWorld(), Loc, DebugSphereRadius, 12, DebugColor,
        false, -1.f, 0, 4.f);

    // Forward arrow showing heading
    DrawDebugDirectionalArrow(GetWorld(), Loc,
        Loc + GetActorForwardVector() * (DebugSphereRadius * 2.f),
        80.f, DebugColor, false, -1.f, 0, 6.f);

    // Telemetry readout floating above the plane
    const FString Info = FString::Printf(
        TEXT("%s\nALT %.0fft  SPD %.0fkts  HP %d"),
        *GetName(),
        State.AltitudeFt,
        State.AirspeedKnots,
        State.CurrentHP);

    DrawDebugString(GetWorld(),
        Loc + FVector(0, 0, 600.f),
        Info,
        nullptr,
        DebugColor,
        0.f, true, 1.2f);
#endif
}

void AAircraftPawnAI::OnDestroyed_Aircraft()
{
    // TODO: spawn explosion FX, award score to killer, drop debris
    Super::OnDestroyed_Aircraft();
}