#include "FootballGoal.h"

#include "FootballBall.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "MaterialShared.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/Float16Color.h"
#include "Misc/App.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float MouthHalfWidth = 366.0f;
constexpr float MouthHeight = 244.0f;
constexpr float FrameRadius = 6.0f;
constexpr float PostOffset = MouthHalfWidth + FrameRadius;
constexpr float BarHeight = MouthHeight + FrameRadius;
constexpr float NetBottomDepth = 247.0f;
constexpr float NetTopDepth = 145.0f;
constexpr float RearFloorSpread = 13.0f;
constexpr float CordRadius = 0.88f;
constexpr float MaxStretch = 88.0f;
constexpr float MaxNetTravel = 125.0f;
constexpr int32 MouthSegments = 48;
constexpr int32 DepthSegments = 15;
constexpr int32 HeightSegments = 16;
constexpr int32 SidesPerCord = 4;
constexpr int32 VerticesPerKnot = 2 * SidesPerCord;
constexpr int32 TextureColumns = MouthSegments + 1;
constexpr int32 TexturePanelRows = HeightSegments + 1;
constexpr int32 TextureRows = 4 * TexturePanelRows;
const FUpdateTextureRegion2D NetTextureRegion(0, 0, 0, 0, TextureColumns, TextureRows);
const FName NetOffsetsParameter(TEXT("NetOffsets"));

FVector ImportedRoof(double U, double V)
{
    const double TowardPost = FMath::Square(2.0 * U - 1.0);
    return FVector(FMath::Lerp(9.0, 232.5 + 4.5 * TowardPost, V), FMath::Lerp(-373.0, 373.0, U),
        FMath::Lerp(250.4, 225.7 + 25.0 * TowardPost, V) - (44.0 + 11.0 * TowardPost) * V * (1.0 - V));
}

FVector ImportedBack(double U, double V)
{
    const double Width = 2.0 * U - 1.0;
    const double TowardPost = FMath::Square(Width);
    const double Slack = FMath::Sin(UE_PI * V);
    const FVector Ground(234.0 + 4.0 * TowardPost, 373.0 * Width, 1.7);
    return FMath::Lerp(Ground, ImportedRoof(U, 1.0), V) - FVector((36.0 - 2.0 * TowardPost) * Slack, 5.0 * Width * Slack, 0);
}
}

