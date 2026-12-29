#include "AscendBall.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    // IFAB size 5 is 68–70 cm in circumference. 69 cm gives a radius of 10.98 cm.
    constexpr float BallRadius=69.f/(2.f*PI);

    FVector Flat(FVector V) { V.Z=0; return V; }
}

AAscendBall::AAscendBall()
{
    PrimaryActorTick.bCanEverTick=true;
    Tags.Add(TEXT("Ball"));
    Collision=CreateDefaultSubobject<USphereComponent>(TEXT("BallCollision"));
    SetRootComponent(Collision);
    Collision->InitSphereRadius(BallRadius);
    Collision->SetCollisionProfileName(TEXT("PhysicsActor"));
    Collision->SetSimulatePhysics(true);
    Collision->SetNotifyRigidBodyCollision(true);
    Collision->BodyInstance.bUseCCD=true;
    Collision->SetLinearDamping(0.06f);
    Collision->SetAngularDamping(0.06f);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial_Inst.BasicShapeMaterial_Inst"));
    if(Material.Succeeded())BallMaterial=Material.Object;
    BallMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SeamBacking"));
    BallMesh->SetupAttachment(Collision);
    if(Sphere.Succeeded())BallMesh->SetStaticMesh(Sphere.Object);
    BallMesh->SetRelativeScale3D(FVector((BallRadius-0.10f)/50.f));
    BallMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Panels=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BallPanels"));
    Panels->SetupAttachment(Collision);
    Panels->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Panels->bUseAsyncCooking=false;
}

void AAscendBall::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    BuildPanels();
    ApplyBallMaterials();
}

void AAscendBall::ApplyBallMaterials()
{
    if(!BallMaterial)return;
    auto MakeColor=[this](FLinearColor Color)
    {
        UMaterialInstanceDynamic* M=UMaterialInstanceDynamic::Create(BallMaterial,this);
        M->SetVectorParameterValue(TEXT("Color"),Color);
        M->SetScalarParameterValue(TEXT("Roughness"),0.55f);
        return M;
    };
    BallMesh->SetMaterial(0,MakeColor(FLinearColor(0.025f,0.03f,0.035f)));
    Panels->SetMaterial(0,MakeColor(FLinearColor(0.88f,0.89f,0.86f)));
    Panels->SetMaterial(1,MakeColor(FLinearColor(0.035f,0.045f,0.055f)));
}

