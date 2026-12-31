#include "AscendBall.h"
#include "AscendPlayerCharacter.h"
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
    Collision->SetGenerateOverlapEvents(true);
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

FVector AAscendBall::GetBallVelocity() const
{
    return IsDribbled()?ControlledVelocity:Collision->GetPhysicsLinearVelocity();
}

void AAscendBall::BeginDribble(ACharacter* Player)
{
    if(!Player||!CanBeDribbled())return;
    ControlledVelocity=Collision->GetPhysicsLinearVelocity();
    ControlledVelocity.Z=0.f;
    FrontLead=FVector::DotProduct(Flat(GetActorLocation()-Player->GetActorLocation()),Player->GetActorForwardVector().GetSafeNormal2D());
    SideOffset=FVector::DotProduct(Flat(GetActorLocation()-Player->GetActorLocation()),Player->GetActorRightVector());
    DribblingPlayer=Player;
    Collision->SetSimulatePhysics(false);
    Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Overlap);
    Collision->SetGenerateOverlapEvents(true);
    AddTickPrerequisiteComponent(Player->GetMesh());
    if(!Collision->OnComponentHit.IsAlreadyBound(this,&AAscendBall::HandleBallHit))
        Collision->OnComponentHit.AddDynamic(this,&AAscendBall::HandleBallHit);
    if(!Collision->OnComponentBeginOverlap.IsAlreadyBound(this,&AAscendBall::HandlePlayerOverlap))
        Collision->OnComponentBeginOverlap.AddDynamic(this,&AAscendBall::HandlePlayerOverlap);
}

void AAscendBall::EndDribble()
{
    if(ACharacter* Player=DribblingPlayer.Get())RemoveTickPrerequisiteComponent(Player->GetMesh());
    DribblingPlayer.Reset();
    RecaptureCooldown=0.65f;
    Collision->SetSimulatePhysics(true);
    Collision->SetPhysicsLinearVelocity(ControlledVelocity.GetClampedToMaxSize(1200.f));
    Collision->SetPhysicsAngularVelocityInRadians(FVector::CrossProduct(FVector::UpVector,Flat(ControlledVelocity))/BallRadius);
    // Allow the released ball to clear the player's capsule.
    Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Overlap);
}

void AAscendBall::KickAway(FVector VelocityChange)
{
    if(IsDribbled())EndDribble();
    Collision->AddImpulse(VelocityChange,NAME_None,true);
}

void AAscendBall::ApplyNetImpact(float VelocityRetention)
{
    if(!Collision||!Collision->IsSimulatingPhysics())return;
    Collision->SetPhysicsLinearVelocity(Collision->GetPhysicsLinearVelocity()*FMath::Clamp(VelocityRetention,0.f,1.f));
    Collision->SetPhysicsAngularVelocityInRadians(Collision->GetPhysicsAngularVelocityInRadians()*0.55f);
    Collision->WakeAllRigidBodies();
}

void AAscendBall::ResetToLocation(const FVector& Location)
{
    if(IsDribbled())EndDribble();
    RecaptureCooldown=0.8f;
    ControlledVelocity=FVector::ZeroVector;
    FrontLead=0.f;SideOffset=0.f;
    Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Overlap);
    Collision->SetSimulatePhysics(true);
    SetActorLocation(Location,false,nullptr,ETeleportType::TeleportPhysics);
    Collision->SetPhysicsLinearVelocity(FVector::ZeroVector);
    Collision->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    Collision->WakeAllRigidBodies();
}

void AAscendBall::HandlePlayerOverlap(UPrimitiveComponent*,AActor* OtherActor,UPrimitiveComponent*,int32,bool,const FHitResult&)
{
    if(IsDribbled()&&OtherActor!=DribblingPlayer.Get()&&Cast<ACharacter>(OtherActor))EndDribble();
}

void AAscendBall::HandleBallHit(UPrimitiveComponent*,AActor* OtherActor,UPrimitiveComponent*,FVector NormalImpulse,const FHitResult& Hit)
{
    if(!IsDribbled()||OtherActor==DribblingPlayer.Get())return;
    // Ground contact is part of ordinary rolling. A strong sideways impact
    // can knock the ball free.
    if(FMath::Abs(Hit.ImpactNormal.Z)<0.65f&&NormalImpulse.Size()>90.f)EndDribble();
}