AFootballGoal::AFootballGoal()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("GoalLine")));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    const FName PostNames[] = {TEXT("LeftPost"), TEXT("RightPost"), TEXT("Crossbar")};
    const FName MeshNames[] = {TEXT("LeftPostMesh"), TEXT("RightPostMesh"), TEXT("CrossbarMesh")};
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const bool bBar = Index == 2;
        const float HalfLength = bBar ? PostOffset + FrameRadius : BarHeight * 0.5f;
        UCapsuleComponent* Collider = CreateDefaultSubobject<UCapsuleComponent>(PostNames[Index]);
        Collider->SetupAttachment(RootComponent);
        Collider->InitCapsuleSize(FrameRadius, HalfLength);
        Collider->SetCollisionProfileName(TEXT("BlockAll"));
        Collider->SetRelativeLocation(bBar ? FVector(0, 0, BarHeight) : FVector(0, Index == 0 ? -PostOffset : PostOffset, HalfLength));
        if (bBar)
        {
            Collider->SetRelativeRotation(FRotator(0, 0, 90));
        }

        UStaticMeshComponent* FramePiece = CreateDefaultSubobject<UStaticMeshComponent>(MeshNames[Index]);
        FramePiece->SetupAttachment(Collider);
        FramePiece->SetStaticMesh(Cylinder.Object);
        FramePiece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FramePiece->SetRelativeScale3D(FVector(FrameRadius / 50.0f, FrameRadius / 50.0f, HalfLength / 50.0f));
        Frame.Add(FramePiece);
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    const FName ElbowNames[] = {TEXT("LeftFrameElbow"), TEXT("RightFrameElbow")};
    for (int32 Side = 0; Side < 2; ++Side)
    {
        UStaticMeshComponent* Elbow = CreateDefaultSubobject<UStaticMeshComponent>(ElbowNames[Side]);
        Elbow->SetupAttachment(RootComponent);
        Elbow->SetStaticMesh(Sphere.Object);
        Elbow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Elbow->SetRelativeLocation(FVector(0, Side == 0 ? -PostOffset : PostOffset, BarHeight));
        Elbow->SetRelativeScale3D(FVector(FrameRadius / 50.0f));
        Frame.Add(Elbow);
    }

    USceneComponent* Model = CreateDefaultSubobject<USceneComponent>(TEXT("ImportedGoal"));
    Model->SetupAttachment(RootComponent);
    ImportedFrame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ImportedFrame"));
    ImportedFrame->SetupAttachment(Model);
    ImportedFrame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ImportedSupports = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ImportedSupports"));
    ImportedSupports->SetupAttachment(Model);
    ImportedSupports->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ImportedNet = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ImportedNet"));
    ImportedNet->SetupAttachment(Model);
    ImportedNet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ImportedNet->SetBoundsScale(2.15f);

    const FName RearPostNames[] = {TEXT("LeftRearSupport"), TEXT("RightRearSupport")};
    for (int32 Side = 0; Side < 2; ++Side)
    {
        UCapsuleComponent* RearPost = CreateDefaultSubobject<UCapsuleComponent>(RearPostNames[Side]);
        RearPost->SetupAttachment(Model);
        RearPost->SetRelativeLocation(FVector(-575.4, Side == 0 ? -1314.8 : 474.8, 133.0 / 0.485));
        RearPost->InitCapsuleSize(7.0f, 274.0f);
        RearPost->SetCollisionProfileName(TEXT("BlockAll"));
        RearPost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }

    Net = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("NetFabric"), true);
    Net->SetupAttachment(RootComponent);
    Net->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Net->SetCastShadow(true);

    NetCollision = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("NetCollision"), true);
    NetCollision->SetupAttachment(RootComponent);
    NetCollision->SetVisibility(false);
    NetCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    NetCollision->SetCollisionObjectType(ECC_WorldStatic);
    NetCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
    NetCollision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    NetCollision->bUseComplexAsSimpleCollision = false;
}

void AFootballGoal::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();
    if (Net && Panels.IsEmpty())
    {
        BuildNet();
    }
}

void AFootballGoal::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    BuildNet();
}

void AFootballGoal::BeginPlay()
{
    Super::BeginPlay();
    BuildNet();
    InitializeNetDeformation();

    UPhysicalMaterial* Enamel = NewObject<UPhysicalMaterial>(this);
    Enamel->Friction = 0.18f;
    Enamel->Restitution = 0.73f;
    Enamel->bOverrideRestitutionCombineMode = true;
    Enamel->RestitutionCombineMode = EFrictionCombineMode::Max;
    for (UStaticMeshComponent* FramePiece : Frame)
    {
        if (UCapsuleComponent* Collider = Cast<UCapsuleComponent>(FramePiece->GetAttachParent()))
        {
            Collider->SetPhysMaterialOverride(Enamel);
        }
    }

    if (!MatchBall)
    {
        TActorIterator<AFootballBall> BallActor(GetWorld());
        if (BallActor)
        {
            MatchBall = *BallActor;
        }
    }
    if (MatchBall)
    {
        PreviousBallCenter = GetActorTransform().InverseTransformPosition(MatchBall->GetActorLocation());
    }
}