// Build the 20 hexagons and 12 pentagons of a truncated icosahedron, then
// project subdivided faces onto the sphere. Small gaps reveal the seam backing.
void AAscendBall::BuildPanels()
{
    if(!Panels)return;
    const float G=(1.f+FMath::Sqrt(5.f))*0.5f;
    TArray<FVector> V={{0,1,G},{0,-1,G},{0,1,-G},{0,-1,-G},
        {1,G,0},{-1,G,0},{1,-G,0},{-1,-G,0},
        {G,0,1},{G,0,-1},{-G,0,1},{-G,0,-1}};
    for(FVector& P:V)P.Normalize();
    float EdgeSq=MAX_flt;
    for(int32 A=0;A<V.Num();++A)for(int32 B=A+1;B<V.Num();++B)
        EdgeSq=FMath::Min(EdgeSq,FVector::DistSquared(V[A],V[B]));
    auto Adjacent=[&](int32 A,int32 B){return A!=B&&FVector::DistSquared(V[A],V[B])<EdgeSq*1.01f;};
    auto Cut=[&](int32 A,int32 B){return (V[A]*2.f+V[B])/3.f;};

    struct FSection
    {
        TArray<FVector> Positions,Normals;
        TArray<int32> Indices;
        TArray<FVector2D> UVs;
        TArray<FLinearColor> Colors;
        TArray<FProcMeshTangent> Tangents;
    } Sections[2];
    auto AddVertex=[](FSection& S,const FVector& P)
    {
        const FVector N=P.GetSafeNormal();
        S.Positions.Add(N*BallRadius);S.Normals.Add(N);
        S.UVs.Add(FVector2D(FMath::Atan2(N.Y,N.X)/(2.f*PI)+0.5f,FMath::Acos(FMath::Clamp(N.Z,-1.f,1.f))/PI));
        S.Colors.Add(FLinearColor::White);
        FVector T=FVector::CrossProduct(FVector::UpVector,N).GetSafeNormal();
        if(T.IsNearlyZero())T=FVector::ForwardVector;
        S.Tangents.Emplace(T,false);
        return S.Positions.Num()-1;
    };
    auto AddTri=[](FSection& S,int32 A,int32 B,int32 C)
    {
        const FVector Cross=FVector::CrossProduct(S.Positions[B]-S.Positions[A],S.Positions[C]-S.Positions[A]);
        if(FVector::DotProduct(Cross,S.Positions[A])>0)Swap(B,C);
        S.Indices.Append({A,B,C});
    };
    auto AddPanel=[&](TArray<FVector> Corners,int32 Section)
    {
        FVector Center=FVector::ZeroVector;
        for(const FVector& P:Corners)Center+=P;
        Center/=Corners.Num();
        for(FVector& P:Corners)P=FMath::Lerp(P,Center,0.018f);
        FSection& S=Sections[Section];
        constexpr int32 Steps=5;
        for(int32 I=0;I<Corners.Num();++I)
        {
            const FVector A=Center,B=Corners[I],C=Corners[(I+1)%Corners.Num()];
            int32 Grid[Steps+1][Steps+1];
            for(int32 U=0;U<=Steps;++U)for(int32 W=0;W<=Steps-U;++W)
                Grid[U][W]=AddVertex(S,A+(B-A)*(float(U)/Steps)+(C-A)*(float(W)/Steps));
            for(int32 U=0;U<Steps;++U)for(int32 W=0;W<Steps-U;++W)
            {
                AddTri(S,Grid[U][W],Grid[U+1][W],Grid[U][W+1]);
                if(U+W<Steps-1)AddTri(S,Grid[U+1][W],Grid[U+1][W+1],Grid[U][W+1]);
            }
        }
    };
    for(int32 A=0;A<V.Num();++A)
    {
        TArray<FVector> Corners;
        for(int32 B=0;B<V.Num();++B)if(Adjacent(A,B))Corners.Add(Cut(A,B));
        const FVector N=V[A];
        FVector U=FVector::CrossProduct(N,FVector::UpVector).GetSafeNormal();
        if(U.IsNearlyZero())U=FVector::ForwardVector;
        const FVector W=FVector::CrossProduct(N,U);
        Corners.Sort([&](const FVector& L,const FVector& R)
        {
            return FMath::Atan2(FVector::DotProduct(L,W),FVector::DotProduct(L,U))<
                   FMath::Atan2(FVector::DotProduct(R,W),FVector::DotProduct(R,U));
        });
        if(Corners.Num()==5)AddPanel(Corners,1);
        for(int32 B=A+1;B<V.Num();++B)for(int32 C=B+1;C<V.Num();++C)
            if(Adjacent(A,B)&&Adjacent(B,C)&&Adjacent(C,A))
                AddPanel({Cut(A,B),Cut(B,A),Cut(B,C),Cut(C,B),Cut(C,A),Cut(A,C)},0);
    }
    Panels->ClearAllMeshSections();
    for(int32 I=0;I<2;++I)
    {
        FSection& S=Sections[I];
        Panels->CreateMeshSection_LinearColor(I,S.Positions,S.Indices,S.Normals,S.UVs,S.Colors,S.Tangents,false);
    }
}

void AAscendBall::BeginPlay()
{
    Super::BeginPlay();
    Collision->SetMassOverrideInKg(NAME_None,0.43f,true);
}

void AAscendBall::BeginDribble(ACharacter* Player)
{
    if(!Player||DribblingPlayer.IsValid())return;
    DribblingPlayer=Player;TimeSinceTouch=0.35f;TouchCooldown=0;
    bHavePreviousFeet=false;bPreferLeft=false;
    Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    AddTickPrerequisiteComponent(Player->GetMesh());
}

void AAscendBall::EndDribble()
{
    if(ACharacter* Player=DribblingPlayer.Get())RemoveTickPrerequisiteComponent(Player->GetMesh());
    DribblingPlayer.Reset();
    Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    bHavePreviousFeet=false;
}

void AAscendBall::UpdateRollingSpin(float DeltaSeconds)
{
    const FVector Velocity=Collision->GetPhysicsLinearVelocity();
    // Match rolling speed near the ground without imposing spin on an airborne ball.
    FHitResult Ground;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(BallGround),false,this);
    if(DribblingPlayer.IsValid())Params.AddIgnoredActor(DribblingPlayer.Get());
    if(FMath::Abs(Velocity.Z)<100.f&&GetWorld()->LineTraceSingleByChannel(Ground,GetActorLocation(),
        GetActorLocation()-FVector(0,0,BallRadius+3.f),ECC_Visibility,Params))
    {
        const FVector Target=FVector::CrossProduct(Ground.ImpactNormal,Flat(Velocity))/BallRadius;
        const FVector Current=Collision->GetPhysicsAngularVelocityInRadians();
        const FVector Change=(Target-Current)*FMath::Clamp(DeltaSeconds*8.f,0.f,1.f);
        Collision->SetPhysicsAngularVelocityInRadians(Current+Change);
    }
}

