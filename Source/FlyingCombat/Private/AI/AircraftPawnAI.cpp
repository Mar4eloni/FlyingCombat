// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "AI/AircraftPawnAI.h"
#include "AI/AircraftAIController.h"
#include "Aircraft/AircraftFCS.h"
#include "Weapons/MissileLockSystem.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"

AAircraftPawnAI::AAircraftPawnAI()
{
    // Force AI controller possession when placed in level OR spawned at runtime
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AutoPossessPlayer = EAutoReceiveInput::Disabled;

    // AI aircraft are on team 1, player is on team 0 (default)
    TeamId = 1;

    // No camera, no spring arm, no HUD — by construction.
    // Nothing for the player's camera manager to find/switch to.
}

void AAircraftPawnAI::BeginPlay()
{
    Super::BeginPlay();

    // Fallback patrol center when no PatrolArea is assigned
    SpawnLocation = GetActorLocation();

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

bool AAircraftPawnAI::ProbeFloorZ(const FVector& WorldLoc, float& OutFloorZ, bool& bOutFromTerrain) const
{
    bOutFromTerrain = false;
    bool bFound = false;
    float FloorZ = -TNumericLimits<float>::Max();

    if (UWorld* World = GetWorld())
    {
        // Start well above the plane: landscape heightfields are one-sided, so a trace
        // starting below the surface (plane already underground) would miss it.
        const FVector Start(WorldLoc.X, WorldLoc.Y, WorldLoc.Z + 500000.f);   // +5 km
        const FVector End(WorldLoc.X, WorldLoc.Y, WorldLoc.Z - 2000000.f);    // -20 km

        FCollisionQueryParams Params(SCENE_QUERY_STAT(AIFloorProbe), /*bTraceComplex*/ true, this);

        // 1) Landscape / static terrain meshes
        FHitResult Hit;
        if (World->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
        {
            FloorZ = Hit.ImpactPoint.Z;
            bFound = true;
            bOutFromTerrain = true;
        }
        else
        {
            // 2) Fallback channel. Skip any pawn in the column (other aircraft) and re-trace below it.
            FVector From = Start;
            for (int32 Attempt = 0; Attempt < 4; ++Attempt)
            {
                FHitResult ChHit;
                if (!World->LineTraceSingleByChannel(ChHit, From, End, TerrainTraceChannel, Params)) break;

                const AActor* HitActor = ChHit.GetActor();
                if (HitActor && HitActor->IsA<APawn>())
                {
                    Params.AddIgnoredActor(HitActor);
                    From = ChHit.ImpactPoint - FVector(0.f, 0.f, 10.f);
                    continue;
                }

                FloorZ = ChHit.ImpactPoint.Z;
                bFound = true;
                bOutFromTerrain = true;
                break;
            }
        }
    }

    // 3) Sea surface counts as ground (water planes usually have no collision)
    if (bUseSeaLevelFloor)
    {
        const float SeaZ = SeaLevelM * 100.f;
        if (!bFound || SeaZ > FloorZ)
        {
            FloorZ = SeaZ;
            bOutFromTerrain = false;
        }
        bFound = true;
    }

    if (bFound)
    {
        OutFloorZ = FloorZ;
    }
    return bFound;
}

void AAircraftPawnAI::EnforceGroundFloor()
{
    if (!bEnforceGroundFloor) return;

    float FloorZ = 0.f;
    bool bFromTerrain = false;
    if (!ProbeFloorZ(GetActorLocation(), FloorZ, bFromTerrain)) return;

    const float MinZ = FloorZ + HardFloorClearanceM * 100.f;
    FVector Loc = GetActorLocation();
    const bool bBelow = Loc.Z < MinZ;

    if (bBelow)
    {
        // Pop back above the surface and kill the sink rate. The controller's
        // ground-safety pull-up turns the nose up over the next frames.
        Loc.Z = MinZ;
        SetActorLocation(Loc, false, nullptr, ETeleportType::TeleportPhysics);
        if (State.WorldVelocity.Z < 0.f)
        {
            State.WorldVelocity.Z = 0.f;
        }
    }

    if (bBelow != bFloorClampActive)
    {
        bFloorClampActive = bBelow;
        UE_LOG(LogTemp, Warning, TEXT("%s: ground floor clamp %s (%s at Z=%.0f m)"),
            *GetName(), bBelow ? TEXT("ACTIVE") : TEXT("released"),
            bFromTerrain ? TEXT("terrain") : TEXT("sea level"), FloorZ / 100.f);
    }
}

void AAircraftPawnAI::UpdateDerived(float DeltaTime)
{
    // Runs at the end of the base Tick, AFTER the flight model moved the plane.
    EnforceGroundFloor();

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
    FString Info = FString::Printf(
        TEXT("%s\nALT %.0fft  SPD %.0fkts  HP %d"),
        *GetName(),
        State.AltitudeFt,
        State.AirspeedKnots,
        State.CurrentHP);

    if (const AAircraftAIController* AIC = Cast<AAircraftAIController>(GetController()))
    {
        Info += TEXT("\n") + AIC->GetDebugStateString();
    }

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