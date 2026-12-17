// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "AI/AircraftAIController.h"
#include "AI/AIBlackboardKeys.h"
#include "AI/AIPatrolArea.h"
#include "AI/AircraftPawnAI.h"
#include "Aircraft/AircraftPawnBase.h"
#include "Aircraft/AircraftFCS.h"
#include "Aircraft/AircraftDataAsset.h"
#include "Weapons/MissileBase.h"
#include "GenericTeamAgentInterface.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "CollisionQueryParams.h"
#include "DrawDebugHelpers.h"

namespace
{
	constexpr float AICtrl_KtsToCMS = 51.4444f;	// 1 knot in cm/s

	const TCHAR* AICtrl_FlightStateName(EAIFlightState S)
	{
		switch (S)
		{
		case EAIFlightState::Patrol:  return TEXT("PATROL");
		case EAIFlightState::Engage:  return TEXT("ENGAGE");
		case EAIFlightState::Evade:   return TEXT("EVADE");
		case EAIFlightState::Recover: return TEXT("RECOVER");
		default:                      return TEXT("?");
		}
	}

	const TCHAR* AICtrl_ThreatName(EAIThreatType T)
	{
		switch (T)
		{
		case EAIThreatType::None:     return TEXT("none");
		case EAIThreatType::Damage:   return TEXT("damage");
		case EAIThreatType::LockedBy: return TEXT("locked");
		case EAIThreatType::Guns:     return TEXT("guns");
		case EAIThreatType::Missile:  return TEXT("missile");
		default:                      return TEXT("?");
		}
	}

	float AICtrl_ThreatLevelOf(EAIThreatType T)
	{
		switch (T)
		{
		case EAIThreatType::Missile:  return 1.0f;
		case EAIThreatType::Guns:     return 0.7f;
		case EAIThreatType::LockedBy: return 0.5f;
		case EAIThreatType::Damage:   return 0.4f;
		default:                      return 0.f;
		}
	}

	float AICtrl_SlewToward(float Prev, float Target, float MaxDelta)
	{
		return Prev + FMath::Clamp(Target - Prev, -MaxDelta, MaxDelta);
	}
}

// ═════════════════════════════════════════════════════════════════════════════
// Construction / possession
// ═════════════════════════════════════════════════════════════════════════════

AAircraftAIController::AAircraftAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	PerceptionComp = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception"));

	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = 800000.f;				// 8 km
	SightConfig->LoseSightRadius = 1000000.f;			// 10 km
	SightConfig->PeripheralVisionAngleDegrees = 90.f;
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = false;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = false;

	PerceptionComp->ConfigureSense(*SightConfig);
	PerceptionComp->SetDominantSense(UAISense_Sight::StaticClass());
}

void AAircraftAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	AIPawn = Cast<AAircraftPawnBase>(InPawn);

	if (AIPawn)
	{
		SetGenericTeamId(FGenericTeamId(AIPawn->TeamId));

		// Controller ticks BEFORE the pawn so the FCS gets this frame's inputs.
		InPawn->AddTickPrerequisiteActor(this);

		Rng.Initialize(static_cast<int32>(InPawn->GetUniqueID()));
		LastHP = static_cast<float>(AIPawn->State.CurrentHP);
		bHasPrevOwnLocation = false;
	}

	UpdateSkill();
	CurrentIntent = FAIControlIntent();
	bKeysValidated = false;

	if (BehaviorTree)
	{
		RunBehaviorTree(BehaviorTree);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("%s: no BehaviorTree assigned on the AI controller."), *GetName());
	}

	if (PerceptionComp)
	{
		PerceptionComp->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &AAircraftAIController::OnPerceptionUpdated);
	}
}

void AAircraftAIController::OnUnPossess()
{
	if (APawn* PossessedPawn = GetPawn())
	{
		PossessedPawn->RemoveTickPrerequisiteActor(this);
	}

	Super::OnUnPossess();

	AIPawn = nullptr;
	CurrentTarget.Reset();
	ThreatActor.Reset();
	ThreatMissile.Reset();
	GunThreatActor.Reset();
	MissilePrevPositions.Reset();
	CurrentThreatType = EAIThreatType::None;
	bUnderAttack = false;
	CurrentIntent = FAIControlIntent();
}

// ═════════════════════════════════════════════════════════════════════════════
// Tick pipeline
// ═════════════════════════════════════════════════════════════════════════════

void AAircraftAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!IsValid(AIPawn) || !AIPawn->FCS || !GetWorld()) return;

	UpdateSkill();
	UpdateKinematics(DeltaSeconds);
	UpdateTerrainInfo(DeltaSeconds);
	UpdateDetection(DeltaSeconds);
	UpdateThreats(DeltaSeconds);
	WriteBlackboard();
	ResolveControls(DeltaSeconds);
	DrawDebugVisuals();
}

void AAircraftAIController::UpdateSkill()
{
	const float S = FMath::Clamp(AISkill, 0.f, 1.f);
	ReactionTimeSec = FMath::Lerp(0.9f, 0.25f, S);
	AimErrorDeg = FMath::Lerp(4.0f, 0.6f, S);
	MaxPullScale = FMath::Lerp(0.8f, 1.0f, S);
}

void AAircraftAIController::UpdateKinematics(float DT)
{
	const FVector Loc = AIPawn->GetActorLocation();
	if (bHasPrevOwnLocation && DT > KINDA_SMALL_NUMBER)
	{
		const FVector Raw = (Loc - PrevOwnLocation) / DT;
		OwnVelocityCMS = FMath::Lerp(OwnVelocityCMS, Raw, FMath::Clamp(DT * 10.f, 0.f, 1.f));
	}
	PrevOwnLocation = Loc;
	bHasPrevOwnLocation = true;
}