void AFootballGoal::BuildNet()
{
    const bool bUseImportedFrame = ImportedFrame->GetStaticMesh() != nullptr;
    for (UStaticMeshComponent* FramePiece : Frame)
    {
        FramePiece->SetMaterial(0, FrameMaterial);
        FramePiece->SetVisibility(!bUseImportedFrame);
        if (UCapsuleComponent* Collider = Cast<UCapsuleComponent>(FramePiece->GetAttachParent()))
        {
            Collider->SetCapsuleRadius(bUseImportedFrame ? 8.1f : FrameRadius);
        }
    }
    TInlineComponentArray<UCapsuleComponent*> Capsules(this);
    for (UCapsuleComponent* Capsule : Capsules)
    {
        if (Capsule->GetAttachParent() == ImportedNet->GetAttachParent())
        {
            Capsule->SetCollisionEnabled(ImportedSupports->GetStaticMesh() ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        }
    }

    Panels.Reset();
    Knots.Reset();
    ActiveContacts.Reset();
    Net->SetFlags(RF_Transient);
    Net->ClearAllMeshSections();
    Net->SetCastShadow(true);
    // Keep walking and jumping characters inside the netting. The ball uses the deforming cord surface.
    NetCollision->SetFlags(RF_Transient);
    NetCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    NetCollision->SetCollisionObjectType(ECC_WorldStatic);
    NetCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
    NetCollision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    TArray<TArray<FVector>> PlayerBarriers;
    TMap<FIntVector, int32> ExistingKnots;
    for (const ENetPanel Part : {ENetPanel::Back, ENetPanel::Left, ENetPanel::Right, ENetPanel::Roof})
    {
        BuildPanel(Part, ExistingKnots);
        const FVector Thickness = Panels.Last().Normal * 3.0;
        TArray<FVector>& Hull = PlayerBarriers.AddDefaulted_GetRef();
        for (const FVector2D& UV : {FVector2D(0, 0), FVector2D(1, 0), FVector2D(0, 1), FVector2D(1, 1)})
        {
            const FVector Corner = GetRestKnot(Part, UV.X, UV.Y);
            Hull.Add(Corner - Thickness);
            Hull.Add(Corner + Thickness);
        }
    }
    NetCollision->SetCollisionConvexMeshes(PlayerBarriers);
}

FVector AFootballGoal::GetRestKnot(ENetPanel Part, double U, double V) const
{
    if (ImportedNet->GetStaticMesh())
    {
        if (Part == ENetPanel::Roof)
        {
            return ImportedRoof(U, V);
        }
        if (Part == ENetPanel::Back)
        {
            return ImportedBack(U, V);
        }

        const double Side = Part == ENetPanel::Left ? 0.0 : 1.0;
        const FVector RearGround = ImportedBack(Side, 0.0);
        const FVector RearTop = ImportedBack(Side, 1.0);
        const FVector Ground = FMath::Lerp(FVector(9.0, RearGround.Y, RearGround.Z), RearGround, U);
        // Ease the side into the curved rear panel while keeping a shared seam at its end.
        return FMath::Lerp(Ground, ImportedRoof(Side, U), V)
            + U * (ImportedBack(Side, V) - FMath::Lerp(RearGround, RearTop, V));
    }

    const auto RoofKnot = [](double Width, double Depth)
    {
        const double WidthCurve = FMath::Sin(UE_PI * Width);
        const double DepthCurve = FMath::Sin(UE_PI * Depth);
        return FVector((NetTopDepth + 9.0 * WidthCurve) * Depth, FMath::Lerp(-PostOffset, PostOffset, Width),
            BarHeight - 22.0 * WidthCurve * Depth - (22.0 + 17.0 * WidthCurve) * DepthCurve);
    };
    if (Part == ENetPanel::Roof)
    {
        return RoofKnot(U, V);
    }

    const double Slack = FMath::Sin(UE_PI * U) * FMath::Sin(UE_PI * V);
    if (Part == ENetPanel::Back)
    {
        const FVector Bottom(NetBottomDepth, FMath::Lerp(-PostOffset - RearFloorSpread, PostOffset + RearFloorSpread, U), 0);
        return FMath::Lerp(Bottom, RoofKnot(U, 1.0), V) - FVector(19.0 * Slack, 0, 0);
    }

    const double Side = Part == ENetPanel::Left ? -1.0 : 1.0;
    const FVector Bottom(NetBottomDepth * U, Side * (PostOffset + RearFloorSpread * U), 0);
    return FMath::Lerp(Bottom, RoofKnot(Side < 0.0 ? 0.0 : 1.0, U), V) - FVector(0, Side * 20.0 * Slack, 0);
}

void AFootballGoal::BuildPanel(ENetPanel Part, TMap<FIntVector, int32>& ExistingKnots)
{
    const int32 Section = Panels.Num();
    FNetPanel& Panel = Panels.AddDefaulted_GetRef();
    const bool bRoof = Part == ENetPanel::Roof;
    const bool bSide = Part == ENetPanel::Left || Part == ENetPanel::Right;
    Panel.Normal = bRoof ? FVector::UpVector : (bSide ? FVector(0, Part == ENetPanel::Left ? -1 : 1, 0) : FVector::ForwardVector);
    Panel.Columns = bSide ? DepthSegments : MouthSegments;
    Panel.Rows = bRoof ? DepthSegments : HeightSegments;
    const int32 Stride = Panel.Columns + 1;
    for (int32 Row = 0; Row <= Panel.Rows; ++Row)
    {
        const double V = static_cast<double>(Row) / Panel.Rows;
        for (int32 Column = 0; Column <= Panel.Columns; ++Column)
        {
            const double U = static_cast<double>(Column) / Panel.Columns;
            const FVector Rest = GetRestKnot(Part, U, V);
            const FIntVector Key(FMath::RoundToInt(Rest.X * 100.0), FMath::RoundToInt(Rest.Y * 100.0), FMath::RoundToInt(Rest.Z * 100.0));
            int32* Existing = ExistingKnots.Find(Key);
            const int32 SharedIndex = Existing ? *Existing : Knots.AddDefaulted();
            if (!Existing)
            {
                ExistingKnots.Add(Key, SharedIndex);
                Knots[SharedIndex].Rest = Rest;
            }
            const bool bRearAnchor = bRoof && Row == Panel.Rows && (Column == 0 || Column == Panel.Columns);
            Knots[SharedIndex].bPinned |= Row == 0 || (bSide && Column == 0) || bRearAnchor;
            Panel.KnotIndices.Add(SharedIndex);
            Panel.Vertices.Add(Rest);
            Panel.RestBounds += Rest;
        }
    }

    for (int32 Row = 0; Row <= Panel.Rows; ++Row)
    {
        for (int32 Column = 0; Column <= Panel.Columns; ++Column)
        {
            const int32 Index = Row * Stride + Column;
            const int32 SharedIndex = Panel.KnotIndices[Index];
            const auto Join = [&](int32 Other)
            {
                Knots[SharedIndex].Neighbors.AddUnique(Other);
                Knots[Other].Neighbors.AddUnique(SharedIndex);
            };
            if (Column < Panel.Columns)
            {
                Join(Panel.KnotIndices[Index + 1]);
            }
            if (Row < Panel.Rows)
            {
                Join(Panel.KnotIndices[Index + Stride]);
            }
        }
    }
    if (ImportedNet->GetStaticMesh())
    {
        return;
    }

    TArray<int32> Triangles;
    const auto AddCord = [&Triangles](int32 FirstKnot, int32 NextKnot, int32 Direction)
    {
        const int32 Start = FirstKnot * VerticesPerKnot + Direction * SidesPerCord;
        const int32 End = NextKnot * VerticesPerKnot + Direction * SidesPerCord;
        for (int32 Side = 0; Side < SidesPerCord; ++Side)
        {
            const int32 NextSide = (Side + 1) % SidesPerCord;
            Triangles.Append({Start + Side, End + Side, Start + NextSide, Start + NextSide, End + Side, End + NextSide});
        }
    };
    for (int32 Row = 0; Row <= Panel.Rows; ++Row)
    {
        for (int32 Column = 0; Column <= Panel.Columns; ++Column)
        {
            const int32 Knot = Row * Stride + Column;
            if (Column < Panel.Columns)
            {
                AddCord(Knot, Knot + 1, 0);
            }
            if (Row < Panel.Rows)
            {
                AddCord(Knot, Knot + Stride, 1);
            }
        }
    }
    Panel.CordVertices.SetNumUninitialized(Panel.Vertices.Num() * VerticesPerKnot);
    Panel.CordNormals.SetNumUninitialized(Panel.CordVertices.Num());
    UpdateCords(Panel);
    Net->CreateMeshSection_LinearColor(Section, Panel.CordVertices, Triangles, Panel.CordNormals, {}, {}, {}, false);
    // The old translucent grid material used UVs to draw strands. Older levels can use the painted frame material.
    Net->SetMaterial(Section, NetMaterial && !IsTranslucentBlendMode(NetMaterial->GetBlendMode()) ? NetMaterial : FrameMaterial);
}

void AFootballGoal::GetNetPanelGrid(int32 PanelIndex, TArray<FVector>& RestPositions, FIntPoint& GridSize,
    FIntPoint& TextureSize, int32& FirstTextureRow) const
{
    RestPositions.Reset();
    GridSize = FIntPoint::ZeroValue;
    TextureSize = FIntPoint(TextureColumns, TextureRows);
    FirstTextureRow = 0;
    if (PanelIndex < 0 || PanelIndex > static_cast<int32>(ENetPanel::Roof))
    {
        return;
    }

    const ENetPanel Part = static_cast<ENetPanel>(PanelIndex);
    const int32 Columns = Part == ENetPanel::Left || Part == ENetPanel::Right ? DepthSegments : MouthSegments;
    const int32 Rows = Part == ENetPanel::Roof ? DepthSegments : HeightSegments;
    GridSize = FIntPoint(Columns + 1, Rows + 1);
    FirstTextureRow = PanelIndex * TexturePanelRows;
    for (int32 Row = 0; Row <= Rows; ++Row)
    {
        for (int32 Column = 0; Column <= Columns; ++Column)
        {
            RestPositions.Add(GetRestKnot(Part, static_cast<double>(Column) / Columns, static_cast<double>(Row) / Rows));
        }
    }
}

void AFootballGoal::InitializeNetDeformation()
{
    if (!ImportedNet->GetStaticMesh() || !FApp::CanEverRender())
    {
        return;
    }

    TArray64<uint8> RestOffsets;
    RestOffsets.SetNumZeroed(TextureColumns * TextureRows * sizeof(FFloat16Color));
    NetDisplacement = UTexture2D::CreateTransient(TextureColumns, TextureRows, PF_FloatRGBA, NAME_None, RestOffsets);
    if (!NetDisplacement)
    {
        return;
    }
    NetDisplacement->SRGB = false;
    NetDisplacement->NeverStream = true;
    NetDisplacement->Filter = TF_Bilinear;
    NetDisplacement->AddressX = TA_Clamp;
    NetDisplacement->AddressY = TA_Clamp;
    NetDisplacement->UpdateResource();

    if (UMaterialInstanceDynamic* Material = ImportedNet->CreateDynamicMaterialInstance(0))
    {
        const auto SetDirection = [&](FName Parameter, const FVector& Direction)
        {
            Material->SetVectorParameterValue(Parameter, FLinearColor(Direction.X, Direction.Y, Direction.Z));
        };
        Material->SetTextureParameterValue(NetOffsetsParameter, NetDisplacement);
        SetDirection(TEXT("GoalForward"), GetActorForwardVector());
        SetDirection(TEXT("GoalRight"), GetActorRightVector());
        SetDirection(TEXT("GoalUp"), GetActorUpVector());
    }
}

void AFootballGoal::UploadNetDeformation()
{
    if (!NetDisplacement || !NetDisplacement->GetResource())
    {
        return;
    }

    // One float texture moves the imported cords on the GPU without rebuilding their mesh on each physics frame.
    FFloat16Color* Pixels = new FFloat16Color[TextureColumns * TextureRows];
    FMemory::Memzero(Pixels, TextureColumns * TextureRows * sizeof(FFloat16Color));
    for (int32 Section = 0; Section < Panels.Num(); ++Section)
    {
        const FNetPanel& Panel = Panels[Section];
        const int32 Width = Panel.Columns + 1;
        for (int32 Row = 0; Row <= Panel.Rows; ++Row)
        {
            for (int32 Column = 0; Column < Width; ++Column)
            {
                const FVector& Offset = Knots[Panel.KnotIndices[Row * Width + Column]].Offset;
                const int32 Pixel = (Section * TexturePanelRows + Row) * TextureColumns + Column;
                Pixels[Pixel] = FFloat16Color(FLinearColor(Offset.X, Offset.Y, Offset.Z, 1.0f));
            }
        }
    }

    NetDisplacement->UpdateTextureRegions(0, 1, &NetTextureRegion, TextureColumns * sizeof(FFloat16Color), sizeof(FFloat16Color),
        reinterpret_cast<uint8*>(Pixels), [](uint8* Data, const FUpdateTextureRegion2D*) { delete[] reinterpret_cast<FFloat16Color*>(Data); });
}

void AFootballGoal::UpdateCords(FNetPanel& Panel) const
{
    const int32 Stride = Panel.Columns + 1;
    for (int32 Row = 0; Row <= Panel.Rows; ++Row)
    {
        for (int32 Column = 0; Column <= Panel.Columns; ++Column)
        {
            const int32 Knot = Row * Stride + Column;
            const FVector Along[] = {
                Panel.Vertices[Row * Stride + FMath::Min(Column + 1, Panel.Columns)]
                    - Panel.Vertices[Row * Stride + FMath::Max(Column - 1, 0)],
                Panel.Vertices[FMath::Min(Row + 1, Panel.Rows) * Stride + Column]
                    - Panel.Vertices[FMath::Max(Row - 1, 0) * Stride + Column]
            };

            for (int32 Direction = 0; Direction < 2; ++Direction)
            {
                const FVector Tangent = Along[Direction].GetSafeNormal();
                const FVector Side = FVector::CrossProduct(Panel.Normal, Tangent).GetSafeNormal();
                const FVector Up = FVector::CrossProduct(Tangent, Side);
                const FVector Radials[] = {Up, Side, -Up, -Side};
                for (int32 Vertex = 0; Vertex < SidesPerCord; ++Vertex)
                {
                    const int32 Index = Knot * VerticesPerKnot + Direction * SidesPerCord + Vertex;
                    Panel.CordNormals[Index] = Radials[Vertex];
                    Panel.CordVertices[Index] = Panel.Vertices[Knot] + Radials[Vertex] * CordRadius;
                }
            }
        }
    }
}

float AFootballGoal::GetNetDeflection() const
{
    float Furthest = 0.0f;
    for (const FNetKnot& Knot : Knots)
    {
        Furthest = FMath::Max(Furthest, static_cast<float>(Knot.Offset.Size()));
    }
    return Furthest;
}

void AFootballGoal::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (MatchBall)
    {
        ApplyNetContact(*MatchBall, DeltaSeconds);
        CheckGoalLine(*MatchBall);
    }
    if (NetMotionRemaining > 0.0f)
    {
        SimulateNet(DeltaSeconds);
    }
}

