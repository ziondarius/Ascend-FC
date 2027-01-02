#include "AscendGoalNet.h"
#include "AscendBall.h"
#include "Components/SphereComponent.h"

namespace AscendNet
{
constexpr float PostOffset = 366.0f;
constexpr float BarHeight = 244.0f;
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
}

using namespace AscendNet;

UAscendGoalNet::UAscendGoalNet(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCastShadow(true);
}

void UAscendGoalNet::BuildNet(UMaterialInterface* CordMaterial)
{
    ClearAllMeshSections();
    Panels.Reset();
    Knots.Reset();
    ResetContact();
    TMap<FIntVector, int32> ExistingKnots;
    for (const ENetPanel Part : {ENetPanel::Back, ENetPanel::Left, ENetPanel::Right, ENetPanel::Roof})
    {
        BuildPanel(Part, ExistingKnots);
        SetMaterial(Panels.Num() - 1, CordMaterial);
    }
}

void UAscendGoalNet::ResetContact()
{
    bTracking = false;
    ActiveContacts.Reset();
}

void UAscendGoalNet::Advance(AAscendBall* Ball, float DeltaSeconds)
{
    if (Ball && !Ball->IsDribbled())
    {
        if (bTracking)
        {
            ApplyNetContact(*Ball, DeltaSeconds);
        }
        PreviousBallCenter = GetComponentTransform().InverseTransformPosition(Ball->GetActorLocation());
        bTracking = true;
    }
    else
    {
        ResetContact();
    }
    if (NetMotionRemaining > 0.f)
    {
        SimulateNet(DeltaSeconds);
    }
}

FVector UAscendGoalNet::GetRestKnot(ENetPanel Part, double U, double V) const
{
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

void UAscendGoalNet::BuildPanel(ENetPanel Part, TMap<FIntVector, int32>& ExistingKnots)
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
    CreateMeshSection_LinearColor(Section, Panel.CordVertices, Triangles, Panel.CordNormals, {}, {}, {}, false);
}

void UAscendGoalNet::UpdateCords(FNetPanel& Panel) const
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

TOptional<UAscendGoalNet::FNetContact> UAscendGoalNet::SweepNet(const FVector& Start, const FVector& End, double Radius) const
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

void UAscendGoalNet::ApplyNetContact(AAscendBall& Ball, float DeltaSeconds)
{
    const FTransform Transform = GetComponentTransform();
    FVector Center = Transform.InverseTransformPosition(Ball.GetActorLocation());
    if (FVector::DistSquared(Center, PreviousBallCenter) > FMath::Square(245.0))
    {
        ActiveContacts.Reset();
        return;
    }

    FVector Velocity = Transform.InverseTransformVectorNoScale(Ball.GetBallVelocity());
    const double Radius = AAscendBall::Radius;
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
        UE_LOG(LogTemp, Verbose, TEXT("Net contact: %s, panel %d, speed %.0f cm/s"), *GetName(), NewContact->PanelIndex, InwardSpeed);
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
        Ball.Collision->SetPhysicsLinearVelocity(Transform.TransformVectorNoScale(Velocity));
        Ball.Collision->SetPhysicsAngularVelocityInRadians(Ball.Collision->GetPhysicsAngularVelocityInRadians() * AngularRetention);
    }
}

void UAscendGoalNet::SimulateNet(float DeltaSeconds)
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

    for (int32 Section = 0; Section < Panels.Num(); ++Section)
    {
        FNetPanel& Panel = Panels[Section];
        for (int32 Index = 0; Index < Panel.Vertices.Num(); ++Index)
        {
            const FNetKnot& Knot = Knots[Panel.KnotIndices[Index]];
            Panel.Vertices[Index] = Knot.Rest + Knot.Offset;
        }
        UpdateCords(Panel);
        UpdateMeshSection_LinearColor(Section, Panel.CordVertices, Panel.CordNormals, {}, {}, {});
    }
}
