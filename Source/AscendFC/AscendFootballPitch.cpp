#include "AscendFootballPitch.h"
#include "AscendBall.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace { constexpr float CmPerM = 100.0f; }

AAscendFootballPitch::AAscendFootballPitch()
{
    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); SetRootComponent(Root);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    Ground = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PitchSurface")); Ground->SetupAttachment(Root);
    if (PlaneMesh.Succeeded()) Ground->SetStaticMesh(PlaneMesh.Object);
    Ground->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); Ground->SetCollisionProfileName(TEXT("BlockAll"));
    Markings = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PitchMarkings")); Markings->SetupAttachment(Root); Markings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BoundaryAndGoalCollision = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SolidBoundariesAndGoalNet")); BoundaryAndGoalCollision->SetupAttachment(Root); BoundaryAndGoalCollision->SetCollisionProfileName(TEXT("BlockAll"));
    BoundaryAndGoalCollision->SetNotifyRigidBodyCollision(true);
    GoalFrame = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("GoalPostsAndCrossbars")); GoalFrame->SetupAttachment(Root); GoalFrame->SetCollisionProfileName(TEXT("BlockAll"));
    if (CubeMesh.Succeeded()) { Markings->SetStaticMesh(CubeMesh.Object); BoundaryAndGoalCollision->SetStaticMesh(CubeMesh.Object); GoalFrame->SetStaticMesh(CubeMesh.Object); }
    auto MakeZone = [this](const TCHAR* Name) { UBoxComponent* Box=CreateDefaultSubobject<UBoxComponent>(Name); Box->SetupAttachment(Root); Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly); Box->SetCollisionResponseToAllChannels(ECR_Ignore); Box->SetCollisionResponseToChannel(ECC_PhysicsBody,ECR_Overlap); Box->SetCollisionResponseToChannel(ECC_Pawn,ECR_Overlap); Box->SetGenerateOverlapEvents(true); return Box; };
    NegativeGoalZone=MakeZone(TEXT("NegativeGoalZone")); PositiveGoalZone=MakeZone(TEXT("PositiveGoalZone")); OutOfBoundsZone=MakeZone(TEXT("OutOfBoundsZone"));
    NegativeGoalZone->OnComponentBeginOverlap.AddDynamic(this,&AAscendFootballPitch::HandleNegativeGoal);
    PositiveGoalZone->OnComponentBeginOverlap.AddDynamic(this,&AAscendFootballPitch::HandlePositiveGoal);
    OutOfBoundsZone->OnComponentBeginOverlap.AddDynamic(this,&AAscendFootballPitch::HandleOut);
    OtherOutOfBoundsZone=MakeZone(TEXT("OtherOutOfBoundsZone"));
    OtherOutOfBoundsZone->OnComponentBeginOverlap.AddDynamic(this,&AAscendFootballPitch::HandleOut);
    BoundaryAndGoalCollision->OnComponentHit.AddDynamic(this,&AAscendFootballPitch::HandleBoundaryHit);
    PrimaryActorTick.bCanEverTick=false;
}

void AAscendFootballPitch::OnConstruction(const FTransform& Transform) { Super::OnConstruction(Transform); BuildPitch(); }
void AAscendFootballPitch::AddMarking(FVector C,FVector S,float Yaw){Markings->AddInstance(FTransform(FRotator(0,Yaw,0),C,S/CmPerM));}
void AAscendFootballPitch::AddBarrier(FVector C,FVector S){BoundaryAndGoalCollision->AddInstance(FTransform(FRotator::ZeroRotator,C,S/CmPerM));}
void AAscendFootballPitch::AddGoalFrame(FVector C,FVector S){GoalFrame->AddInstance(FTransform(FRotator::ZeroRotator,C,S/CmPerM));}
void AAscendFootballPitch::AddLineBetween(FVector A,FVector B,float T){const FVector D=B-A;AddMarking((A+B)*0.5f,FVector(D.Size(),T,6),FMath::RadiansToDegrees(FMath::Atan2(D.Y,D.X)));}

