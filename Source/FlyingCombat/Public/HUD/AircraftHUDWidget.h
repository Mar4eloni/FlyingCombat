// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Aircraft/AircraftTypes.h"
#include "AircraftHUDWidget.generated.h"

class AAircraftPawn;

/**
 * C++ base for the HUD Widget Blueprint (WBP_AircraftHUD).
 * Exposes BlueprintReadOnly properties that the widget binds to.
 *
 * In the editor: Create WBP_AircraftHUD as Widget Blueprint with THIS class as parent.
 * Bind Text/ProgressBar properties to the UPROPERTY values below.
 */
UCLASS()
class FLYINGCOMBAT_API UAircraftHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Call this each frame from the Pawn's Tick (or a Tick binding in Blueprint) */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void UpdateFromState(const FAircraftState& State, const AAircraftPawn* Pawn);

	/** Returns screen position for cannon lead indicator */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	FVector2D GetCannonLeadPos(const AActor* Target, float BulletSpeedMS = 1050.f) const;

	// ── Display Properties (bind in WBP designer) ──
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Flight")
	float DisplaySpeed = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Flight")
	float DisplayAltitude = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Flight")
	float DisplayGForce = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Flight")
	float DisplayThrottle = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Flight")
	float DisplayAoA = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Status")
	bool bAfterburnerActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Status")
	bool bStalling = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Status")
	bool bHighGActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Weapons")
	bool bMissileWarning = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Weapons")
	int32 ActiveWeaponAmmo = 0;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Weapons")
	FText ActiveWeaponName;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Status")
	bool bCeilingWarning = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Health")
	int32 CurrentHP = 100;

protected:
	virtual void NativeConstruct() override;

	FTimerHandle WarningTimer;
};
