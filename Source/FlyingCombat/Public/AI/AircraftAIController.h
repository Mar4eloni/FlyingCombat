// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "AI/AircraftAITypes.h"
#include "AircraftAIController.generated.h"

class AAircraftPawnBase;
class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class UBehaviorTree;
class UBlackboardComponent;

/** What the active BT task asked the controller to do this frame (plain C++, not reflected). */
enum class EAIIntentType : uint8 { None, Steer, Manual, Extend };

struct FAIControlIntent
{
	EAIIntentType Type = EAIIntentType::None;
	FVector Point = FVector::ZeroVector;
	float Throttle = 0.6f;
	float PullScale = 1.f;
	float Pitch = 0.f;
	float Roll = 0.f;
	float Yaw = 0.f;
	float DiveDeg = 0.f;
	float Timestamp = -1000.f;
};

/**
 * AI Controller for enemy aircraft: the brain and the hands.
 * BT tasks only set INTENT (SetSteerIntent / SetManualIntent / SetExtendIntent).
 * Tick owns sensing, threats, the blackboard writes, and the ONLY FCS->SetRawInputs call.
 */
UCLASS()
class FLYINGCOMBAT_API AAircraftAIController : public AAIController
{
	GENERATED_BODY()

public:
	AAircraftAIController();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	// ── Intent API (what BT tasks call) ──────────────────────────────────────
	/** Steer to a world point with the bank-to-turn law. PullScale 0..1 limits aggressiveness. */
	void SetSteerIntent(const FVector& WorldPoint, float Throttle, float PullScale = 1.f);
	/** Direct stick for scripted maneuvers. Still passes through ground safety and slew. */
	void SetManualIntent(float Pitch, float Roll, float Yaw, float Throttle);
	/** Wings-level energy recovery: nose DiveDeg below the horizon (0 = level). */
	void SetExtendIntent(float Throttle, float DiveDeg);

	void SetDebugStateText(const FString& Text) { DebugStateText = Text; }
	EAIFlightState GetFlightState() const { return CurrentFlightState; }
	void SetFlightState(EAIFlightState NewState);

	// ── Legacy wrappers (old tasks still call these; they now only set intent) ──
	void SteerToward(const FVector& Target, float DT);
	void SetAIThrottle(float Value);
	void FlyStraight(float Throttle);

	// ── Detection / target ──────────────────────────────────────────────────
	/** Tell the brain about a hostile. bVisual = we can actually see it. */
	void ReportContact(AActor* Hostile, bool bVisual);
	bool IsHostile(const AActor* Other) const;
	bool IsAlive(const AActor* Other) const;
	AActor* GetCurrentTarget() const { return CurrentTarget.Get(); }
	bool IsTargetVisible() const { return bTargetVisible; }
	FVector GetLastKnownTargetLocation() const { return LastKnownTargetLocation; }
	/** Target velocity in cm/s (position-delta estimate). */
	FVector GetTargetVelocity() const { return TargetVelocityCMS; }
	/** Our own velocity in cm/s (position-delta estimate). */
	FVector GetOwnVelocity() const { return OwnVelocityCMS; }

	// ── Threats ─────────────────────────────────────────────────────────────
	EAIThreatType GetThreatType() const { return CurrentThreatType; }
	AActor* GetThreatActor() const { return ThreatActor.Get(); }
	FVector GetThreatVelocity() const { return ThreatVelocityCMS; }
	float GetThreatTTI() const { return ThreatTTISec; }
	float GetThreatRangeM() const { return ThreatRangeM; }
	bool IsThreatRadarMissile() const { return bThreatIsRadarMissile; }
	/** Evade task calls this when a maneuver ends: starts the gun/damage cooldown. */
	void NotifyEvadeFinished();
	/** Returns true (and consumes the window) if at least MinIntervalSec passed since the last countermeasure. */
	bool TryConsumeCountermeasureWindow(float MinIntervalSec);

	// ── Terrain / limits ────────────────────────────────────────────────────
	float GetAGLM() const { return CurrentAGLM; }
	bool IsGroundDanger() const { return bGroundDanger; }
	float GetHardDeckAGLM() const { return HardDeckAGLM; }
	float GetMaxAIThrottle() const { return MaxAIThrottle; }

	// ── Skill-derived values ────────────────────────────────────────────────
	float GetAimErrorDeg() const { return AimErrorDeg; }
	float GetReactionTimeSec() const { return ReactionTimeSec; }
	FRandomStream& GetRandomStream() { return Rng; }

