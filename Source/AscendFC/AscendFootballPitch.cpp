#include "AscendFootballPitch.h"
#include "AscendBall.h"
#include "AscendPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float CmPerM=100.f;
    constexpr float GoalHalf=366.f, GoalDepth=200.f, CrossbarHeight=244.f;
}

AAscendFootballPitch::AAscendFootballPitch()
{
    Root=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));SetRootComponent(Root);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial_Inst.BasicShapeMaterial_Inst"));
    if(Material.Succeeded())ShapeMaterial=Material.Object;
    Ground=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PitchSurface"));Ground->SetupAttachment(Root);
    if(PlaneMesh.Succeeded())Ground->SetStaticMesh(PlaneMesh.Object);
    Ground->SetCollisionProfileName(TEXT("BlockAll"));
    Markings=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PitchMarkings"));Markings->SetupAttachment(Root);
    Markings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BoundaryAndGoalCollision=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SolidBoundariesAndGoalNet"));
    BoundaryAndGoalCollision->SetupAttachment(Root);BoundaryAndGoalCollision->SetCollisionProfileName(TEXT("BlockAll"));
    GoalFrame=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("GoalPostsAndCrossbars"));
    GoalFrame->SetupAttachment(Root);GoalFrame->SetCollisionProfileName(TEXT("BlockAll"));
    if(CubeMesh.Succeeded())
    {
        Markings->SetStaticMesh(CubeMesh.Object);BoundaryAndGoalCollision->SetStaticMesh(CubeMesh.Object);
        GoalFrame->SetStaticMesh(CubeMesh.Object);
    }
    auto MakeZone=[this](const TCHAR* Name)
    {
        UBoxComponent* Box=CreateDefaultSubobject<UBoxComponent>(Name);Box->SetupAttachment(Root);
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->SetCollisionResponseToChannel(ECC_PhysicsBody,ECR_Overlap);
        Box->SetCollisionResponseToChannel(ECC_Pawn,ECR_Overlap);Box->SetGenerateOverlapEvents(true);
        return Box;
    };
    NegativeGoalZone=MakeZone(TEXT("NegativeGoalZone"));PositiveGoalZone=MakeZone(TEXT("PositiveGoalZone"));
    OutOfBoundsZone=MakeZone(TEXT("OutOfBoundsZone"));OtherOutOfBoundsZone=MakeZone(TEXT("OtherOutOfBoundsZone"));
    NegativeEndZone=MakeZone(TEXT("NegativeEndZone"));PositiveEndZone=MakeZone(TEXT("PositiveEndZone"));
    PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PostPhysics;
}

void AAscendFootballPitch::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);BuildPitch();
}
void AAscendFootballPitch::AddMarking(FVector C,FVector S,float Yaw)
{
    Markings->AddInstance(FTransform(FRotator(0,Yaw,0),C,S/CmPerM));
}
void AAscendFootballPitch::AddBarrier(FVector C,FVector S)
{
    BoundaryAndGoalCollision->AddInstance(FTransform(FRotator::ZeroRotator,C,S/CmPerM));
}
void AAscendFootballPitch::AddGoalFrame(FVector C,FVector S)
{
    GoalFrame->AddInstance(FTransform(FRotator::ZeroRotator,C,S/CmPerM));
}
void AAscendFootballPitch::AddLineBetween(FVector A,FVector B,float T)
{
    const FVector D=B-A;
    AddMarking((A+B)*0.5f,FVector(D.Size(),T,2),FMath::RadiansToDegrees(FMath::Atan2(D.Y,D.X)));
}

