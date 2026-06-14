// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AircraftBullet.generated.h"

class USphereComponent;

UCLASS()
class FLYINGCOMBAT_API AAircraftBullet : public AActor
{
	GENERATED_BODY()

public:
	AAircraftBullet();
	virtual void Tick(float DeltaTime) override;

	void Launch(const FVector& InVelocity);

	UPROPERTY(EditAnywhere, Category = "Bullet")
	int32 Damage = 5;

	UPROPERTY(EditAnywhere, Category = "Bullet")
	float LifetimeSeconds = 2.f;

	/** Bullet drop gravity in cm/s² (981 = realistic, 500 = arcade-light) */
	UPROPERTY(EditAnywhere, Category = "Bullet")
	float BulletGravity = 981.f;

	/** Random spread cone half-angle in degrees (0 = perfect aim) */
	UPROPERTY(EditAnywhere, Category = "Bullet")
	float SpreadAngle = 0.3f;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* Overlapped, AActor* Other, UPrimitiveComponent* OtherComp,
		int32 OtherIndex, bool bFromSweep, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> CollisionSphere;

	FVector Velocity;
	float SpawnTime = 0.f;
};