float AAircraftAIController::GetSpeedFraction() const
{
	if (!AIPawn) return 0.5f;
	const UAircraftDataAsset* Data = AIPawn->AircraftData;
	const float MaxKts = Data ? Data->MaxSpeedKnots : 1200.f;
	return AIPawn->State.AirspeedKnots / FMath::Max(MaxKts, 1.f);
}

FVector AAircraftAIController::GetFlatForward() const
{
	if (!AIPawn) return FVector::ForwardVector;
	FVector Flat = AIPawn->GetActorForwardVector();
	Flat.Z = 0.f;
	if (Flat.Normalize()) return Flat;

	// Nose straight up/down: use the canopy direction instead
	Flat = AIPawn->GetActorUpVector();
	Flat.Z = 0.f;
	if (Flat.Normalize()) return Flat;

	return FVector::ForwardVector;
}

// ═════════════════════════════════════════════════════════════════════════════
// Terrain
// ═════════════════════════════════════════════════════════════════════════════

bool AAircraftAIController::ProbeFloor(const FVector& WorldLoc, float& OutFloorZ, bool& bOutFromTerrain) const
{
	if (const AAircraftPawnAI* PawnAI = Cast<AAircraftPawnAI>(AIPawn))
	{
		return PawnAI->ProbeFloorZ(WorldLoc, OutFloorZ, bOutFromTerrain);
	}

	// Fallback for non-AI pawn classes: terrain only, traced from above, complex collision
	bOutFromTerrain = false;
	UWorld* World = GetWorld();
	if (!World) return false;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(AIFloorProbeFallback), true, AIPawn);
	FHitResult Hit;
	const FVector Start(WorldLoc.X, WorldLoc.Y, WorldLoc.Z + 500000.f);
	const FVector End(WorldLoc.X, WorldLoc.Y, WorldLoc.Z - 2000000.f);
	if (World->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		OutFloorZ = Hit.ImpactPoint.Z;
		bOutFromTerrain = true;
		return true;
	}
	return false;
}

void AAircraftAIController::UpdateTerrainInfo(float DT)
{
	TerrainTimer -= DT;
	if (TerrainTimer > 0.f) return;
	const float Elapsed = TerrainProbeInterval - TerrainTimer; // approx time since last probe
	TerrainTimer = TerrainProbeInterval;

	UWorld* World = GetWorld();
	const FVector Loc = AIPawn->GetActorLocation();

	// ── Height above land/sea right below us ──
	float FloorHere = 0.f;
	bool bFromTerrain = false;
	if (ProbeFloor(Loc, FloorHere, bFromTerrain))
	{
		bGroundKnown = true;
		bGroundFromTerrain = bFromTerrain;
		GroundZ = FloorHere;
		CurrentAGLM = (Loc.Z - GroundZ) / 100.f;
	}
	else
	{
		bGroundKnown = false;
		bGroundFromTerrain = false;
		CurrentAGLM = Loc.Z / 100.f;
	}

	const float HardDeckCM = HardDeckAGLM * 100.f;

	// ── Sink-rate check: will we reach the ground within PullUpTimeSec? ──
	const float VzMS = OwnVelocityCMS.Z / 100.f;
	const bool bSinkDanger = bGroundKnown && VzMS < -1.f && (CurrentAGLM / -VzMS) < PullUpTimeSec;

	// ── Terrain ahead: ray along the velocity + floor samples at half / full lookahead ──
	bool bImpactAhead = false;
	if (OwnVelocityCMS.SizeSquared() > FMath::Square(1000.f)) // > 10 m/s
	{
		const FVector Ahead = OwnVelocityCMS * GroundLookaheadSec;

		FCollisionQueryParams Params(SCENE_QUERY_STAT(AIGroundAhead), true, AIPawn);
		FHitResult AheadHit;
		bImpactAhead = World->LineTraceSingleByObjectType(AheadHit, Loc, Loc + Ahead,
			FCollisionObjectQueryParams(ECC_WorldStatic), Params);

		if (!bImpactAhead)
		{
			for (const float Frac : { 0.5f, 1.0f })
			{
				const FVector P = Loc + Ahead * Frac;
				float FloorAtP = 0.f;
				bool bTerrainAtP = false;
				if (ProbeFloor(P, FloorAtP, bTerrainAtP) && P.Z < FloorAtP + HardDeckCM)
				{
					bImpactAhead = true;
					break;
				}
			}
		}
	}

	// ── Floor under the current steer point (so tasks can't aim us into a hill) ──
	bSteerPointFloorKnown = false;
	if (CurrentIntent.Type == EAIIntentType::Steer)
	{
		bool bTerrainAtPoint = false;
		bSteerPointFloorKnown = ProbeFloor(CurrentIntent.Point, SteerPointFloorZ, bTerrainAtPoint);
	}

	// Hold the danger flag for 1 s so the pull-up doesn't flicker on and off
	if (CurrentAGLM < HardDeckAGLM || bImpactAhead || bSinkDanger)
	{
		GroundDangerHoldSec = 1.0f;
	}
	else
	{
		GroundDangerHoldSec -= FMath::Max(Elapsed, 0.f);
	}

	const bool bWasDanger = bGroundDanger;
	bGroundDanger = GroundDangerHoldSec > 0.f;
	if (bGroundDanger != bWasDanger)
	{
		UE_LOG(LogTemp, Log, TEXT("%s: ground safety %s (AGL %.0f m, sink %.0f m/s, %s)"),
			*AIPawn->GetName(), bGroundDanger ? TEXT("ENGAGED") : TEXT("released"), CurrentAGLM, -VzMS,
			bGroundKnown ? (bGroundFromTerrain ? TEXT("terrain") : TEXT("sea level")) : TEXT("NO GROUND FOUND"));
	}
}