void AAscendFootballPitch::BuildPitch()
{
    Markings->ClearInstances();BoundaryAndGoalCollision->ClearInstances();GoalFrame->ClearInstances();
    const float L=LengthMeters*CmPerM,W=WidthMeters*CmPerM,X=L*0.5f,Y=W*0.5f;
    const float Runoff=FMath::Max(300.f,RunoffMeters*CmPerM);
    Ground->SetRelativeLocation(FVector(0,0,-8));
    Ground->SetRelativeScale3D(FVector((L+2*Runoff)/CmPerM,(W+2*Runoff)/CmPerM,1));
    if(ShapeMaterial)
    {
        auto Color=[this](FLinearColor C)
        {
            UMaterialInstanceDynamic* M=UMaterialInstanceDynamic::Create(ShapeMaterial,this);
            M->SetVectorParameterValue(TEXT("Color"),C);M->SetScalarParameterValue(TEXT("Roughness"),0.85f);
            return M;
        };
        Ground->SetMaterial(0,Color(FLinearColor(0.055f,0.27f,0.075f)));
        Markings->SetMaterial(0,Color(FLinearColor(0.95f,0.95f,0.90f)));
    }
    auto Line=[this](FVector A,FVector B)
    {
        A.Z=-5.f;B.Z=-5.f;AddLineBetween(A,B,12.f);
    };
    Line({-X,-Y,0},{X,-Y,0});Line({-X,Y,0},{X,Y,0});
    Line({-X,-Y,0},{-X,Y,0});Line({X,-Y,0},{X,Y,0});Line({0,-Y,0},{0,Y,0});
    const float BoxHalfW=2015.f,BoxDepth=1650.f;
    for(float Sign:{-1.f,1.f})
    {
        const float GX=Sign*(X-BoxDepth);
        Line({GX,-BoxHalfW,0},{GX,BoxHalfW,0});
        Line({Sign*X,-BoxHalfW,0},{GX,-BoxHalfW,0});Line({Sign*X,BoxHalfW,0},{GX,BoxHalfW,0});
    }
    for(int32 I=0;I<64;++I)
    {
        const float A=2*PI*I/64,B=2*PI*(I+1)/64;
        Line({FMath::Cos(A)*915,FMath::Sin(A)*915,0},{FMath::Cos(B)*915,FMath::Sin(B)*915,0});
    }
    // Solid perimeter sits outside the painted lines, with a usable runoff strip.
    const float WallH=250.f,WallT=45.f,OuterX=X+Runoff,OuterY=Y+Runoff;
    for(float S:{-1.f,1.f})
    {
        AddBarrier({0,S*(OuterY+WallT/2),WallH/2-8},{2*OuterX+2*WallT,WallT,WallH});
        AddBarrier({S*(OuterX+WallT/2),0,WallH/2-8},{WallT,2*OuterY,WallH});
        const float GX=S*X,BackX=S*(X+GoalDepth),NetH=255.f,NetT=18.f;
        AddBarrier({BackX,0,NetH/2-8},{NetT,GoalHalf*2,NetH});
        AddBarrier({(GX+BackX)/2,-GoalHalf,NetH/2-8},{GoalDepth,NetT,NetH});
        AddBarrier({(GX+BackX)/2,GoalHalf,NetH/2-8},{GoalDepth,NetT,NetH});
        AddBarrier({(GX+BackX)/2,0,NetH-8},{GoalDepth,GoalHalf*2,NetT});
        AddGoalFrame({GX,-GoalHalf,116},{12,12,244});AddGoalFrame({GX,GoalHalf,116},{12,12,244});
        AddGoalFrame({GX,0,CrossbarHeight-8},{12,GoalHalf*2,12});
    }
    auto Zone=[](UBoxComponent* Box,FVector Center,FVector Extent)
    {
        Box->SetRelativeLocation(Center);Box->SetBoxExtent(Extent);
    };
    // These volumes cover the runoff on all four sides, including the corners.
    const float H=1200.f;
    Zone(OutOfBoundsZone,{0,Y+Runoff/2,H-10},{OuterX+WallT,Runoff/2+WallT,H});
    Zone(OtherOutOfBoundsZone,{0,-Y-Runoff/2,H-10},{OuterX+WallT,Runoff/2+WallT,H});
    Zone(NegativeEndZone,{-X-Runoff/2,0,H-10},{Runoff/2+WallT,OuterY+WallT,H});
    Zone(PositiveEndZone,{X+Runoff/2,0,H-10},{Runoff/2+WallT,OuterY+WallT,H});
    Zone(NegativeGoalZone,{-X-GoalDepth/2,0,116},{GoalDepth/2,GoalHalf-12,124});
    Zone(PositiveGoalZone,{X+GoalDepth/2,0,116},{GoalDepth/2,GoalHalf-12,124});
}

void AAscendFootballPitch::ResetBall(AAscendBall* Ball)
{
    if(!IsValid(Ball))return;
    const FVector Center=GetActorTransform().TransformPosition(FVector(0,0,-8.f+AAscendBall::Radius+2.f));
    Ball->ResetToLocation(Center);
}

void AAscendFootballPitch::ResetMatchBall(AActor* Player)
{
    if(AAscendPlayerCharacter* Character=Cast<AAscendPlayerCharacter>(Player))
    {
        if(AAscendBall* Ball=Character->GetDribbledBall()){ResetBall(Ball);return;}
    }
    // The prototype has one match ball even when the player has lost possession.
    TActorIterator<AAscendBall> It(GetWorld());
    if(It)ResetBall(*It);
}

void AAscendFootballPitch::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!GetWorld()||!GetWorld()->IsGameWorld())return;
    TArray<AActor*> Candidates;
    TSet<AActor*> Unique;
    for(UBoxComponent* Zone:{OutOfBoundsZone.Get(),OtherOutOfBoundsZone.Get(),NegativeEndZone.Get(),PositiveEndZone.Get()})
    {
        Candidates.Reset();Zone->GetOverlappingActors(Candidates);
        for(AActor* Actor:Candidates)if(IsValid(Actor))Unique.Add(Actor);
    }
    TSet<TWeakObjectPtr<AActor>> StillOutside;
    const float X=LengthMeters*CmPerM/2,Y=WidthMeters*CmPerM/2;
    for(AActor* Actor:Unique)
    {
        if(!IsValid(Actor))continue;
        const FVector P=GetActorTransform().InverseTransformPosition(Actor->GetActorLocation());
        if(AAscendBall* Ball=Cast<AAscendBall>(Actor))
        {
            // The entire ball must cross the line. A goal takes priority over out.
            const float R=AAscendBall::Radius;
            if(FMath::Abs(P.X)>X+R && FMath::Abs(P.Y)+R<GoalHalf-6.f && P.Z+R<CrossbarHeight-14.f)
            {
                const EAscendGoalEnd End=P.X<0?EAscendGoalEnd::NegativeX:EAscendGoalEnd::PositiveX;
                ResetBall(Ball);OnGoalScored.Broadcast(Ball,End);
            }
            else if(FMath::Abs(P.X)>X+R || FMath::Abs(P.Y)>Y+R)
            {
                ResetBall(Ball);OnOutOfBounds.Broadcast(Ball);
            }
        }
        else if(Actor->IsA<APawn>() && (FMath::Abs(P.X)>X || FMath::Abs(P.Y)>Y))
        {
            StillOutside.Add(Actor);
            if(!OutsidePlayers.Contains(Actor))
            {
                ResetMatchBall(Actor);OnOutOfBounds.Broadcast(Actor);
            }
        }
    }
    OutsidePlayers=MoveTemp(StillOutside);
}
