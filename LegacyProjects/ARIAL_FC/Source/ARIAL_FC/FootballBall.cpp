#include "FootballBall.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "UObject/ConstructorHelpers.h"

AFootballBall::AFootballBall()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;

    constexpr float BallRadius = 11.3f;
    Body = CreateDefaultSubobject<USphereComponent>(TEXT("PhysicsSphere"));
    SetRootComponent(Body);
    Body->InitSphereRadius(BallRadius);
    Body->SetCollisionProfileName(TEXT("PhysicsActor"));
    // The player's capsule handles locomotion and leaves ball contacts to the animated shoes.
    Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    Body->BodyInstance.bUseCCD = true;
    Body->SetLinearDamping(0.07f);
    Body->SetAngularDamping(0.15f);
    Body->SetSimulatePhysics(true);

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BallMesh"));
    Mesh->SetupAttachment(Body);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetRelativeScale3D(FVector(BallRadius / 50.0f));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Mesh->SetStaticMesh(Sphere.Object);
}

void AFootballBall::BeginPlay()
{
    Super::BeginPlay();
    SpawnTransform = GetActorTransform();

    UPhysicalMaterial* Rubber = NewObject<UPhysicalMaterial>(this);
    Rubber->Friction = 0.58f;
    Rubber->Restitution = 0.38f;
    Body->SetPhysMaterialOverride(Rubber);
    Body->SetMassOverrideInKg(NAME_None, 0.43f);
}

void AFootballBall::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const FVector Velocity = GetBallVelocity();
    const FVector Center = GetActorLocation();
    const FVector Bottom = Center - FVector(0.0, 0.0, GetRadius() + 4.0f);
    FHitResult Ground;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FootballGround), false, this);
    bOnGround = FMath::Abs(Velocity.Z) < 45.0f && GetWorld()->LineTraceSingleByObjectType(
        Ground, Center, Bottom, FCollisionObjectQueryParams(ECC_WorldStatic), Query);
    if (bOnGround && Velocity.SizeSquared2D() > 4.0f)
    {
        Body->AddForce(-FVector(Velocity.X, Velocity.Y, 0.0) * RollingResistance, NAME_None, true);
    }
}

FVector AFootballBall::GetBallVelocity() const
{
    return Body->GetPhysicsLinearVelocity();
}

float AFootballBall::GetRadius() const
{
    return Body->GetScaledSphereRadius();
}

void AFootballBall::Tap(const FVector& Direction, float Speed, const FVector& ContactPoint)
{
    const FVector Velocity = GetBallVelocity();
    const FVector TargetVelocity = Direction * Speed;
    const FVector Change = TargetVelocity - FVector(Velocity.X, Velocity.Y, 0.0);
    const FVector Lever = (ContactPoint - GetActorLocation()).GetClampedToMaxSize(GetRadius());
    Body->AddImpulseAtLocation(Change * Body->GetMass(), GetActorLocation() + Lever * 0.35);
}

void AFootballBall::GuideRoll(const FVector& TargetVelocity, float MaxAcceleration)
{
    const FVector Velocity = GetBallVelocity();
    const FVector Correction = (TargetVelocity - FVector(Velocity.X, Velocity.Y, 0.0)) * 12.0;
    Body->AddForce(Correction.GetClampedToMaxSize(MaxAcceleration), NAME_None, true);
}

void AFootballBall::ApplyNetResistance(const FVector& Velocity, float AngularRetention)
{
    Body->SetPhysicsLinearVelocity(Velocity);
    Body->SetPhysicsAngularVelocityInRadians(Body->GetPhysicsAngularVelocityInRadians() * AngularRetention);
}

void AFootballBall::SettleRoll()
{
    if (Body->IsAnyRigidBodyAwake())
    {
        Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
        Body->PutRigidBodyToSleep();
    }
}

void AFootballBall::ResetBall()
{
    SetActorTransform(SpawnTransform, false, nullptr, ETeleportType::ResetPhysics);
    Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
    Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
}