	FString GetDebugStateString() const;

	// ── Public references (kept for existing tasks / Blueprints) ────────────
	UPROPERTY()
	TObjectPtr<AAircraftPawnBase> AIPawn;

	/** Behavior tree to run on possess (set in BP_AircraftAIController). */
	UPROPERTY(EditAnywhere, Category = "AI")
	TObjectPtr<UBehaviorTree> BehaviorTree;

	/** Current requested throttle (legacy; clamped to MaxAIThrottle). */
	UPROPERTY(EditAnywhere, Category = "AI")
	float AIThrottle = 0.6f;

	// ── Skill ───────────────────────────────────────────────────────────────
	/** 0 = rookie, 1 = ace. Scales reaction time, aim error and pull aggressiveness. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Skill", meta = (ClampMin = "0", ClampMax = "1"))
	float AISkill = 0.5f;

	// ── Throttle ────────────────────────────────────────────────────────────
	/** Hard cap on every AI throttle command (prevents unbeatable AI speed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Throttle", meta = (ClampMin = "0.1", ClampMax = "1"))
	float MaxAIThrottle = 0.9f;

	// ── Detection ───────────────────────────────────────────────────────────
	/** Max range for our own visual scan (m). */
	UPROPERTY(EditAnywhere, Category = "AI|Detection", meta = (ClampMin = "100", UIMax = "20000"))
	float DetectionRangeM = 8000.f;

	/** Half-angle of the visual scan cone around the nose (deg). */
	UPROPERTY(EditAnywhere, Category = "AI|Detection", meta = (ClampMin = "0", ClampMax = "180"))
	float DetectionHalfFOVDeg = 110.f;

	/** Inside this range hostiles are seen in any direction (m). */
	UPROPERTY(EditAnywhere, Category = "AI|Detection", meta = (ClampMin = "100", UIMax = "5000"))
	float CloseAwarenessRangeM = 1500.f;

	/** Seconds a target is remembered after the last contact. */
	UPROPERTY(EditAnywhere, Category = "AI|Detection", meta = (ClampMin = "1", UIMax = "30"))
	float TargetMemorySec = 8.f;

	/** Beyond this range the target is dropped and the AI returns to patrol (m). */
	UPROPERTY(EditAnywhere, Category = "AI|Detection", meta = (ClampMin = "1000", UIMax = "30000"))
	float DisengageRangeM = 12000.f;

	/** Seconds between visual scans. */
	UPROPERTY(EditAnywhere, Category = "AI|Detection", meta = (ClampMin = "0.05", UIMax = "2"))
	float DetectionScanInterval = 0.25f;

	// ── Threat ──────────────────────────────────────────────────────────────
	/** Seconds between missile / gun-threat scans. */
	UPROPERTY(EditAnywhere, Category = "AI|Threat", meta = (ClampMin = "0.05", UIMax = "2"))
	float ThreatScanInterval = 0.2f;

	/** Inbound missiles inside this range are threats (m). */
	UPROPERTY(EditAnywhere, Category = "AI|Threat", meta = (ClampMin = "500", UIMax = "15000"))
	float MissileThreatRangeM = 6000.f;

	/** Gun threat: attacker within this range behind us (m). */
	UPROPERTY(EditAnywhere, Category = "AI|Threat", meta = (ClampMin = "200", UIMax = "5000"))
	float GunThreatRangeM = 1500.f;

	/** Gun threat: attacker within this angle of our tail (deg). */
	UPROPERTY(EditAnywhere, Category = "AI|Threat", meta = (ClampMin = "5", ClampMax = "90"))
	float GunThreatTailConeDeg = 60.f;

	/** Gun threat: attacker's nose points at us within this angle (deg). */
	UPROPERTY(EditAnywhere, Category = "AI|Threat", meta = (ClampMin = "1", ClampMax = "45"))
	float GunThreatNoseConeDeg = 15.f;

	/** Seconds a damage hit counts as a threat. */
	UPROPERTY(EditAnywhere, Category = "AI|Threat", meta = (ClampMin = "0.5", UIMax = "5"))
	float DamageThreatHoldSec = 1.5f;

	/** Threat must be gone this long before bUnderAttack clears (hysteresis). */
	UPROPERTY(EditAnywhere, Category = "AI|Threat", meta = (ClampMin = "0.25", UIMax = "5"))
	float ThreatClearDelaySec = 1.0f;