void AFootballGoal::CheckGoalLine(const AFootballBall& Ball)
{
    const FVector Center = GetActorTransform().InverseTransformPosition(Ball.GetActorLocation());
    const double Radius = Ball.GetRadius();
    if (Center.X < -Radius)
    {
        bCanScore = true;
    }
    if (bCanScore && PreviousBallCenter.X < Radius && Center.X >= Radius)
    {
        const double Alpha = (Radius - PreviousBallCenter.X) / (Center.X - PreviousBallCenter.X);
        const FVector Crossing = FMath::Lerp(PreviousBallCenter, Center, Alpha);
        if (FMath::Abs(Crossing.Y) + Radius <= MouthHalfWidth && Crossing.Z >= 0.0 && Crossing.Z + Radius <= MouthHeight)
        {
            ++GoalCount;
            LastGoalTime = GetWorld()->GetTimeSeconds();
            bCanScore = false;
        }
    }
    PreviousBallCenter = Center;
}

TOptional<AFootballGoal::FNetContact> AFootballGoal::SweepNet(const FVector& Start, const FVector& End, double Radius) const
{
    TOptional<FNetContact> Contact;
    FBox Path(ForceInit);
    Path += Start;
    Path += End;
    Path = Path.ExpandBy(Radius + 2.0);

    for (int32 PanelIndex = 0; PanelIndex < Panels.Num(); ++PanelIndex)
    {
        const FNetPanel& Panel = Panels[PanelIndex];
        if (!Panel.RestBounds.ExpandBy(MaxNetTravel).Intersect(Path)
            || ActiveContacts.ContainsByPredicate([PanelIndex](const FNetContact& Active) { return Active.PanelIndex == PanelIndex; }))
        {
            continue;
        }
        const auto CheckTriangle = [&](int32 A, int32 B, int32 C)
        {
            const FVector& P0 = Panel.Vertices[A];
            const FVector& P1 = Panel.Vertices[B];
            const FVector& P2 = Panel.Vertices[C];
            FVector Normal = FVector::CrossProduct(P1 - P0, P2 - P0).GetSafeNormal();
            if (Normal.IsNearlyZero())
            {
                return;
            }
            if (FVector::DotProduct(Normal, Panel.Normal) < 0.0)
            {
                Normal *= -1.0;
            }
            const double SignedStart = FVector::DotProduct(Start - P0, Normal);
            const double Side = SignedStart >= 0.0 ? 1.0 : -1.0;
            const double StartDistance = SignedStart * Side;
            const double EndDistance = FVector::DotProduct(End - P0, Normal) * Side;
            if (EndDistance >= Radius || EndDistance >= StartDistance || StartDistance < Radius - 3.0)
            {
                return;
            }
            const double Fraction = FMath::Max(0.0, (StartDistance - Radius) / (StartDistance - EndDistance));
            if (Contact && Fraction >= Contact->SweepTime)
            {
                return;
            }
            const FVector Point = FMath::Lerp(Start, End, Fraction) - Normal * (Side * Radius);
            const FVector Closest = FMath::ClosestPointOnTriangleToPoint(Point, P0, P1, P2);
            if (FVector::DistSquared(Point, Closest) <= 9.0)
            {
                const FVector SurfaceOffset = (Knots[Panel.KnotIndices[A]].Offset + Knots[Panel.KnotIndices[B]].Offset
                    + Knots[Panel.KnotIndices[C]].Offset) / 3.0;
                Contact = FNetContact{Closest - SurfaceOffset, -Side * Normal, Fraction, PanelIndex};
            }
        };
        const int32 Stride = Panel.Columns + 1;
        for (int32 Row = 0; Row < Panel.Rows; ++Row)
        {
            for (int32 Column = 0; Column < Panel.Columns; ++Column)
            {
                const int32 A = Row * Stride + Column;
                const int32 B = A + 1;
                const int32 C = A + Stride;
                CheckTriangle(A, B, C);
                CheckTriangle(B, C + 1, C);
            }
        }
    }
    return Contact;
}