void AAscendBall::UpdateRollingSpin(float DeltaSeconds)
{
    const FVector Velocity=Collision->GetPhysicsLinearVelocity();
    FHitResult Ground;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(BallGround),false,this);
    if(DribblingPlayer.IsValid())Params.AddIgnoredActor(DribblingPlayer.Get());
    if(FMath::Abs(Velocity.Z)<100.f&&GetWorld()->LineTraceSingleByChannel(Ground,GetActorLocation(),
        GetActorLocation()-FVector(0,0,BallRadius+3.f),ECC_Visibility,Params))
    {
        const FVector RollingVelocity=Flat(Velocity);
        const float Resistance=FMath::Min(120.f,RollingVelocity.Size()/FMath::Max(DeltaSeconds,0.001f));
        Collision->AddForce(-RollingVelocity.GetSafeNormal()*Resistance,NAME_None,true);
        const FVector Target=FVector::CrossProduct(Ground.ImpactNormal,RollingVelocity)/BallRadius;
        const FVector Current=Collision->GetPhysicsAngularVelocityInRadians();
        Collision->SetPhysicsAngularVelocityInRadians(Current+(Target-Current)*FMath::Clamp(DeltaSeconds*8.f,0.f,1.f));
    }
}

void AAscendBall::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    RecaptureCooldown=FMath::Max(0.f,RecaptureCooldown-DeltaSeconds);
    AAscendPlayerCharacter* Player=Cast<AAscendPlayerCharacter>(DribblingPlayer.Get());
    if(!Player)
    {
        if(RecaptureCooldown<=0.f)Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        UpdateRollingSpin(DeltaSeconds);
        return;
    }

    USkeletalMeshComponent* Mesh=Player->GetMesh();
    if(!Mesh)return;
    const FVector Previous=GetActorLocation();
    const FVector PlayerPos=Player->GetActorLocation();
    const FVector Facing=Player->GetActorForwardVector().GetSafeNormal2D();
    const FVector Right=FVector::CrossProduct(FVector::UpVector,Facing);
    const FVector LeftToe=Mesh->GetSocketLocation(TEXT("ball_l"));
    const FVector RightToe=Mesh->GetSocketLocation(TEXT("ball_r"));
    const float LeftLead=FVector::DotProduct(Flat(LeftToe-PlayerPos),Facing);
    const float RightLead=FVector::DotProduct(Flat(RightToe-PlayerPos),Facing);
    const float ToeLead=FMath::Max(LeftLead,RightLead);
    const FVector LeadingToe=LeftLead>=RightLead?LeftToe:RightToe;
    const float Speed=Player->GetVelocity().Size2D();
    const FAscendDribbleTurn& Turn=Player->GetDribbleTurn();
    const float MinimumLead=FMath::Max(24.f,ToeLead+BallRadius+2.f);
    float Pull=0.f;
    FVector Target;
    if(Turn.Phase==EAscendTurnPhase::Sweeping)
    {
        // Lead the body through ordinary turns.
        const float Angle=FMath::Lerp(Turn.BallStartAngle,Turn.Angle,Turn.Progress);
        const FVector ArcDirection=FQuat(FVector::UpVector,Angle).RotateVector(Turn.StartFacing);
        const float Degrees=FMath::Abs(FMath::RadiansToDegrees(Turn.Angle));
        const float SweepWidth=FMath::Lerp(1.f,4.f,FMath::SmoothStep(25.f,75.f,Degrees));
        const float ArcRadius=FMath::Lerp(Turn.BallStartRadius,40.f+Speed*0.045f,Turn.Progress)
            +SweepWidth*FMath::Sin(PI*Turn.Progress);
        const FVector SweepOffset=ArcDirection*ArcRadius;

        // Pull the ball toward the turning foot first. Keep it close to the
        // front of the body through the pivot, then release into the new stride.
        Pull=FMath::SmoothStep(0.f,0.25f,Turn.Progress)*(1.f-FMath::SmoothStep(0.64f,1.f,Turn.Progress));
        const float Release=FMath::SmoothStep(0.64f,1.f,Turn.Progress);
        const float Sign=Turn.Angle>=0.f?1.f:-1.f;
        const float RelativeAngle=FMath::Lerp(Turn.BallStartAngle,Sign*FMath::DegreesToRadians(38.f),
            FMath::SmoothStep(0.f,0.25f,Turn.Progress))*(1.f-Release);
        const FVector PullDirection=FQuat(FVector::UpVector,RelativeAngle).RotateVector(Facing);
        const float PullRadius=FMath::Lerp(Turn.BallStartRadius,FMath::Max(24.f,Turn.BallStartRadius-28.f),
            FMath::SmoothStep(0.f,0.25f,Turn.Progress));
        const float SharpRadius=FMath::Lerp(PullRadius,40.f+Speed*0.045f,Release);
        const FVector DesiredOffset=FMath::Lerp(SweepOffset,PullDirection*SharpRadius,Turn.Sharpness);
        // Follow the sweep in the body's frame so retargeting cannot snap the ball
        // across the feet as the player pivots.
        const float Follow=1.f-FMath::Exp(-28.f*DeltaSeconds);
        FrontLead=FMath::Lerp(FrontLead,static_cast<float>(FVector::DotProduct(DesiredOffset,Facing)),Follow);
        SideOffset=FMath::Lerp(SideOffset,static_cast<float>(FVector::DotProduct(DesiredOffset,Right)),Follow);
        Target=PlayerPos+Facing*FrontLead+Right*SideOffset;
    }
    else
    {
        const bool bWaiting=Turn.Phase==EAscendTurnPhase::WaitingForTouch;
        const float DesiredLead=bWaiting?MinimumLead:FMath::Max(MinimumLead,40.f+Speed*0.045f);
        const float DesiredSide=FMath::Clamp(static_cast<float>(FVector::DotProduct(Flat(LeadingToe-PlayerPos),Right)),-16.f,16.f)
            *(bWaiting?1.f:0.55f);
        FrontLead=FMath::FInterpTo(FrontLead,DesiredLead,DeltaSeconds,bWaiting?22.f:9.f);
        SideOffset=FMath::FInterpTo(SideOffset,DesiredSide,DeltaSeconds,bWaiting?22.f:8.f);
        Target=PlayerPos+Facing*FrontLead+Right*SideOffset;
    }
    // During a pull, the ball can sit beside the foot while its center stays
    // ahead of both toes. Use lateral and vertical separation for clearance.
    const float Lead=FVector::DotProduct(Flat(Target-PlayerPos),Facing);
    float SafeLead=MinimumLead;
    if(Turn.Phase==EAscendTurnPhase::Sweeping&&Turn.Sharpness*Pull>0.f)
    {
        auto FootClearance=[&](const FVector& Toe)
        {
            const FVector FromToe=Target-Toe;
            const float Side=FVector::DotProduct(FromToe,Right);
            const float Height=Previous.Z-Toe.Z;
            const float Clearance=FMath::Sqrt(FMath::Max(0.f,FMath::Square(BallRadius+2.f)-Side*Side-Height*Height));
            return static_cast<float>(FVector::DotProduct(Flat(Toe-PlayerPos),Facing))+FMath::Max(2.f,Clearance);
        };
        const float PullLead=FMath::Max(24.f,FMath::Max(FootClearance(LeftToe),FootClearance(RightToe)));
        SafeLead=FMath::Lerp(MinimumLead,PullLead,Turn.Sharpness*Pull);
    }
    Target+=Facing*FMath::Max(0.f,SafeLead-Lead);

    FHitResult Ground;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ControlledBallGround),false,this);
    Params.AddIgnoredActor(Player);
    const FVector TraceStart(Target.X,Target.Y,PlayerPos.Z+40.f);
    const FVector TraceEnd(Target.X,Target.Y,PlayerPos.Z-200.f);
    if(!GetWorld()->LineTraceSingleByChannel(Ground,TraceStart,TraceEnd,ECC_Visibility,Params))
    {
        EndDribble();
        return;
    }
    Target.Z=Ground.ImpactPoint.Z+BallRadius+1.f;
    FHitResult Hit;
    Collision->SetWorldLocation(Target,true,&Hit,ETeleportType::None);
    if(!IsDribbled())return;
    const FVector Displacement=GetActorLocation()-Previous;
    ControlledVelocity=Displacement/FMath::Max(DeltaSeconds,0.001f);
    const FVector Rolling=Flat(Displacement);
    if(!Rolling.IsNearlyZero())
    {
        const FVector Axis=FVector::CrossProduct(Ground.ImpactNormal,Rolling).GetSafeNormal();
        Collision->SetWorldRotation(FQuat(Axis,Rolling.Size()/BallRadius)*Collision->GetComponentQuat());
    }
    if(Hit.bBlockingHit)
    {
        EndDribble();
        return;
    }
    if(Turn.Phase==EAscendTurnPhase::WaitingForTouch)
    {
        const FVector BallPos=GetActorLocation();
        auto Touches=[&](const FVector& Toe)
        {
            const FVector ToBall=BallPos-Toe;
            return ToBall.SizeSquared()<FMath::Square(BallRadius+12.f)&&
                FVector::DotProduct(Flat(ToBall),Facing)>BallRadius-3.f;
        };
        if(Touches(LeftToe)||Touches(RightToe))Player->StartBallSweep(BallPos);
    }
}
