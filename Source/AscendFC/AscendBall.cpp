#include "AscendBall.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"

AAscendBall::AAscendBall()
{
    PrimaryActorTick.bCanEverTick=true; Tags.Add(TEXT("Ball"));
    Collision=CreateDefaultSubobject<USphereComponent>(TEXT("BallCollision"));SetRootComponent(Collision);Collision->InitSphereRadius(11);Collision->SetCollisionProfileName(TEXT("PhysicsActor"));Collision->SetSimulatePhysics(true);Collision->SetNotifyRigidBodyCollision(true);Collision->BodyInstance.bUseCCD=true;Collision->SetLinearDamping(0.12f);Collision->SetAngularDamping(0.12f);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    BallMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BallMesh"));BallMesh->SetupAttachment(Collision);if(Sphere.Succeeded())BallMesh->SetStaticMesh(Sphere.Object);BallMesh->SetRelativeScale3D(FVector(.11f));BallMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
void AAscendBall::BeginPlay(){Super::BeginPlay();Collision->SetMassOverrideInKg(NAME_None,0.43f,true);}
void AAscendBall::BeginDribble(ACharacter* Player)
{
    if(!Player||DribblingPlayer.IsValid())return;
    DribblingPlayer=Player;TimeSinceTouch=0;TouchCooldown=0;
    Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    AddTickPrerequisiteComponent(Player->GetMesh());
}
void AAscendBall::EndDribble()
{
    if(ACharacter* Player=DribblingPlayer.Get())RemoveTickPrerequisiteComponent(Player->GetMesh());
    DribblingPlayer.Reset();Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
}
void AAscendBall::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ACharacter* Player=DribblingPlayer.Get();if(!Player)return;
    TimeSinceTouch+=DeltaSeconds;TouchCooldown=FMath::Max(0.f,TouchCooldown-DeltaSeconds);
    const FVector BallPos=GetActorLocation(),PlayerPos=Player->GetActorLocation();
    const FVector Forward=Player->GetActorForwardVector().GetSafeNormal2D();
    const FVector Offset=BallPos-PlayerPos;
    if(Offset.Size2D()>230.f||FVector::DotProduct(Offset,Forward)<-90.f||TimeSinceTouch>1.1f){EndDribble();return;}
    USkeletalMeshComponent* Mesh=Player->GetMesh();if(!Mesh||TouchCooldown>0)return;
    const FVector Left=Mesh->GetSocketLocation(TEXT("ball_l")),Right=Mesh->GetSocketLocation(TEXT("ball_r"));
    const FVector Foot=FVector::DistSquared(Left,BallPos)<FVector::DistSquared(Right,BallPos)?Left:Right;
    // A small contact allowance compensates for the shoe and discrete physics steps.
    if(FVector::DistSquared(Foot,BallPos)>FMath::Square(42.f))return;
    const FVector PlayerVel=Player->GetVelocity();const float Speed=PlayerVel.Size2D();
    if(Speed<25.f){TimeSinceTouch=0;return;}
    const FVector Target=PlayerPos+Forward*(65.f+Speed*0.06f);
    FVector Correction=Target-BallPos;Correction.Z=0;
    FVector Desired=FVector(PlayerVel.X,PlayerVel.Y,0)+Forward*(45.f+Speed*0.12f)+Correction*2.f;
    Desired=Desired.GetClampedToMaxSize(1000.f);
    const FVector Current=Collision->GetPhysicsLinearVelocity();
    FVector Change=Desired-FVector(Current.X,Current.Y,0);Change=Change.GetClampedToMaxSize(600.f);
    Change.Z=FMath::Clamp((Foot.Z-BallPos.Z)*1.5f,0.f,25.f);
    Collision->AddImpulse(Change,NAME_None,true);
    TimeSinceTouch=0;TouchCooldown=FMath::Lerp(0.38f,0.20f,FMath::Clamp(Speed/650.f,0.f,1.f));
}