void AFootballGoal::ApplyNetContact(AFootballBall& Ball, float DeltaSeconds)
{
    const FTransform Transform = GetActorTransform();
    FVector Center = Transform.InverseTransformPosition(Ball.GetActorLocation());
    if (FVector::DistSquared(Center, PreviousBallCenter) > FMath::Square(245.0))
    {
        ActiveContacts.Reset();
        return;
    }

    FVector Velocity = Transform.InverseTransformVectorNoScale(Ball.GetBallVelocity());
    const double Radius = Ball.GetRadius();
    for (int32 Sweep = 0; Sweep < 2; ++Sweep)
    {
        const TOptional<FNetContact> NewContact = SweepNet(PreviousBallCenter, Center, Radius);
        if (!NewContact)
        {
            break;
        }
        const double InwardSpeed = FVector::DotProduct(Velocity, NewContact->PushDirection);
        if (InwardSpeed <= 1.0)
        {
            break;
        }
        ActiveContacts.Add(*NewContact);
        ++NetHitCount;
        const double Strength = FMath::Min(InwardSpeed * 0.65, 1510.0);
        for (FNetKnot& Knot : Knots)
        {
            if (!Knot.bPinned)
            {
                const double Spread = FMath::Exp(-FVector::DistSquared(Knot.Rest, NewContact->RestPoint) / 7900.0);
                Knot.Velocity += NewContact->PushDirection * (Strength * Spread);
            }
        }
    }

    const double Step = FMath::Min(DeltaSeconds, 0.045f);
    float AngularRetention = 1.0f;
    for (int32 Index = ActiveContacts.Num() - 1; Index >= 0; --Index)
    {
        const FNetContact& Contact = ActiveContacts[Index];
        const FVector& Normal = Contact.PushDirection;
        const FVector Offset = Center - Contact.RestPoint;
        const double Advance = FVector::DotProduct(Offset, Normal);
        const double Compression = Advance + Radius;
        const double NormalSpeed = FVector::DotProduct(Velocity, Normal);
        const FVector TangentOffset = Offset - Advance * Normal;
        if ((Compression < -0.5 && NormalSpeed <= 0.0) || (Compression < 0.35 && FMath::Abs(NormalSpeed) < 3.0)
            || TangentOffset.SizeSquared() > FMath::Square(195.0))
        {
            ActiveContacts.RemoveAtSwap(Index, 1, EAllowShrinking::No);
            continue;
        }

        const double Stretch = FMath::Clamp(Compression, 0.0, static_cast<double>(MaxStretch));
        PeakNetCompression = FMath::Max(PeakNetCompression, static_cast<float>(Stretch));
        NetMotionRemaining = 3.6f;

        // The ball gives the cords room to stretch before the net returns energy and sheds spin.
        const double SpringSpeed = (NormalSpeed - Stretch * 330.0 * Step) * FMath::Exp(-21.0 * Step);
        // A glancing shot can drag the side cords toward the rear seam as well as stretching them outward.
        const bool bSideNet = FMath::Abs(Panels[Contact.PanelIndex].Normal.Y) > 0.5;
        const double SlidingDrag = bSideNet ? 9.5 : 2.7;
        const FVector SlidingVelocity = (Velocity - Normal * NormalSpeed) * FMath::Exp(-SlidingDrag * Step);
        Velocity = SlidingVelocity + Normal * SpringSpeed;
        AngularRetention *= FMath::Exp(-5.0 * Step);
        if (Compression > MaxStretch)
        {
            Center -= Normal * (Compression - MaxStretch);
            Ball.SetActorLocation(Transform.TransformPosition(Center), false, nullptr, ETeleportType::TeleportPhysics);
        }

        const FVector PressPoint = Contact.RestPoint + TangentOffset;
        for (FNetKnot& Knot : Knots)
        {
            if (!Knot.bPinned)
            {
                const double Spread = FMath::Exp(-FVector::DistSquared(Knot.Rest, PressPoint) / 4200.0);
                const double Press = FMath::Max(0.0, Stretch - FVector::DotProduct(Knot.Offset, Normal));
                Knot.Velocity += Normal * (Press * Spread * 135.0 * Step);
            }
        }
    }
    if (AngularRetention < 1.0f)
    {
        Ball.ApplyNetResistance(Transform.TransformVectorNoScale(Velocity), AngularRetention);
    }
}

