// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Weapons/AircraftBullet.h"
#include "Aircraft/AircraftPawnBase.h"
#include "Components/SphereComponent.h"

AAircraftBullet::AAircraftBullet()
{
	PrimaryActorTick.bCanEverTick = true;

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	CollisionSphere->SetSphereRadius(10.f);
	
	// OPTIMIZATION: only check overlaps with Pawn channel, ignore everything else
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	
	// Disable visible/CPU-expensive features bullets don't need
	CollisionSphere->SetGenerateOverlapEvents(true);
	CollisionSphere->bReturnMaterialOnMove = false;
	CollisionSphere->SetCanEverAffectNavigation(false);
	
	SetRootComponent(CollisionSphere);
	CollisionSphere->OnComponentBeginOverlap.AddDynamic(this, &AAircraftBullet::OnOverlap);

	InitialLifeSpan = 3.f;
}

void AAircraftBullet::BeginPlay()
{
	Super::BeginPlay();
	SpawnTime = GetWorld()->GetTimeSeconds();
}

void AAircraftBullet::Launch(const FVector& InVelocity)
{
	if (SpreadAngle > 0.f)
	{
		const FRotator SpreadRot(
			FMath::RandRange(-SpreadAngle, SpreadAngle),
			FMath::RandRange(-SpreadAngle, SpreadAngle),
			0.f);
		Velocity = SpreadRot.RotateVector(InVelocity);
	}
	else
	{
		Velocity = InVelocity;
	}
}

void AAircraftBullet::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Apply gravity to velocity (bullet drop)
	Velocity.Z -= BulletGravity * DeltaTime;

	SetActorLocation(GetActorLocation() + Velocity * DeltaTime, true);
	SetActorRotation(Velocity.Rotation());

	if (GetWorld()->GetTimeSeconds() - SpawnTime > LifetimeSeconds)
	{
		Destroy();
	}
}

void AAircraftBullet::OnOverlap(UPrimitiveComponent* Overlapped, AActor* Other,
	UPrimitiveComponent* OtherComp, int32 OtherIndex, bool bFromSweep, const FHitResult& Hit)
{
	if (!Other || Other == GetOwner() || Other == GetInstigator()) return;

	// Apply damage if it's an aircraft
	if (AAircraftPawnBase* TargetPawn = Cast<AAircraftPawnBase>(Other))
	{
		TargetPawn->ApplyDamage(Damage, GetInstigator());
	}

	// TODO: Spawn spark/hit FX here

	Destroy();
}