void AAscendBall::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateRollingSpin(DeltaSeconds);
    ACharacter* Player=DribblingPlayer.Get();
    if(!Player)return;
    TimeSinceTouch+=DeltaSeconds;TouchCooldown=FMath::Max(0.f,TouchCooldown-DeltaSeconds);
    const FVector BallPos=GetActorLocation(),PlayerPos=Player->GetActorLocation();
    const FVector Offset=Flat(BallPos-PlayerPos);
    const FVector Velocity=Flat(Player->GetVelocity());
    const float Speed=Velocity.Size();
    const FVector Facing=Player->GetActorForwardVector().GetSafeNormal2D();
    const FVector Input=Player->GetLastMovementInputVector().GetSafeNormal2D();
    FVector Heading=(Facing*0.35f+Velocity.GetSafeNormal()*0.40f+Input*0.25f).GetSafeNormal();
    if(Heading.IsNearlyZero())Heading=Facing;
    if(Offset.Size()>245.f||FVector::DotProduct(Offset,Heading)<-115.f||
       BallPos.Z<PlayerPos.Z-150.f||BallPos.Z>PlayerPos.Z+35.f||TimeSinceTouch>1.6f)
    { EndDribble();return; }

    USkeletalMeshComponent* Mesh=Player->GetMesh();
    if(!Mesh)return;
    const FVector Left=Mesh->GetSocketLocation(TEXT("ball_l")),Right=Mesh->GetSocketLocation(TEXT("ball_r"));
    const FVector BallVelocity=Flat(Collision->GetPhysicsLinearVelocity());
    const FVector PredictedBall=BallPos+BallVelocity*0.025f;
    const float LeftDist=FVector::DistSquared(PredictedBall,bHavePreviousFeet?FMath::ClosestPointOnSegment(PredictedBall,PreviousLeftFoot,Left):Left);
    const float RightDist=FVector::DistSquared(PredictedBall,bHavePreviousFeet?FMath::ClosestPointOnSegment(PredictedBall,PreviousRightFoot,Right):Right);
    PreviousLeftFoot=Left;PreviousRightFoot=Right;bHavePreviousFeet=true;

    // Guide lateral velocity gently between contacts. Longitudinal motion is
    // corrected only outside a comfortable distance, preserving the forward knock.
    const float Ahead=FVector::DotProduct(Offset,Heading);
    const FVector SideError=Offset-Heading*Ahead;
    const float Lead=48.f+Speed*0.075f;
    FVector DesiredVelocity=Velocity+Heading*FMath::Clamp((Lead-Ahead)*3.f,-180.f,220.f);
    DesiredVelocity-=SideError*4.f;
    FVector Accel=(DesiredVelocity-BallVelocity)*5.f;
    const float Control=1.f-FMath::Clamp((Offset.Size()-120.f)/125.f,0.f,1.f);
    Accel=Accel.GetClampedToMaxSize(1800.f)*Control;
    if(FMath::Abs(BallPos.Z-PlayerPos.Z+85.f)<35.f)
        Collision->AddForce(Accel,NAME_None,true);

    const float Interval=FMath::Lerp(0.42f,0.16f,FMath::Clamp(Speed/650.f,0.f,1.f));
    const bool bLeftContact=LeftDist<FMath::Square(25.f),bRightContact=RightDist<FMath::Square(25.f);
    const bool bContact=bPreferLeft?bLeftContact:bRightContact;
    const bool bOtherContact=bPreferLeft?bRightContact:bLeftContact;
    const bool bReachable=Ahead>0&&Ahead<110.f&&SideError.Size()<55.f&&FMath::Abs(BallPos.Z-PlayerPos.Z+85.f)<35.f;
    const bool bTouch=TouchCooldown<=0&&((bContact||bOtherContact)&&TimeSinceTouch>=Interval*0.65f ||
        (TimeSinceTouch>=Interval*1.5f&&bReachable));
    if(bTouch&&Speed>25.f)
    {
        FVector TargetVelocity=Velocity+Heading*(55.f+Speed*0.12f);
        TargetVelocity+=Heading*FMath::Clamp((Lead-Ahead)*2.f,-120.f,160.f)-SideError*2.f;
        FVector Change=(TargetVelocity-BallVelocity).GetClampedToMaxSize(500.f);
        Collision->AddImpulse(Change,NAME_None,true);
        TimeSinceTouch=0;TouchCooldown=Interval*0.65f;
        bPreferLeft=bContact?!bPreferLeft:(bOtherContact?bPreferLeft:!bPreferLeft);
    }
}