void AFootballGoal::SimulateNet(float DeltaSeconds)
{
    NetMotionRemaining -= DeltaSeconds;
    const int32 Substeps = FMath::Clamp(FMath::CeilToInt(DeltaSeconds * 120.0f), 1, 8);
    const float Step = FMath::Min(DeltaSeconds / Substeps, 1.0f / 120.0f);
    for (int32 Substep = 0; Substep < Substeps; ++Substep)
    {
        for (FNetKnot& Knot : Knots)
        {
            if (!Knot.bPinned)
            {
                FVector Pull = FVector::ZeroVector;
                for (const int32 Neighbor : Knot.Neighbors)
                {
                    Pull += Knots[Neighbor].Offset - Knot.Offset;
                }
                Knot.Velocity += (Pull * 315.0 - Knot.Offset * 57.0 - Knot.Velocity * 3.2) * Step;
            }
        }
        for (FNetKnot& Knot : Knots)
        {
            if (!Knot.bPinned)
            {
                Knot.Offset = (Knot.Offset + Knot.Velocity * Step).GetClampedToMaxSize(MaxNetTravel);
                Knot.Offset.Z = FMath::Max(Knot.Offset.Z, -Knot.Rest.Z);
            }
        }
    }

    if (NetMotionRemaining <= 0.0f)
    {
        for (FNetKnot& Knot : Knots)
        {
            Knot.Offset = FVector::ZeroVector;
            Knot.Velocity = FVector::ZeroVector;
        }
    }

    const bool bUseImportedModel = ImportedNet->GetStaticMesh() != nullptr;
    for (int32 Section = 0; Section < Panels.Num(); ++Section)
    {
        FNetPanel& Panel = Panels[Section];
        for (int32 Index = 0; Index < Panel.Vertices.Num(); ++Index)
        {
            const FNetKnot& Knot = Knots[Panel.KnotIndices[Index]];
            Panel.Vertices[Index] = Knot.Rest + Knot.Offset;
        }
        if (!bUseImportedModel)
        {
            UpdateCords(Panel);
            Net->UpdateMeshSection_LinearColor(Section, Panel.CordVertices, Panel.CordNormals, {}, {}, {});
        }
    }
    UploadNetDeformation();
}
