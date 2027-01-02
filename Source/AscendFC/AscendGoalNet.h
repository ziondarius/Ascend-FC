#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "AscendGoalNet.generated.h"

class AAscendBall;

// ARIAL FC's procedural cord mesh and shared spring grid, in goal-local space.
UCLASS()
class ASCENDFC_API UAscendGoalNet : public UProceduralMeshComponent
{
    GENERATED_BODY()

public:
    UAscendGoalNet(const FObjectInitializer& ObjectInitializer);
    void BuildNet(UMaterialInterface* CordMaterial);
    void Advance(AAscendBall* Ball, float DeltaSeconds);
    void ResetContact();

private:
    enum class ENetPanel : uint8 { Back, Left, Right, Roof };

    struct FNetKnot
    {
        FVector Rest = FVector::ZeroVector;
        FVector Offset = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
        TArray<int32, TInlineAllocator<4>> Neighbors;
        bool bPinned = false;
    };

    struct FNetPanel
    {
        FVector Normal;
        int32 Columns = 0;
        int32 Rows = 0;
        FBox RestBounds = FBox(ForceInit);
        TArray<int32> KnotIndices;
        TArray<FVector> Vertices;
        TArray<FVector> CordVertices;
        TArray<FVector> CordNormals;
    };

    struct FNetContact
    {
        FVector RestPoint;
        FVector PushDirection;
        double SweepTime;
        int32 PanelIndex;
    };

    void BuildPanel(ENetPanel Part, TMap<FIntVector, int32>& ExistingKnots);
    FVector GetRestKnot(ENetPanel Part, double U, double V) const;
    void UpdateCords(FNetPanel& Panel) const;
    void SimulateNet(float DeltaSeconds);
    TOptional<FNetContact> SweepNet(const FVector& Start, const FVector& End, double Radius) const;
    void ApplyNetContact(AAscendBall& Ball, float DeltaSeconds);

    TArray<FNetPanel> Panels;
    TArray<FNetKnot> Knots;
    TArray<FNetContact, TInlineAllocator<4>> ActiveContacts;
    FVector PreviousBallCenter = FVector::ZeroVector;
    float NetMotionRemaining = 0.0f;
    bool bTracking = false;
};