// ═════════════════════════════════════════════════════════════════════════════
// Detection / target memory
// ═════════════════════════════════════════════════════════════════════════════

bool AAircraftAIController::IsAlive(const AActor* Other) const
{
	if (!IsValid(Other) || Other->IsActorBeingDestroyed()) return false;
	if (const AAircraftPawnBase* P = Cast<AAircraftPawnBase>(Other))
	{
		return P->State.CurrentHP > 0;
	}
	return true;
}

bool AAircraftAIController::IsHostileTeam(const AActor* Other) const
{
	const AAircraftPawnBase* P = Cast<AAircraftPawnBase>(Other);
	return P && IsValid(AIPawn) && P != AIPawn && P->TeamId != AIPawn->TeamId;
}

bool AAircraftAIController::IsHostile(const AActor* Other) const
{
	return IsHostileTeam(Other) && IsAlive(Other);
}

bool AAircraftAIController::HasLineOfSight(const AActor* Other) const
{
	UWorld* World = GetWorld();
	if (!World || !AIPawn || !Other) return false;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(AILineOfSight), false, AIPawn);
	Params.AddIgnoredActor(Other);

	FHitResult Hit;
	return !World->LineTraceSingleByChannel(Hit, AIPawn->GetActorLocation(), Other->GetActorLocation(), ECC_Visibility, Params);
}

AActor* AAircraftAIController::FindNearestHostile(float MaxRangeM) const
{
	UWorld* World = GetWorld();
	if (!World || !AIPawn) return nullptr;

	const FVector Loc = AIPawn->GetActorLocation();
	const float MaxDistSq = FMath::Square(MaxRangeM * 100.f);
	AActor* Best = nullptr;
	float BestDistSq = MaxDistSq;

	for (TActorIterator<AAircraftPawnBase> It(World); It; ++It)
	{
		AAircraftPawnBase* Other = *It;
		if (!IsHostile(Other)) continue;
		const float DistSq = FVector::DistSquared(Loc, Other->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Other;
		}
	}
	return Best;
}

void AAircraftAIController::ReportContact(AActor* Hostile, bool bVisual)
{
	UWorld* World = GetWorld();
	if (!World || !IsHostile(Hostile)) return;
	const float Now = World->GetTimeSeconds();

	if (CurrentTarget.Get() == Hostile)
	{
		TargetLastContactTime = Now;
		if (bVisual) TargetLastSeenTime = Now;
		return;
	}

	// Keep the current target while it's valid and remembered.
	const bool bCurrentValid = CurrentTarget.IsValid() && IsAlive(CurrentTarget.Get())
		&& (Now - TargetLastContactTime) <= TargetMemorySec;
	if (!bCurrentValid)
	{
		SetNewTarget(Hostile, bVisual);
	}
}

void AAircraftAIController::SetNewTarget(AActor* NewTarget, bool bVisual)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;

	CurrentTarget = NewTarget;
	TargetLastContactTime = Now;
	TargetLastSeenTime = bVisual ? Now : -1000.f;
	LastKnownTargetLocation = NewTarget ? NewTarget->GetActorLocation() : FVector::ZeroVector;
	bHasPrevTargetLocation = false;
	TargetVelocityCMS = FVector::ZeroVector;

	if (NewTarget && AIPawn)
	{
		UE_LOG(LogTemp, Log, TEXT("%s: target ACQUIRED %s (%s, %.0f m)"),
			*AIPawn->GetName(), *NewTarget->GetName(), bVisual ? TEXT("visual") : TEXT("contact"),
			FVector::Dist(AIPawn->GetActorLocation(), NewTarget->GetActorLocation()) / 100.f);
	}
}

void AAircraftAIController::LoseTarget(const TCHAR* Reason)
{
	if (CurrentTarget.IsValid() || !CurrentTarget.IsExplicitlyNull())
	{
		UE_LOG(LogTemp, Log, TEXT("%s: target LOST (%s)"), AIPawn ? *AIPawn->GetName() : TEXT("AI"), Reason);
	}
	CurrentTarget.Reset();
	bTargetVisible = false;
	bHasPrevTargetLocation = false;
	TargetVelocityCMS = FVector::ZeroVector;
}

void AAircraftAIController::ScanForHostiles()
{
	UWorld* World = GetWorld();
	const FVector Loc = AIPawn->GetActorLocation();
	const FVector Fwd = AIPawn->GetActorForwardVector();
	const float CosFOV = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(DetectionHalfFOVDeg, 0.f, 180.f)));
	const float MaxDistSq = FMath::Square(DetectionRangeM * 100.f);
	const float CloseCM = CloseAwarenessRangeM * 100.f;

	AActor* BestNew = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();

	for (TActorIterator<AAircraftPawnBase> It(World); It; ++It)
	{
		AAircraftPawnBase* Other = *It;
		if (!IsHostile(Other)) continue;

		const FVector To = Other->GetActorLocation() - Loc;
		const float DistSq = To.SizeSquared();
		if (DistSq > MaxDistSq || DistSq < 1.f) continue;

		const float Dist = FMath::Sqrt(DistSq);
		const bool bClose = Dist <= CloseCM;
		const bool bInFOV = FVector::DotProduct(To / Dist, Fwd) >= CosFOV;
		if (!bClose && !bInFOV) continue;
		if (!HasLineOfSight(Other)) continue;

		if (Other == CurrentTarget.Get())
		{
			ReportContact(Other, true);
		}
		else if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestNew = Other;
		}
	}

	if (BestNew)
	{
		ReportContact(BestNew, true); // only switches if the current target is gone/forgotten
	}
}

void AAircraftAIController::OnPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	if (Stimulus.WasSuccessfullySensed() && IsHostile(Actor))
	{
		ReportContact(Actor, true);
	}
}