	/** After an evade ends, guns/damage can't trigger another evade for this long. Missiles ignore it. */
	UPROPERTY(EditAnywhere, Category = "AI|Threat", meta = (ClampMin = "0", UIMax = "10"))
	float GunEvadeCooldownSec = 2.5f;

	// ── Terrain ─────────────────────────────────────────────────────────────
	/** Below this height above ground the safety pull-up overrides everything (m). */
	UPROPERTY(EditAnywhere, Category = "AI|Terrain", meta = (ClampMin = "50", UIMax = "2000"))
	float HardDeckAGLM = 300.f;

	/** Ground-impact prediction horizon along the velocity (s). */
	UPROPERTY(EditAnywhere, Category = "AI|Terrain", meta = (ClampMin = "1", UIMax = "10"))
	float GroundLookaheadSec = 4.f;

	/** AI won't climb above this world height (m). */
	UPROPERTY(EditAnywhere, Category = "AI|Terrain", meta = (ClampMin = "500", UIMax = "20000"))
	float MaxAIAltitudeM = 11000.f;

	/** Seconds between terrain probes. */
	UPROPERTY(EditAnywhere, Category = "AI|Terrain", meta = (ClampMin = "0.05", UIMax = "1"))
	float TerrainProbeInterval = 0.2f;

	/** Pull up when (height above ground / sink rate) drops below this many seconds. */
	UPROPERTY(EditAnywhere, Category = "AI|Terrain", meta = (ClampMin = "1", UIMax = "15"))
	float PullUpTimeSec = 6.f;

	// ── Steering law (starting values, tune in PIE) ─────────────────────────
	/** Roll proportional gain (per 90 deg of roll error). */
	UPROPERTY(EditAnywhere, Category = "AI|Steering", meta = (ClampMin = "0", UIMax = "4"))
	float RollKp = 1.6f;

	/** Roll derivative gain (per 180 deg/s of roll-error change). */
	UPROPERTY(EditAnywhere, Category = "AI|Steering", meta = (ClampMin = "0", UIMax = "2"))
	float RollKd = 0.25f;

	/** Pull gain (per 45 deg angle-off). */
	UPROPERTY(EditAnywhere, Category = "AI|Steering", meta = (ClampMin = "0", UIMax = "4"))
	float PitchKp = 1.4f;

	/** Coordinating yaw gain (per 30 deg). */
	UPROPERTY(EditAnywhere, Category = "AI|Steering", meta = (ClampMin = "0", UIMax = "2"))
	float YawKp = 0.6f;

	/** Push gain for small offsets below the nose. */
	UPROPERTY(EditAnywhere, Category = "AI|Steering", meta = (ClampMin = "0", UIMax = "2"))
	float PushKp = 1.0f;

	/** Max negative pitch command when pushing. */
	UPROPERTY(EditAnywhere, Category = "AI|Steering", meta = (ClampMin = "0", ClampMax = "1"))
	float MaxPush = 0.6f;

	/** Fine-aim pitch gain. */
	UPROPERTY(EditAnywhere, Category = "AI|Steering", meta = (ClampMin = "0", UIMax = "2"))
	float FineKp = 1.0f;

	/** Fine-aim yaw gain. */
	UPROPERTY(EditAnywhere, Category = "AI|Steering", meta = (ClampMin = "0", UIMax = "2"))
	float FineYawKp = 0.8f;

	/** Below this angle-off the AI aims with pitch/yaw instead of rolling (deg). */
	UPROPERTY(EditAnywhere, Category = "AI|Steering", meta = (ClampMin = "1", UIMax = "20"))
	float FineAimDeg = 6.f;

	/** Max change of pitch/yaw command per second. */
	UPROPERTY(EditAnywhere, Category = "AI|Steering", meta = (ClampMin = "0.5", UIMax = "20"))
	float InputSlewPerSec = 4.f;

	/** Max change of roll command per second. */
	UPROPERTY(EditAnywhere, Category = "AI|Steering", meta = (ClampMin = "0.5", UIMax = "20"))
	float RollSlewPerSec = 6.f;

protected:
	UPROPERTY(VisibleAnywhere, Category = "AI")
	TObjectPtr<UAIPerceptionComponent> PerceptionComp;

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

	UFUNCTION()
	void OnPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

private:
	// Per-tick systems
	void UpdateSkill();
	void UpdateKinematics(float DT);
	void UpdateTerrainInfo(float DT);
	void UpdateDetection(float DT);
	void UpdateThreats(float DT);
	void WriteBlackboard();
	void ResolveControls(float DT);
	void DrawDebugVisuals() const;