void AAscendFootballPitch::BuildPitch()
{
    Markings->ClearInstances(); BoundaryAndGoalCollision->ClearInstances(); GoalFrame->ClearInstances();
    const float L=LengthMeters*CmPerM, W=WidthMeters*CmPerM, X=L*0.5f, Y=W*0.5f, Z=6;
    Ground->SetRelativeLocation(FVector(0,0,-8)); Ground->SetRelativeScale3D(FVector(LengthMeters,WidthMeters,1));
    auto Line=[this,Z](FVector A,FVector B){A.Z=Z;B.Z=Z;AddLineBetween(A,B,10);};
    Line({-X,-Y,0},{X,-Y,0});Line({-X,Y,0},{X,Y,0});Line({-X,-Y,0},{-X,Y,0});Line({X,-Y,0},{X,Y,0});Line({0,-Y,0},{0,Y,0});
    const float BoxHalfW=2015, BoxDepth=1650, GoalHalf=366, GoalDepth=200;
    for(float Sign:{-1.0f,1.0f}){const float GX=Sign*(X-BoxDepth);Line({GX,-BoxHalfW,0},{GX,BoxHalfW,0});Line({Sign*X,-BoxHalfW,0},{GX,-BoxHalfW,0});Line({Sign*X,BoxHalfW,0},{GX,BoxHalfW,0});}
    for(int i=0;i<48;i++){float A=2*PI*i/48,B=2*PI*(i+1)/48;Line({std::cos(A)*915,std::sin(A)*915,0},{std::cos(B)*915,std::sin(B)*915,0});}
    const float WallH=250, WallT=45;
    AddBarrier({0,-Y-WallT/2,WallH/2},{L,WallT,WallH});AddBarrier({0,Y+WallT/2,WallH/2},{L,WallT,WallH});
    for(float S:{-1.0f,1.0f}){
        const float GX=S*X, BackX=S*(X+GoalDepth), NetH=255, NetT=18;
        const float WingCenter=(Y+GoalHalf)/2;
        AddBarrier({GX,-WingCenter,WallH/2},{WallT,Y-GoalHalf,WallH});AddBarrier({GX,WingCenter,WallH/2},{WallT,Y-GoalHalf,WallH});
        AddBarrier({BackX,0,NetH/2},{NetT,GoalHalf*2,NetH});
        AddBarrier({(GX+BackX)/2,-GoalHalf,NetH/2},{GoalDepth,NetT,NetH});AddBarrier({(GX+BackX)/2,GoalHalf,NetH/2},{GoalDepth,NetT,NetH});
        AddBarrier({(GX+BackX)/2,0,NetH},{GoalDepth,GoalHalf*2,NetT});
        AddGoalFrame({GX,-GoalHalf,122},{12,12,244});AddGoalFrame({GX,GoalHalf,122},{12,12,244});AddGoalFrame({GX,0,244},{12,GoalHalf*2,12});
    }
    NegativeGoalZone->SetRelativeLocation(FVector(-X-GoalDepth/2,0,120)); NegativeGoalZone->SetBoxExtent(FVector(GoalDepth/2,GoalHalf-15,115));
    PositiveGoalZone->SetRelativeLocation(FVector(X+GoalDepth/2,0,120)); PositiveGoalZone->SetBoxExtent(FVector(GoalDepth/2,GoalHalf-15,115));
    OutOfBoundsZone->SetRelativeLocation(FVector(0,Y+120,100));OutOfBoundsZone->SetBoxExtent(FVector(X,100,220));
    OutOfBoundsZone->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    OtherOutOfBoundsZone->SetRelativeLocation(FVector(0,-Y-120,100));
    OtherOutOfBoundsZone->SetBoxExtent(FVector(X,100,220));
    OtherOutOfBoundsZone->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
}
void AAscendFootballPitch::HandleGoal(AActor* A,EAscendGoalEnd E){if(A&&(A->ActorHasTag(TEXT("Ball"))||A->FindComponentByClass<UPrimitiveComponent>()&&A->FindComponentByClass<UPrimitiveComponent>()->IsSimulatingPhysics())){if(AAscendBall* Ball=Cast<AAscendBall>(A))if(Ball->IsDribbled())Ball->EndDribble();OnGoalScored.Broadcast(A,E);}}
void AAscendFootballPitch::HandleNegativeGoal(UPrimitiveComponent*,AActor*A,UPrimitiveComponent*,int32,bool,const FHitResult&){HandleGoal(A,EAscendGoalEnd::NegativeX);}
void AAscendFootballPitch::HandlePositiveGoal(UPrimitiveComponent*,AActor*A,UPrimitiveComponent*,int32,bool,const FHitResult&){HandleGoal(A,EAscendGoalEnd::PositiveX);}
void AAscendFootballPitch::HandleOut(UPrimitiveComponent*,AActor*A,UPrimitiveComponent*,int32,bool,const FHitResult&){if(A&&A->ActorHasTag(TEXT("Ball"))){if(AAscendBall* Ball=Cast<AAscendBall>(A))if(Ball->IsDribbled())Ball->EndDribble();OnOutOfBounds.Broadcast(A);}}
void AAscendFootballPitch::HandleBoundaryHit(UPrimitiveComponent*,AActor*A,UPrimitiveComponent*,FVector,const FHitResult&){if(A&&A->ActorHasTag(TEXT("Ball"))){if(AAscendBall* Ball=Cast<AAscendBall>(A))if(Ball->IsDribbled())Ball->EndDribble();OnOutOfBounds.Broadcast(A);}}