void AAircraftAIController::UpdateDetection(float DT)
{
	UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();

	if (CurrentTarget.IsValid() && !IsAlive(CurrentTarget.Get()))
	{
		LoseTarget(TEXT("target dead"));
	}
	else if (!CurrentTarget.IsValid() && !CurrentTarget.IsExplicitlyNull())
	{
		LoseTarget(TEXT("target destroyed"));
	}

	DetectionTimer -= DT;
	if (DetectionTimer <= 0.f)
	{
		DetectionTimer = DetectionScanInterval;
		ScanForHostiles();
	}

	// Damage polling: an HP drop means we were hit (attacker unknown -> nearest hostile)
	const float HP = static_cast<float>(AIPawn->State.CurrentHP);
	if (LastHP >= 0.f && HP < LastHP - KINDA_SMALL_NUMBER)
	{
		LastDamagedTime = Now;
		if (!CurrentTarget.IsValid())
		{
			if (AActor* Suspect = FindNearestHostile(DetectionRangeM))
			{
				ReportContact(Suspect, false);
			}
		}
	}
	LastHP = HP;

	AActor* T = CurrentTarget.Get();
	if (!T)
	{
		bTargetVisible = false;
		return;
	}

	const FVector TLoc = T->GetActorLocation();
	if (bHasPrevTargetLocation && DT > KINDA_SMALL_NUMBER)
	{
		const FVector Raw = (TLoc - PrevTargetLocation) / DT;
		TargetVelocityCMS = FMath::Lerp(TargetVelocityCMS, Raw, FMath::Clamp(DT * 8.f, 0.f, 1.f));
	}
	PrevTargetLocation = TLoc;
	bHasPrevTargetLocation = true;

	bTargetVisible = (Now - TargetLastSeenTime) < 0.5f;
	if (bTargetVisible)
	{
		LastKnownTargetLocation = TLoc;
	}

	const float DistM = FVector::Dist(AIPawn->GetActorLocation(), TLoc) / 100.f;
	if ((Now - TargetLastContactTime) > TargetMemorySec)
	{
		LoseTarget(TEXT("memory expired"));
	}
	else if (DistM > DisengageRangeM)
	{
		LoseTarget(TEXT("beyond disengage range"));
	}
}

// ═════════════════════════════════════════════════════════════════════════════
// Threats
// ═════════════════════════════════════════════════════════════════════════════

bool AAircraftAIController::IsRadarMissileClass(const UClass* Class)
{
	// Walk the class chain by name so we don't depend on the AIM-120 header.
	for (const UClass* C = Class; C; C = C->GetSuperClass())
	{
		if (C->GetFName() == FName(TEXT("AIM120Missile")))
		{
			return true;
		}
	}
	return false;
}

void AAircraftAIController::ScanMissiles(float ElapsedSec)
{
	UWorld* World = GetWorld();
	const FVector Loc = AIPawn->GetActorLocation();
	const float MaxRangeCM = MissileThreatRangeM * 100.f;
	const float CosCone = FMath::Cos(FMath::DegreesToRadians(25.f));

	TMap<TWeakObjectPtr<AActor>, FVector> NewPositions;

	AActor* BestMissile = nullptr;
	FVector BestVel = FVector::ZeroVector;
	float BestTTI = TNumericLimits<float>::Max();
	float BestRangeCM = 0.f;

	for (TActorIterator<AMissileBase> It(World); It; ++It)
	{
		AMissileBase* M = *It;
		if (!IsValid(M) || M->IsActorBeingDestroyed()) continue;

		AActor* Shooter = M->GetInstigator();
		if (!Shooter) Shooter = M->GetOwner();
		if (!Shooter || Shooter == AIPawn || !IsHostileTeam(Shooter)) continue;

		const FVector MLoc = M->GetActorLocation();
		NewPositions.Add(M, MLoc);

		const FVector ToMe = Loc - MLoc;
		const float RangeCM = ToMe.Size();
		if (RangeCM > MaxRangeCM || RangeCM < 1.f) continue;

		const FVector* Prev = MissilePrevPositions.Find(M);
		if (!Prev || ElapsedSec <= KINDA_SMALL_NUMBER) continue;

		const FVector Vel = (MLoc - *Prev) / ElapsedSec;
		const float Speed = Vel.Size();
		if (Speed < 1000.f) continue; // < 10 m/s: not flying yet

		const FVector LOS = ToMe / RangeCM;
		if (FVector::DotProduct(Vel / Speed, LOS) < CosCone) continue; // not pointed at us

		const float ClosingCMS = FVector::DotProduct(Vel - OwnVelocityCMS, LOS);
		const float TTI = RangeCM / FMath::Max(ClosingCMS, 100.f);
		if (TTI < BestTTI)
		{
			BestTTI = TTI;
			BestMissile = M;
			BestVel = Vel;
			BestRangeCM = RangeCM;
		}
	}

	MissilePrevPositions = MoveTemp(NewPositions);

	if (BestMissile)
	{
		if (ThreatMissile.Get() != BestMissile)
		{
			MissileFirstSeenTime = World->GetTimeSeconds();
			UE_LOG(LogTemp, Log, TEXT("%s: MISSILE inbound %s (%.0f m, TTI %.1f s)"),
				*AIPawn->GetName(), *BestMissile->GetName(), BestRangeCM / 100.f, BestTTI);
		}
		ThreatMissile = BestMissile;
		MissileVelocityCMS = BestVel;
		bThreatIsRadarMissile = IsRadarMissileClass(BestMissile->GetClass());
	}
	else
	{
		ThreatMissile.Reset();
		MissileVelocityCMS = FVector::ZeroVector;
	}
}