	// Detection helpers
	void ScanForHostiles();
	void SetNewTarget(AActor* NewTarget, bool bVisual);
	void LoseTarget(const TCHAR* Reason);
	bool HasLineOfSight(const AActor* Other) const;
	bool IsHostileTeam(const AActor* Other) const;
	AActor* FindNearestHostile(float MaxRangeM) const;

	// Threat helpers
	void ScanMissiles(float ElapsedSec);
	void ScanGunThreat();
	static bool IsRadarMissileClass(const UClass* Class);

	// Steering helpers
	void ComputeSteerCommands(const FVector& Point, float PullScale, bool bForceWingsLevel, float DT,
							  float& OutPitch, float& OutRoll, float& OutYaw);
	FVector GetFlatForward() const;
	float GetSpeedFraction() const;
	/** Land/sea surface Z (cm) under a point. Uses the AI pawn's probe (terrain + sea level). */
	bool ProbeFloor(const FVector& WorldLoc, float& OutFloorZ, bool& bOutFromTerrain) const;

	// ── State ───────────────────────────────────────────────────────────────
	EAIFlightState CurrentFlightState = EAIFlightState::Patrol;
	FRandomStream Rng;

	// Skill-derived
	float ReactionTimeSec = 0.575f;
	float AimErrorDeg = 2.3f;
	float MaxPullScale = 0.9f;

	// Kinematics
	FVector PrevOwnLocation = FVector::ZeroVector;
	FVector OwnVelocityCMS = FVector::ZeroVector;
	bool bHasPrevOwnLocation = false;

	// Detection
	TWeakObjectPtr<AActor> CurrentTarget;
	float DetectionTimer = 0.f;
	float TargetLastSeenTime = -1000.f;		// last VISUAL contact
	float TargetLastContactTime = -1000.f;	// last contact of any kind (memory)
	FVector LastKnownTargetLocation = FVector::ZeroVector;
	FVector PrevTargetLocation = FVector::ZeroVector;
	FVector TargetVelocityCMS = FVector::ZeroVector;
	bool bHasPrevTargetLocation = false;
	bool bTargetVisible = false;

	// Damage (HP polling; no dependency on a damage delegate)
	float LastHP = -1.f;
	float LastDamagedTime = -1000.f;

	// Threat
	EAIThreatType CurrentThreatType = EAIThreatType::None;
	TWeakObjectPtr<AActor> ThreatActor;
	TWeakObjectPtr<AActor> ThreatMissile;
	TWeakObjectPtr<AActor> GunThreatActor;
	TMap<TWeakObjectPtr<AActor>, FVector> MissilePrevPositions;
	FVector ThreatVelocityCMS = FVector::ZeroVector;
	FVector MissileVelocityCMS = FVector::ZeroVector;
	float ThreatTTISec = 0.f;
	float ThreatRangeM = 0.f;
	float MissileFirstSeenTime = -1000.f;
	float LastThreatScanTime = -1000.f;
	float ThreatScanTimer = 0.f;
	float ThreatClearTimer = 0.f;
	float EvadeCooldownTimer = 0.f;
	float LastCountermeasureTime = -1000.f;
	bool bThreatIsRadarMissile = false;
	bool bUnderAttack = false;

	// Terrain
	float TerrainTimer = 0.f;
	float CurrentAGLM = 0.f;
	float GroundZ = 0.f;
	float GroundDangerHoldSec = 0.f;
	bool bGroundKnown = false;
	bool bGroundDanger = false;
	bool bGroundFromTerrain = false;
	float SteerPointFloorZ = 0.f;
	bool bSteerPointFloorKnown = false;

	// Intent + steering memory
	FAIControlIntent CurrentIntent;
	float PrevPitch = 0.f;
	float PrevRoll = 0.f;
	float PrevYaw = 0.f;
	float PrevRollErr = 0.f;
	bool bHasPrevRollErr = false;
	bool bRearCommitted = false;
	int32 CommittedSide = 1;
	int32 LastTurnSide = 1;
	FVector DebugSteerPoint = FVector::ZeroVector;

	// Blackboard key availability (validated once)
	bool bKeysValidated = false;
	bool bHasKeyTarget = false;
	bool bHasKeyTargetLocation = false;
	bool bHasKeyUnderAttack = false;
	bool bHasKeyThreatLevel = false;

	FString DebugStateText;
};