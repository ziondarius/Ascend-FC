#include "AscendBall.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"

AAscendBall::AAscendBall()
{
    PrimaryActorTick.bCanEverTick=true; Tags.Add(TEXT("Ball"));
    Collision=CreateDefaultSubobject<USphereComponent>(TEXT("BallCollision"));SetRootComponent(Collision);Collision->InitSphereRadius(22);Collision->SetCollisionProfileName(TEXT("PhysicsActor"));Collision->SetSimulatePhysics(true);Collision->SetNotifyRigidBodyCollision(true);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    BallMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BallMesh"));BallMesh->SetupAttachment(Collision);if(Sphere.Succeeded())BallMesh->SetStaticMesh(Sphere.Object);BallMesh->SetRelativeScale3D(FVector(.22f));BallMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
void AAscendBall::BeginDribble(ACharacter* Player){if(!Player)return;DribblingPlayer=Player;Collision->SetSimulatePhysics(false);Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);Collision->SetCollisionResponseToAllChannels(ECR_Ignore);AttachToActor(Player,FAttachmentTransformRules::SnapToTargetNotIncludingScale);SetActorRelativeLocation(FVector(115,0,-65));}
void AAscendBall::Tick(float DeltaSeconds){Super::Tick(DeltaSeconds);if(!DribblingPlayer.IsValid()){SetActorTickEnabled(false);}}