void AAircraftAIController::ScanGunThreat()
{
	UWorld* World = GetWorld();
	const FVector Loc = AIPawn->GetActorLocation();
	const FVector Fwd = AIPawn->GetActorForwardVector();
	const float MaxDistSq = FMath::Square(GunThreatRangeM * 100.f);
	const float CosTail = FMath::Cos(FMath::DegreesToRadians(GunThreatTailConeDeg));
	const float CosNose = FMath::Cos(FMath::DegreesToRadians(GunThreatNoseConeDeg));

	AActor* Best = nullptr;
	float BestDistSq = MaxDistSq;

	for (TActorIterator<AAircraftPawnBase> It(World); It; ++It)
	{
		AAircraftPawnBase* Other = *It;
		if (!IsHostile(Other)) continue;

		const FVector ToAttacker = Other->GetActorLocation() - Loc;
		const float DistSq = ToAttacker.SizeSquared();
		if (DistSq > BestDistSq || DistSq < 1.f) continue;

		const FVector Dir = ToAttacker.GetSafeNormal();
		const bool bOnOurTail = FVector::DotProduct(-Fwd, Dir) >= CosTail;
		const bool bNoseOnUs = FVector::DotProduct(Other->GetActorForwardVector(), -Dir) >= CosNose;
		if (bOnOurTail && bNoseOnUs)
		{
			BestDistSq = DistSq;
			Best = Other;
		}
	}

	GunThreatActor = Best;
}

void AAircraftAIController::UpdateThreats(float DT)
{
	UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	const FVector Loc = AIPawn->GetActorLocation();

	ThreatScanTimer -= DT;
	if (ThreatScanTimer <= 0.f)
	{
		ThreatScanTimer = ThreatScanInterval;
		const float Elapsed = (LastThreatScanTime > 0.f) ? (Now - LastThreatScanTime) : 0.f;
		LastThreatScanTime = Now;
		ScanMissiles(Elapsed);
		ScanGunThreat();
	}

	EvadeCooldownTimer = FMath::Max(0.f, EvadeCooldownTimer - DT);

	// ── Raw threat, highest priority first ──
	EAIThreatType Raw = EAIThreatType::None;
	AActor* RawActor = nullptr;
	FVector RawVel = FVector::ZeroVector;

	if (AActor* M = ThreatMissile.Get())
	{
		// Keep range/TTI fresh between scans
		const FVector ToMe = Loc - M->GetActorLocation();
		const float RangeCM = ToMe.Size();
		const FVector LOS = RangeCM > 1.f ? ToMe / RangeCM : FVector::ZeroVector;
		const float ClosingCMS = FVector::DotProduct(MissileVelocityCMS - OwnVelocityCMS, LOS);
		ThreatRangeM = RangeCM / 100.f;
		ThreatTTISec = RangeCM / FMath::Max(ClosingCMS, 100.f);

		if ((Now - MissileFirstSeenTime) >= ReactionTimeSec)
		{
			Raw = EAIThreatType::Missile;
			RawActor = M;
			RawVel = MissileVelocityCMS;
		}
	}

	if (Raw == EAIThreatType::None)
	{
		if (AAircraftPawnBase* Gunner = Cast<AAircraftPawnBase>(GunThreatActor.Get()))
		{
			if (IsHostile(Gunner))
			{
				Raw = EAIThreatType::Guns;
				RawActor = Gunner;
				RawVel = Gunner->GetActorForwardVector() * Gunner->State.AirspeedKnots * AICtrl_KtsToCMS;
				ThreatRangeM = FVector::Dist(Loc, Gunner->GetActorLocation()) / 100.f;
				ThreatTTISec = 0.f;
			}
		}
	}

	if (Raw == EAIThreatType::None && (Now - LastDamagedTime) < DamageThreatHoldSec)
	{
		Raw = EAIThreatType::Damage;
		RawActor = CurrentTarget.Get();
		ThreatTTISec = 0.f;
	}

	// ── Does it qualify for defending? ──
	bool bQualifies = false;
	switch (Raw)
	{
	case EAIThreatType::Missile:
		bQualifies = true; // missiles ignore the cooldown
		break;
	case EAIThreatType::Guns:
		bQualifies = EvadeCooldownTimer <= 0.f;
		break;
	case EAIThreatType::Damage:
	{
		// Don't break off an attack because of a hit if the target is right in front of us
		bool bTargetAhead = false;
		if (AActor* T = CurrentTarget.Get())
		{
			const FVector ToT = (T->GetActorLocation() - Loc).GetSafeNormal();
			bTargetAhead = FVector::DotProduct(ToT, AIPawn->GetActorForwardVector()) > FMath::Cos(FMath::DegreesToRadians(30.f));
		}
		bQualifies = EvadeCooldownTimer <= 0.f && !bTargetAhead;
		break;
	}
	default:
		break;
	}

	const bool bWasUnderAttack = bUnderAttack;
	if (bQualifies)
	{
		bUnderAttack = true;
		ThreatClearTimer = ThreatClearDelaySec;
		CurrentThreatType = Raw;
		ThreatActor = RawActor;
		ThreatVelocityCMS = RawVel;
	}
	else
	{
		ThreatClearTimer -= DT;
		if (ThreatClearTimer <= 0.f)
		{
			bUnderAttack = false;
			CurrentThreatType = EAIThreatType::None;
			ThreatActor.Reset();
			ThreatVelocityCMS = FVector::ZeroVector;
		}
		// else: keep reporting the last qualifying threat during the clear delay
	}

	if (bUnderAttack != bWasUnderAttack)
	{
		UE_LOG(LogTemp, Log, TEXT("%s: %s (%s)"), *AIPawn->GetName(),
			bUnderAttack ? TEXT("DEFENSIVE") : TEXT("threat cleared"), AICtrl_ThreatName(CurrentThreatType));
	}
}

