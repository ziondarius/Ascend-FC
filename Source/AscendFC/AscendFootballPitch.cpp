#include "AscendFootballPitch.h"
#include "AscendBall.h"
#include "AscendPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Math/Float16Color.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float CmPerM=100.f;
    constexpr float GoalHalf=366.f, GoalDepth=200.f, CrossbarHeight=244.f;
    constexpr int32 NetTextureColumns=49, NetPanelRows=17, NetTextureRows=4*NetPanelRows;
    const FUpdateTextureRegion2D NetTextureRegion(0,0,0,0,NetTextureColumns,NetTextureRows);
}

AAscendFootballPitch::AAscendFootballPitch()
{
    Root=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));SetRootComponent(Root);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial_Inst.BasicShapeMaterial_Inst"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> TurfMaterial(TEXT("/Game/Pitch/M_MatchTurf.M_MatchTurf"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ModernFrame(TEXT("/Game/Goal/FootballGoa_Modern_Fbx_Bar.FootballGoa_Modern_Fbx_Bar"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ModernSupports(TEXT("/Game/Goal/FootballGoa_Modern_Fbx_Case.FootballGoa_Modern_Fbx_Case"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ModernNet(TEXT("/Game/Goal/FootballGoa_Modern_Fbx_Net.FootballGoa_Modern_Fbx_Net"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FrameMaterial(TEXT("/Game/Goal/M_ModernFrame.M_ModernFrame"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SupportsMaterial(TEXT("/Game/Goal/M_ModernSupports.M_ModernSupports"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> NetMaterial(TEXT("/Game/Goal/M_ModernNet.M_ModernNet"));
    if(Material.Succeeded())ShapeMaterial=Material.Object;
    Ground=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PitchSurface"));Ground->SetupAttachment(Root);
    if(CubeMesh.Succeeded())Ground->SetStaticMesh(CubeMesh.Object);
    if(TurfMaterial.Succeeded())Ground->SetMaterial(0,TurfMaterial.Object);
    Ground->SetCollisionProfileName(TEXT("BlockAll"));
    Markings=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PitchMarkings"));Markings->SetupAttachment(Root);
    Markings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BoundaryAndGoalCollision=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SolidBoundariesAndGoalNet"));
    BoundaryAndGoalCollision->SetupAttachment(Root);BoundaryAndGoalCollision->SetCollisionProfileName(TEXT("BlockAll"));
    BoundaryAndGoalCollision->SetHiddenInGame(true);
    BoundaryAndGoalCollision->SetNotifyRigidBodyCollision(true);
    BoundaryAndGoalCollision->OnComponentHit.AddDynamic(this,&AAscendFootballPitch::HandleBoundaryHit);
    GoalFrame=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("GoalPostsAndCrossbars"));
    GoalFrame->SetupAttachment(Root);GoalFrame->SetCollisionProfileName(TEXT("BlockAll"));
    GoalNetVisual=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("GoalNetVisual"));
    GoalNetVisual->SetupAttachment(Root);GoalNetVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    // The imported goals are visual-only; Ascend's posts, net barriers, and scoring remain authoritative.
    const FName RootNames[] = {TEXT("NegativeImportedGoal"),TEXT("PositiveImportedGoal")};
    const FName FrameNames[] = {TEXT("NegativeModernFrame"),TEXT("PositiveModernFrame")};
    const FName SupportNames[] = {TEXT("NegativeModernSupports"),TEXT("PositiveModernSupports")};
    const FName NetNames[] = {TEXT("NegativeModernNet"),TEXT("PositiveModernNet")};
    for(int32 Index=0;Index<2;++Index)
    {
        USceneComponent* Model=CreateDefaultSubobject<USceneComponent>(RootNames[Index]);
        Model->SetupAttachment(Root);ImportedGoalRoots.Add(Model);
        UStaticMeshComponent* Frame=CreateDefaultSubobject<UStaticMeshComponent>(FrameNames[Index]);
        Frame->SetupAttachment(Model);Frame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if(ModernFrame.Succeeded())Frame->SetStaticMesh(ModernFrame.Object);
        if(FrameMaterial.Succeeded())Frame->SetMaterial(0,FrameMaterial.Object);
        ImportedGoalFrames.Add(Frame);
        UStaticMeshComponent* Supports=CreateDefaultSubobject<UStaticMeshComponent>(SupportNames[Index]);
        Supports->SetupAttachment(Model);Supports->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if(ModernSupports.Succeeded())Supports->SetStaticMesh(ModernSupports.Object);
        if(SupportsMaterial.Succeeded())Supports->SetMaterial(0,SupportsMaterial.Object);
        ImportedGoalSupports.Add(Supports);
        UStaticMeshComponent* Net=CreateDefaultSubobject<UStaticMeshComponent>(NetNames[Index]);
        Net->SetupAttachment(Model);Net->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if(ModernNet.Succeeded())Net->SetStaticMesh(ModernNet.Object);
        if(NetMaterial.Succeeded())Net->SetMaterial(0,NetMaterial.Object);
        ImportedGoalNets.Add(Net);
    }
    if(CubeMesh.Succeeded())
    {
        Markings->SetStaticMesh(CubeMesh.Object);BoundaryAndGoalCollision->SetStaticMesh(CubeMesh.Object);
        GoalFrame->SetStaticMesh(CubeMesh.Object);GoalNetVisual->SetStaticMesh(CubeMesh.Object);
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
void AAscendFootballPitch::BeginPlay()
{
    Super::BeginPlay();
    NetDisplacements.SetNum(2);
    TArray64<uint8> EmptyOffsets;
    EmptyOffsets.SetNumZeroed(NetTextureColumns*NetTextureRows*sizeof(FFloat16Color));
    for(int32 Index=0;Index<2;++Index)
    {
        UTexture2D* Texture=UTexture2D::CreateTransient(NetTextureColumns,NetTextureRows,PF_FloatRGBA,NAME_None,EmptyOffsets);
        if(!Texture)continue;
        Texture->SRGB=false;Texture->NeverStream=true;Texture->Filter=TF_Bilinear;
        Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;Texture->UpdateResource();
        NetDisplacements[Index]=Texture;
        if(UMaterialInstanceDynamic* Material=ImportedGoalNets[Index]->CreateDynamicMaterialInstance(0))
        {
            Material->SetTextureParameterValue(TEXT("NetOffsets"),Texture);
            const float Sign=Index==0?-1.f:1.f;
            const FVector Forward=GetActorForwardVector()*Sign,Right=GetActorRightVector()*Sign,Up=GetActorUpVector();
            Material->SetVectorParameterValue(TEXT("GoalForward"),FLinearColor(Forward.X,Forward.Y,Forward.Z));
            Material->SetVectorParameterValue(TEXT("GoalRight"),FLinearColor(Right.X,Right.Y,Right.Z));
            Material->SetVectorParameterValue(TEXT("GoalUp"),FLinearColor(Up.X,Up.Y,Up.Z));
        }
    }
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
void AAscendFootballPitch::AddNetCord(FVector A,FVector B,FVector Outward,float Weight,int32 GoalIndex)
{
    const FVector D=B-A;
    const FTransform Rest(D.Rotation(),(A+B)*0.5f,FVector(D.Size()/CmPerM,0.018f,0.018f));
    const int32 Index=GoalNetVisual->AddInstance(Rest);
    FNetCordVisual Cord;
    Cord.InstanceIndex=Index;Cord.RestTransform=Rest;Cord.Outward=Outward.GetSafeNormal();
    Cord.Weight=FMath::Clamp(Weight,0.f,1.f);Cord.GoalIndex=GoalIndex;
    NetCords.Add(Cord);
}
void AAscendFootballPitch::AddLineBetween(FVector A,FVector B,float T)
{
    const FVector D=B-A;
    AddMarking((A+B)*0.5f,FVector(D.Size(),T,2),FMath::RadiansToDegrees(FMath::Atan2(D.Y,D.X)));
}

void AAscendFootballPitch::BuildPitch()
{
    Markings->ClearInstances();BoundaryAndGoalCollision->ClearInstances();GoalFrame->ClearInstances();
    GoalNetVisual->ClearInstances();NetCords.Reset();NetPulse[0]=NetPulse[1]=0.f;
    NetWaveAge[0]=NetWaveAge[1]=0.f;bNetVisualDirty=false;
    const float L=LengthMeters*CmPerM,W=WidthMeters*CmPerM,X=L*0.5f,Y=W*0.5f;
    const float Runoff=FMath::Max(300.f,RunoffMeters*CmPerM);
    // Match the source level's cube scale and elevation; the turf material paints its stripes and lines.
    Ground->SetRelativeLocation(FVector(0,0,-20));
    Ground->SetRelativeScale3D(FVector(500,500,0.4f));
    for(int32 Index=0;Index<ImportedGoalRoots.Num();++Index)
    {
        // The ARIAL goal actor has a second, authored model transform beneath its goal-line root.
        const float End=Index==0?-1.f:1.f;
        ImportedGoalRoots[Index]->SetRelativeLocation(FVector(End*(X+96.74775f),-End*209.295836f,0));
        ImportedGoalRoots[Index]->SetRelativeRotation(FRotator(0,Index==0?0.f:180.f,0));
        ImportedGoalRoots[Index]->SetRelativeScale3D(FVector(0.495f,0.495f,0.485f));
    }
    Markings->SetHiddenInGame(true);
    GoalFrame->SetHiddenInGame(true);
    GoalNetVisual->SetHiddenInGame(true);
    if(ShapeMaterial)
    {
        auto Color=[this](FLinearColor C)
        {
            UMaterialInstanceDynamic* M=UMaterialInstanceDynamic::Create(ShapeMaterial,this);
            M->SetVectorParameterValue(TEXT("Color"),C);M->SetScalarParameterValue(TEXT("Roughness"),0.85f);
            return M;
        };
        Markings->SetMaterial(0,Color(FLinearColor(0.95f,0.95f,0.90f)));
        GoalNetVisual->SetMaterial(0,Color(FLinearColor(0.72f,0.78f,0.73f)));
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

        const int32 GoalIndex=S<0.f?0:1;
        // Subdivided cords let each part of the net move independently after impact.
        for(int32 Column=0;Column<=8;++Column)
        {
            const float CordY=-GoalHalf+GoalHalf*2.f*Column/8.f;
            for(int32 Segment=0;Segment<8;++Segment)
            {
                const float Z0=CrossbarHeight*Segment/8.f,Z1=CrossbarHeight*(Segment+1)/8.f;
                const float YWeight=FMath::Sin(PI*Column/8.f),ZWeight=FMath::Sin(PI*(Segment+0.5f)/8.f);
                AddNetCord({BackX,CordY,Z0},{BackX,CordY,Z1},{S,0,0},YWeight*ZWeight,GoalIndex);
            }
        }
        for(int32 Row=0;Row<=8;++Row)
        {
            const float Z=CrossbarHeight*Row/8.f;
            for(int32 Segment=0;Segment<8;++Segment)
            {
                const float Y0=-GoalHalf+GoalHalf*2.f*Segment/8.f,Y1=-GoalHalf+GoalHalf*2.f*(Segment+1)/8.f;
                const float YWeight=FMath::Sin(PI*(Segment+0.5f)/8.f),ZWeight=FMath::Sin(PI*Row/8.f);
                AddNetCord({BackX,Y0,Z},{BackX,Y1,Z},{S,0,0},YWeight*ZWeight,GoalIndex);
            }
        }
        for(float Side:{-1.f,1.f})
        {
            const float SideY=Side*GoalHalf;
            for(int32 Depth=0;Depth<=4;++Depth)
            {
                const float CordX=S*(X+GoalDepth*Depth/4.f);
                for(int32 Segment=0;Segment<8;++Segment)
                {
                    const float Z0=CrossbarHeight*Segment/8.f,Z1=CrossbarHeight*(Segment+1)/8.f;
                    const float Weight=FMath::Sin(PI*Depth/4.f)*FMath::Sin(PI*(Segment+0.5f)/8.f);
                    AddNetCord({CordX,SideY,Z0},{CordX,SideY,Z1},{0,Side,0},Weight,GoalIndex);
                }
            }
            for(int32 Row=0;Row<=4;++Row)
            {
                const float Z=CrossbarHeight*Row/4.f;
                for(int32 Segment=0;Segment<4;++Segment)
                {
                    const float X0=S*(X+GoalDepth*Segment/4.f),X1=S*(X+GoalDepth*(Segment+1)/4.f);
                    const float Weight=FMath::Sin(PI*(Segment+0.5f)/4.f)*FMath::Sin(PI*Row/4.f);
                    AddNetCord({X0,SideY,Z},{X1,SideY,Z},{0,Side,0},Weight,GoalIndex);
                }
            }
        }
        for(int32 Depth=0;Depth<=4;++Depth)
        {
            const float CordX=S*(X+GoalDepth*Depth/4.f);
            for(int32 Segment=0;Segment<8;++Segment)
            {
                const float Y0=-GoalHalf+GoalHalf*2.f*Segment/8.f,Y1=-GoalHalf+GoalHalf*2.f*(Segment+1)/8.f;
                const float Weight=FMath::Sin(PI*Depth/4.f)*FMath::Sin(PI*(Segment+0.5f)/8.f);
                AddNetCord({CordX,Y0,CrossbarHeight},{CordX,Y1,CrossbarHeight},{0,0,1},Weight,GoalIndex);
            }
        }
        for(int32 Column=0;Column<=8;++Column)
        {
            const float CordY=-GoalHalf+GoalHalf*2.f*Column/8.f;
            for(int32 Segment=0;Segment<4;++Segment)
            {
                const float X0=S*(X+GoalDepth*Segment/4.f),X1=S*(X+GoalDepth*(Segment+1)/4.f);
                const float Weight=FMath::Sin(PI*(Segment+0.5f)/4.f)*FMath::Sin(PI*Column/8.f);
                AddNetCord({X0,CordY,CrossbarHeight},{X1,CordY,CrossbarHeight},{0,0,1},Weight,GoalIndex);
            }
        }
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
    ScoredBalls.Remove(TWeakObjectPtr<AAscendBall>(Ball));
    const FVector Kickoff=GetActorTransform().TransformPosition(FVector(3953.f,10.f,AAscendBall::Radius+2.f));
    Ball->ResetToLocation(Kickoff);
    PreviousBallPositions.Add(TWeakObjectPtr<AAscendBall>(Ball),GetActorTransform().InverseTransformPosition(Kickoff));
}

void AAscendFootballPitch::ResetPractice()
{
    GoalCount=0;LastGoalTime=-100.0;NetHitCount=0;NetPulse[0]=NetPulse[1]=0.f;
    NetWaveAge[0]=NetWaveAge[1]=0.f;
    bNetVisualDirty=true;ScoredBalls.Reset();PreviousBallPositions.Reset();OutsidePlayers.Reset();
    for(TActorIterator<AAscendBall> It(GetWorld());It;++It)ResetBall(*It);
}

bool AAscendFootballPitch::IsGoalPosition(const FVector& P,float FieldHalfLength,float BallRadius,EAscendGoalEnd& OutEnd)
{
    if(FMath::Abs(P.X)<=FieldHalfLength+BallRadius||FMath::Abs(P.Y)+BallRadius>=GoalHalf-6.f||
        P.Z-BallRadius<-2.f||P.Z+BallRadius>=CrossbarHeight-14.f)return false;
    OutEnd=P.X<0.f?EAscendGoalEnd::NegativeX:EAscendGoalEnd::PositiveX;
    return true;
}

bool AAscendFootballPitch::HasCrossedGoalLine(const FVector& Previous,const FVector& Current,
    float FieldHalfLength,float BallRadius,EAscendGoalEnd& OutEnd)
{
    const float Limit=FieldHalfLength+BallRadius;
    if(Previous.X<Limit&&Current.X>=Limit)
    {
        OutEnd=EAscendGoalEnd::PositiveX;
        return true;
    }
    if(Previous.X>-Limit&&Current.X<=-Limit)
    {
        OutEnd=EAscendGoalEnd::NegativeX;
        return true;
    }
    return false;
}

void AAscendFootballPitch::HandleBoundaryHit(UPrimitiveComponent*,AActor* OtherActor,UPrimitiveComponent*,FVector,const FHitResult& Hit)
{
    AAscendBall* Ball=Cast<AAscendBall>(OtherActor);
    if(!Ball)return;
    const FVector P=GetActorTransform().InverseTransformPosition(Hit.ImpactPoint);
    const float X=LengthMeters*CmPerM*0.5f;
    if(FMath::Abs(P.X)<X-30.f||FMath::Abs(P.X)>X+GoalDepth+90.f||FMath::Abs(P.Y)>GoalHalf+90.f||
        P.Z<-20.f||P.Z>CrossbarHeight+90.f)return;
    const int32 GoalIndex=P.X<0.f?0:1;
    Ball->ApplyNetImpact();
    NetPulse[GoalIndex]=1.f;
    NetWaveAge[GoalIndex]=0.f;
    bNetVisualDirty=true;
    ++NetHitCount;
}

void AAscendFootballPitch::UpdateGoalNet(float DeltaSeconds)
{
    NetPulse[0]=FMath::Max(0.f,NetPulse[0]-DeltaSeconds*1.05f);
    NetPulse[1]=FMath::Max(0.f,NetPulse[1]-DeltaSeconds*1.05f);
    if(!bNetVisualDirty)return;
    for(int32 Index=0;Index<2;++Index)
    {
        NetWaveAge[Index]+=DeltaSeconds;
        UploadNetDeformation(Index);
    }
    bNetVisualDirty=NetPulse[0]>0.f||NetPulse[1]>0.f;
}

void AAscendFootballPitch::UploadNetDeformation(int32 GoalIndex)
{
    if(!NetDisplacements.IsValidIndex(GoalIndex)||!NetDisplacements[GoalIndex]||
        !NetDisplacements[GoalIndex]->GetResource())return;
    FFloat16Color* Pixels=new FFloat16Color[NetTextureColumns*NetTextureRows];
    FMemory::Memzero(Pixels,NetTextureColumns*NetTextureRows*sizeof(FFloat16Color));
    for(int32 Panel=0;Panel<4;++Panel)
    {
        const int32 Columns=(Panel==1||Panel==2)?15:48;
        const int32 Rows=Panel==3?15:16;
        for(int32 Row=0;Row<=Rows;++Row)for(int32 Column=0;Column<=Columns;++Column)
        {
            const float U=float(Column)/Columns,V=float(Row)/Rows;
            const float Envelope=FMath::Sin(PI*U)*FMath::Sin(PI*V);
            const float Wave=NetPulse[GoalIndex]*Envelope*
                FMath::Sin(NetWaveAge[GoalIndex]*18.f-V*9.f-U*4.f);
            FVector Offset;
            if(Panel==0)Offset=FVector(85.f*Wave,0,20.f*Wave);
            else if(Panel==3)Offset=FVector(30.f*Wave,0,35.f*Wave);
            else Offset=FVector(55.f*Wave,(Panel==1?-1.f:1.f)*25.f*Wave,12.f*Wave);
            const int32 Pixel=(Panel*NetPanelRows+Row)*NetTextureColumns+Column;
            Pixels[Pixel]=FFloat16Color(FLinearColor(Offset.X,Offset.Y,Offset.Z,1.f));
        }
    }
    NetDisplacements[GoalIndex]->UpdateTextureRegions(0,1,&NetTextureRegion,
        NetTextureColumns*sizeof(FFloat16Color),sizeof(FFloat16Color),reinterpret_cast<uint8*>(Pixels),
        [](uint8* Data,const FUpdateTextureRegion2D*){delete[] reinterpret_cast<FFloat16Color*>(Data);});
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
    UpdateGoalNet(DeltaSeconds);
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
            // Count only once when the whole ball clears the line inside the mouth.
            const float R=AAscendBall::Radius;
            const TWeakObjectPtr<AAscendBall> BallKey(Ball);
            const FVector* Previous=PreviousBallPositions.Find(BallKey);
            EAscendGoalEnd End=EAscendGoalEnd::NegativeX;
            const bool bCrossed=Previous&&HasCrossedGoalLine(*Previous,P,X,R,End);
            PreviousBallPositions.Add(BallKey,P);
            if(bCrossed&&IsGoalPosition(P,X,R,End))
            {
                if(!ScoredBalls.Contains(TWeakObjectPtr<AAscendBall>(Ball)))
                {
                    ScoredBalls.Add(TWeakObjectPtr<AAscendBall>(Ball));
                    ++GoalCount;LastGoalTime=GetWorld()->GetTimeSeconds();
                    const int32 GoalIndex=End==EAscendGoalEnd::NegativeX?0:1;
                    NetPulse[GoalIndex]=1.f;NetWaveAge[GoalIndex]=0.f;bNetVisualDirty=true;
                    OnGoalScored.Broadcast(Ball,End);
                }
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
