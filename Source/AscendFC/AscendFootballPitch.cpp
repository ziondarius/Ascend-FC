#include "AscendFootballPitch.h"
#include "AscendBall.h"
#include "AscendGoalNet.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/SphereComponent.h"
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
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Grass(TEXT("/Game/Pitch/M_MatchTurf.M_MatchTurf"));
    TurfMaterial=Grass.Object;
    Turf=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Ryegrass"));
    Turf->SetupAttachment(Root);
    Turf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PositiveNet=CreateDefaultSubobject<UAscendGoalNet>(TEXT("PositiveNet"));
    NegativeNet=CreateDefaultSubobject<UAscendGoalNet>(TEXT("NegativeNet"));
    PositiveNet->SetupAttachment(Root);
    NegativeNet->SetupAttachment(Root);
    PlayerBarriers=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("NetPawnBarriers"));
    PlayerBarriers->SetupAttachment(Root);
    PlayerBarriers->SetVisibility(false);
    PlayerBarriers->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    PlayerBarriers->SetCollisionResponseToAllChannels(ECR_Ignore);
    PlayerBarriers->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
#if !UE_BUILD_SHIPPING
    CreateDefaultSubobject<UCameraComponent>(TEXT("NetCamera"))->SetupAttachment(Root);
#endif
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
        PlayerBarriers->SetStaticMesh(CubeMesh.Object);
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
    // M_MatchTurf paints its lines in local units of 500 cm on a 105 x 68 m field.
    // Keep the original collision plane and fit the shader's field to the playable area.
    Ground->SetVisibility(!TurfMaterial);
    Markings->SetVisibility(!TurfMaterial);
    if(TurfMaterial)
    {
        const FVector Scale(500.0*L/10500.0,500.0*W/6800.0,1);
        const double U=(X+Runoff)/Scale.X, V=(Y+Runoff)/Scale.Y;
        Turf->SetRelativeScale3D(Scale);
        Turf->SetRelativeLocation(FVector(0,0,-8));
        TArray<FVector> Normals;
        Normals.Init(FVector::UpVector,4);
        Turf->CreateMeshSection_LinearColor(0,{{-U,-V,0},{U,-V,0},{U,V,0},{-U,V,0}},
            {0,2,1,0,3,2},Normals,{{0,0},{1,0},{1,1},{0,1}},{},{},false);
        Turf->SetMaterial(0,TurfMaterial);
    }
    PlayerBarriers->ClearInstances();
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
        const float GX=S*X;
        UAscendGoalNet* Net=S>0?PositiveNet.Get():NegativeNet.Get();
        Net->SetRelativeLocationAndRotation(FVector(GX,0,-8),FRotator(0,S>0?0:180,0));
        Net->BuildNet(Markings->GetMaterial(0));
        // Pawn-only barriers keep players inside the goal without stopping shots.
        auto Barrier=[this](FVector Center,FVector Size)
        {
            PlayerBarriers->AddInstance(FTransform(FRotator::ZeroRotator,Center,Size/CmPerM));
        };
        Barrier({GX+S*GoalDepth,0,114},{10,GoalHalf*2,244});
        for(float Side:{-1.f,1.f})
            Barrier({GX+S*GoalDepth/2,Side*GoalHalf,114},{GoalDepth,10,244});
        Barrier({GX+S*GoalDepth/2,0,236},{GoalDepth,GoalHalf*2,10});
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
    GoalResetRemaining=0;
    PositiveNet->ResetContact();
    NegativeNet->ResetContact();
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

#if !UE_BUILD_SHIPPING
void AAscendFootballPitch::FireNetShot(APlayerController& Controller,AAscendBall& Ball,float Sign)
{
    const float X=LengthMeters*CmPerM/2;
    UCameraComponent* Camera=FindComponentByClass<UCameraComponent>();
    const FVector Eye(Sign*(X-970),-540,305);
    Camera->SetRelativeLocationAndRotation(Eye,(FVector(Sign*(X+70),0,95)-Eye).Rotation());
    Camera->SetFieldOfView(65);
    if(Controller.GetViewTarget()!=this)PreviousView=Controller.GetViewTarget();
    Controller.SetViewTarget(this);
    ShotRemaining=2.8f;
    GoalResetRemaining=0;
    PositiveNet->ResetContact();
    NegativeNet->ResetContact();
    Ball.ResetToLocation(GetActorTransform().TransformPosition(FVector(Sign*(X-850),0,14)));
    Ball.KickAway(GetActorTransform().TransformVectorNoScale(FVector(Sign*2300,0,460)));
}
#endif

void AAscendFootballPitch::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!GetWorld()||!GetWorld()->IsGameWorld())return;
    if(!MatchBall.IsValid())
    {
        TActorIterator<AAscendBall> It(GetWorld());
        if(It)MatchBall=*It;
    }
    AAscendBall* Current=MatchBall.Get();
#if !UE_BUILD_SHIPPING
    APlayerController* PC=GetWorld()->GetFirstPlayerController();
    if(PC && Current)
    {
        if(PC->WasInputKeyJustPressed(EKeys::N))FireNetShot(*PC,*Current,1);
        else if(PC->WasInputKeyJustPressed(EKeys::B))FireNetShot(*PC,*Current,-1);
        else if(PC->WasInputKeyJustPressed(EKeys::RightMouseButton)
            ||PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))
        {
            const APawn* Player=PC->GetPawn();
            const float PlayerX=Player?GetActorTransform().InverseTransformPosition(Player->GetActorLocation()).X:0.f;
            FireNetShot(*PC,*Current,PlayerX>=0.f?1.f:-1.f);
        }
    }
    if(ShotRemaining>0 && (ShotRemaining-=DeltaSeconds)<=0)
    {
        if(PC && PC->GetViewTarget()==this)PC->SetViewTarget(PreviousView.IsValid()?PreviousView.Get():PC->GetPawn());
        ResetBall(Current);
    }
#endif
    PositiveNet->Advance(Current,DeltaSeconds);
    NegativeNet->Advance(Current,DeltaSeconds);
#if !UE_BUILD_SHIPPING
    if(ShotRemaining>0)return; // Never count debug shots as goals or out-of-bounds events.
#endif
    if(GoalResetRemaining>0)
    {
        GoalResetRemaining-=DeltaSeconds;
        if(GoalResetRemaining<=0)ResetBall(Current);
        return;
    }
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
                if(Ball->IsDribbled())Ball->EndDribble();
                GoalResetRemaining=2.f;
                OnGoalScored.Broadcast(Ball,End);
                return;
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