void AAircraftAIController::NotifyEvadeFinished()
{
	EvadeCooldownTimer = GunEvadeCooldownSec;

	// Let the AI fight back right away unless a missile is still inbound
	if (CurrentThreatType != EAIThreatType::Missile)
	{
		bUnderAttack = false;
		ThreatClearTimer = 0.f;
		CurrentThreatType = EAIThreatType::None;
		ThreatActor.Reset();
	}
}

bool AAircraftAIController::TryConsumeCountermeasureWindow(float MinIntervalSec)
{
	UWorld* World = GetWorld();
	if (!World) return false;
	const float Now = World->GetTimeSeconds();
	if ((Now - LastCountermeasureTime) < MinIntervalSec) return false;
	LastCountermeasureTime = Now;
	return true;
}

// ═════════════════════════════════════════════════════════════════════════════
// Blackboard (this controller is the only writer of these keys)
// ═════════════════════════════════════════════════════════════════════════════

void AAircraftAIController::WriteBlackboard()
{
	UBlackboardComponent* BB = GetBlackboardComponent();
	if (!BB) return;

	if (!bKeysValidated)
	{
		bKeysValidated = true;
		auto Check = [this, BB](const FName& Key) -> bool
		{
			const bool bOk = BB->GetKeyID(Key) != FBlackboard::InvalidKey;
			if (!bOk)
			{
				UE_LOG(LogTemp, Error, TEXT("%s: Blackboard is missing key '%s' - writes to it are skipped."),
					*GetName(), *Key.ToString());
			}
			return bOk;
		};
		bHasKeyTarget = Check(AIBBKeys::Target);
		bHasKeyTargetLocation = Check(AIBBKeys::TargetLocation);
		bHasKeyUnderAttack = Check(AIBBKeys::bUnderAttack);
		bHasKeyThreatLevel = Check(AIBBKeys::ThreatLevel);
	}

	AActor* T = CurrentTarget.Get();

	if (bHasKeyTarget)
	{
		if (T)
		{
			if (BB->GetValueAsObject(AIBBKeys::Target) != T)
			{
				BB->SetValueAsObject(AIBBKeys::Target, T);
			}
		}
		else if (BB->GetValueAsObject(AIBBKeys::Target) != nullptr)
		{
			BB->ClearValue(AIBBKeys::Target);
		}
	}

	if (bHasKeyTargetLocation && T)
	{
		BB->SetValueAsVector(AIBBKeys::TargetLocation, LastKnownTargetLocation);
	}

	if (bHasKeyUnderAttack && BB->GetValueAsBool(AIBBKeys::bUnderAttack) != bUnderAttack)
	{
		BB->SetValueAsBool(AIBBKeys::bUnderAttack, bUnderAttack);
	}

	if (bHasKeyThreatLevel)
	{
		BB->SetValueAsFloat(AIBBKeys::ThreatLevel, AICtrl_ThreatLevelOf(CurrentThreatType));
	}
}

// ═════════════════════════════════════════════════════════════════════════════
// Intent API
// ═════════════════════════════════════════════════════════════════════════════

void AAircraftAIController::SetSteerIntent(const FVector& WorldPoint, float Throttle, float PullScale)
{
	CurrentIntent.Type = EAIIntentType::Steer;
	CurrentIntent.Point = WorldPoint;
	CurrentIntent.Throttle = Throttle;
	CurrentIntent.PullScale = FMath::Clamp(PullScale, 0.f, 1.f);
	CurrentIntent.Timestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

void AAircraftAIController::SetManualIntent(float Pitch, float Roll, float Yaw, float Throttle)
{
	CurrentIntent.Type = EAIIntentType::Manual;
	CurrentIntent.Pitch = FMath::Clamp(Pitch, -1.f, 1.f);
	CurrentIntent.Roll = FMath::Clamp(Roll, -1.f, 1.f);
	CurrentIntent.Yaw = FMath::Clamp(Yaw, -1.f, 1.f);
	CurrentIntent.Throttle = Throttle;
	CurrentIntent.Timestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

void AAircraftAIController::SetExtendIntent(float Throttle, float DiveDeg)
{
	CurrentIntent.Type = EAIIntentType::Extend;
	CurrentIntent.Throttle = Throttle;
	CurrentIntent.DiveDeg = FMath::Clamp(DiveDeg, -30.f, 45.f);
	CurrentIntent.Timestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

void AAircraftAIController::SteerToward(const FVector& Target, float /*DT*/)
{
	SetSteerIntent(Target, AIThrottle, 1.f);
}

void AAircraftAIController::SetAIThrottle(float Value)
{
	AIThrottle = FMath::Clamp(Value, 0.f, MaxAIThrottle);
	CurrentIntent.Throttle = AIThrottle; // legacy tasks set throttle after steering
}

void AAircraftAIController::FlyStraight(float Throttle)
{
	SetExtendIntent(Throttle, 0.f);
}

void AAircraftAIController::SetFlightState(EAIFlightState NewState)
{
	if (NewState == CurrentFlightState) return;
	UE_LOG(LogTemp, Log, TEXT("%s: %s -> %s"), AIPawn ? *AIPawn->GetName() : *GetName(),
		AICtrl_FlightStateName(CurrentFlightState), AICtrl_FlightStateName(NewState));
	CurrentFlightState = NewState;
}

// ═════════════════════════════════════════════════════════════════════════════
// Steering law
// ═════════════════════════════════════════════════════════════════════════════

void AAircraftAIController::ComputeSteerCommands(const FVector& Point, float PullScale, bool bForceWingsLevel, float DT,
												 float& OutPitch, float& OutRoll, float& OutYaw)
{
	OutPitch = PrevPitch;
	OutRoll = PrevRoll;
	OutYaw = PrevYaw;

	const FVector Loc = AIPawn->GetActorLocation();
	const FVector D = (Point - Loc).GetSafeNormal();
	if (D.IsNearlyZero()) return;

	const FVector Fwd = AIPawn->GetActorForwardVector();
	const FVector Right = AIPawn->GetActorRightVector();
	const FVector Up = AIPawn->GetActorUpVector();

	const float f = FVector::DotProduct(D, Fwd);
	const float r = FVector::DotProduct(D, Right);
	const float u = FVector::DotProduct(D, Up);

	const float AO = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(f, -1.f, 1.f)));
	const float PitchAng = FMath::RadiansToDegrees(FMath::Atan2(u, f));
	const float YawAng = FMath::RadiansToDegrees(FMath::Atan2(r, f));

	// World bank: + = right wing down
	const float BankDeg = FMath::RadiansToDegrees(FMath::Atan2(-Right.Z, Up.Z));

	bool bWorldBank = bForceWingsLevel;
	bool bRearDeadZone = false;
	float DesiredBank = 0.f;

	if (!bForceWingsLevel)
	{
		if (bRearCommitted && AO < 120.f)
		{
			bRearCommitted = false;
		}

		if (AO > 150.f && FMath::Abs(r) < 0.15f && FMath::Abs(u) < 0.15f)
		{
			// Point almost dead astern: atan2(r,u) is unstable. Commit to a turn.
			if (!bRearCommitted)
			{
				bRearCommitted = true;
				CommittedSide = (FMath::Abs(r) > 0.02f) ? (r > 0.f ? 1 : -1) : LastTurnSide;
			}
			const bool bLoop = CurrentAGLM < 1500.f || GetSpeedFraction() > 0.7f;
			DesiredBank = bLoop ? 0.f : CommittedSide * 80.f;
			bWorldBank = true;
			bRearDeadZone = true;
		}
	}

	float RollErr;
	if (bWorldBank)
	{
		RollErr = FMath::FindDeltaAngleDegrees(BankDeg, DesiredBank);
	}
	else
	{
		RollErr = FMath::RadiansToDegrees(FMath::Atan2(r, u)); // roll to put the point above the canopy
		if (FMath::Abs(RollErr) > 10.f)
		{
			LastTurnSide = RollErr > 0.f ? 1 : -1;
		}
	}

	// Push instead of rolling inverted for small offsets below the nose
	const bool bPush = !bWorldBank && AO < 30.f && FMath::Abs(RollErr) > 135.f;
	const float RollErrUsed = bPush ? RollErr - FMath::Sign(RollErr) * 180.f : RollErr;

	// Derivative on error (sign-safe damping)
	float dRollErr = 0.f;
	if (bHasPrevRollErr && DT > KINDA_SMALL_NUMBER)
	{
		dRollErr = FMath::Clamp(FMath::FindDeltaAngleDegrees(PrevRollErr, RollErrUsed) / DT, -720.f, 720.f);
	}
	PrevRollErr = RollErrUsed;
	bHasPrevRollErr = true;

	// ── Coarse: bank-to-turn ──
	const float RollC = FMath::Clamp(RollKp * RollErrUsed / 90.f + RollKd * dRollErr / 180.f, -1.f, 1.f);

	float PullFactor = 1.f - FMath::Clamp((FMath::Abs(RollErrUsed) - 20.f) / 70.f, 0.f, 1.f);
	if (AO > 90.f)
	{
		PullFactor = FMath::Max(PullFactor, 0.25f);
	}

	float PitchC;
	if (bPush)
	{
		PitchC = -FMath::Clamp(PushKp * AO / 30.f, 0.f, MaxPush);
	}
	else if (bWorldBank && !bRearDeadZone)
	{
		// Wings-level modes (extend, ground recovery): signed pitch toward the point
		PitchC = FMath::Clamp(PitchKp * PitchAng / 45.f, -MaxPush, 1.f) * PullFactor * PullScale * MaxPullScale;
	}
	else
	{
		PitchC = FMath::Clamp(PitchKp * AO / 45.f, 0.f, 1.f) * PullFactor * PullScale * MaxPullScale;
	}

	const float YawC = bRearDeadZone ? 0.f : FMath::Clamp(YawKp * YawAng / 30.f, -1.f, 1.f) * 0.5f;

	// ── Fine: small angles, aim with pitch/yaw, no roll chasing ──
	const float SafeFine = FMath::Max(FineAimDeg, 0.5f);
	const float PitchF = FMath::Clamp(FineKp * PitchAng / SafeFine, -1.f, 1.f);
	const float YawF = FMath::Clamp(FineYawKp * YawAng / SafeFine, -1.f, 1.f);
	const float RollF = 0.f;

	const float W = bWorldBank ? 1.f : FMath::SmoothStep(SafeFine, SafeFine * 2.5f, AO); // 0 fine, 1 coarse

	OutPitch = FMath::Lerp(PitchF, PitchC, W);
	OutRoll = FMath::Lerp(RollF, RollC, W);
	OutYaw = FMath::Lerp(YawF, YawC, W);
}

void AAircraftAIController::ResolveControls(float DT)
{
	UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	const FVector Loc = AIPawn->GetActorLocation();

	FAIControlIntent Intent = CurrentIntent;

	// Stale intent (no task refreshed it): wings-level cruise
	if (Intent.Type == EAIIntentType::None || (Now - Intent.Timestamp) > 0.5f)
	{
		Intent.Type = EAIIntentType::Extend;
		Intent.Throttle = 0.6f;
		Intent.DiveDeg = 0.f;
	}

	bool bForceWingsLevel = false;

	// ── A) Safety override: wins over every intent ──
	if (bGroundDanger)
	{
		Intent.Type = EAIIntentType::Steer;
		Intent.Point = Loc + GetFlatForward() * 100000.f + FVector(0.f, 0.f, 60000.f);
		Intent.Throttle = MaxAIThrottle;
		Intent.PullScale = 1.f;
		bForceWingsLevel = true;
	}

	if (Intent.Type == EAIIntentType::Steer)
	{
		const float CeilingCM = MaxAIAltitudeM * 100.f;
		if (Loc.Z > CeilingCM)
		{
			Intent.Point.Z = FMath::Min(Intent.Point.Z, CeilingCM - 50000.f);
		}
		else
		{
			Intent.Point.Z = FMath::Min(Intent.Point.Z, CeilingCM);
		}

		if (!bForceWingsLevel)
		{
			// Never aim below the hard deck: neither under us nor under the steer point
			float FloorZ = -TNumericLimits<float>::Max();
			if (bGroundKnown)          FloorZ = FMath::Max(FloorZ, GroundZ);
			if (bSteerPointFloorKnown) FloorZ = FMath::Max(FloorZ, SteerPointFloorZ);
			if (FloorZ > -TNumericLimits<float>::Max())
			{
				Intent.Point.Z = FMath::Max(Intent.Point.Z, FloorZ + (HardDeckAGLM + 200.f) * 100.f);
			}
		}
	}

	// ── B..E) Commands ──
	float Pitch = PrevPitch, Roll = PrevRoll, Yaw = PrevYaw;
	switch (Intent.Type)
	{
	case EAIIntentType::Steer:
		ComputeSteerCommands(Intent.Point, Intent.PullScale, bForceWingsLevel, DT, Pitch, Roll, Yaw);
		DebugSteerPoint = Intent.Point;
		break;

	case EAIIntentType::Manual:
		Pitch = Intent.Pitch;
		Roll = Intent.Roll;
		Yaw = Intent.Yaw;
		bHasPrevRollErr = false; // don't carry a stale derivative into the next steer
		DebugSteerPoint = Loc + AIPawn->GetActorForwardVector() * 100000.f;
		break;

	case EAIIntentType::Extend:
	{
		const float DiveRad = FMath::DegreesToRadians(Intent.DiveDeg);
		const FVector Point = Loc + GetFlatForward() * 300000.f - FVector(0.f, 0.f, FMath::Tan(DiveRad) * 300000.f);
		ComputeSteerCommands(Point, 0.4f, true, DT, Pitch, Roll, Yaw);
		DebugSteerPoint = Point;
		break;
	}

	default:
		break;
	}

	const float Throttle = FMath::Clamp(Intent.Throttle, 0.f, MaxAIThrottle);

	// ── F) Slew + single output ──
	if (DT > KINDA_SMALL_NUMBER)
	{
		Pitch = AICtrl_SlewToward(PrevPitch, FMath::Clamp(Pitch, -1.f, 1.f), InputSlewPerSec * DT);
		Roll = AICtrl_SlewToward(PrevRoll, FMath::Clamp(Roll, -1.f, 1.f), RollSlewPerSec * DT);
		Yaw = AICtrl_SlewToward(PrevYaw, FMath::Clamp(Yaw, -1.f, 1.f), InputSlewPerSec * DT);
	}
	else
	{
		Pitch = PrevPitch;
		Roll = PrevRoll;
		Yaw = PrevYaw;
	}

	PrevPitch = Pitch;
	PrevRoll = Roll;
	PrevYaw = Yaw;

	AIPawn->FCS->SetRawInputs(Pitch, Roll, Yaw, Throttle); // the ONLY AI call to SetRawInputs
}

// ═════════════════════════════════════════════════════════════════════════════
// Debug
// ═════════════════════════════════════════════════════════════════════════════

FString AAircraftAIController::GetDebugStateString() const
{
	const AActor* T = CurrentTarget.Get();
	return FString::Printf(TEXT("%s %s  thr=%s(%.1f)  tgt=%s%s  AGL=%.0fm(%s)%s"),
		AICtrl_FlightStateName(CurrentFlightState),
		*DebugStateText,
		AICtrl_ThreatName(CurrentThreatType),
		AICtrl_ThreatLevelOf(CurrentThreatType),
		T ? *T->GetName() : TEXT("none"),
		(T && !bTargetVisible) ? TEXT("(mem)") : TEXT(""),
		CurrentAGLM,
		bGroundKnown ? (bGroundFromTerrain ? TEXT("terrain") : TEXT("sea")) : TEXT("NO GROUND"),
		bGroundDanger ? TEXT("  PULL-UP") : TEXT(""));
}

void AAircraftAIController::DrawDebugVisuals() const
{
#if ENABLE_DRAW_DEBUG
	const AAircraftPawnAI* PawnAI = Cast<AAircraftPawnAI>(AIPawn);
	if (!PawnAI || !PawnAI->bShowDebugVisualization) return;

	UWorld* World = GetWorld();
	const FVector Loc = PawnAI->GetActorLocation();

	DrawDebugLine(World, Loc, DebugSteerPoint, FColor::Green, false, -1.f, 0, 8.f);
	DrawDebugSphere(World, DebugSteerPoint, 600.f, 8, FColor::Green, false, -1.f, 0, 4.f);

	if (const AActor* T = CurrentTarget.Get())
	{
		DrawDebugLine(World, Loc, T->GetActorLocation(), bTargetVisible ? FColor::Red : FColor(128, 0, 0), false, -1.f, 0, 6.f);
	}

	if (const AActor* Threat = ThreatActor.Get())
	{
		DrawDebugLine(World, Loc, Threat->GetActorLocation(), FColor::Yellow, false, -1.f, 0, 10.f);
	}

	if (const AAIPatrolArea* PA = PawnAI->PatrolArea.Get())
	{
		if (PA->bDrawDebugInGame)
		{
			DrawDebugBox(World, PA->GetCenter(), PA->GetScaledExtent(),
				PA->GetBoxRotation(), FColor(255, 140, 0), false, -1.f, 0, 60.f);
		}
	}
#endif
}