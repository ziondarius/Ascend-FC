#pragma once

#include "GameFramework/Actor.h"
#include "FootballGoal.generated.h"

class AFootballBall;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMeshComponent;
class UTexture2D;

UCLASS()
class ARIAL_FC_API AFootballGoal : public AActor
{
    GENERATED_BODY()

public:
    AFootballGoal();

    int32 GetGoalCount() const { return GoalCount; }
    double GetLastGoalTime() const { return LastGoalTime; }
    int32 GetNetHitCount() const { return NetHitCount; }
    float GetNetDeflection() const;
    float GetPeakNetCompression() const { return PeakNetCompression; }

    UFUNCTION(BlueprintPure, Category="Goal")
    void GetNetPanelGrid(int32 PanelIndex, TArray<FVector>& RestPositions, FIntPoint& GridSize, FIntPoint& TextureSize, int32& FirstTextureRow) const;

protected:
    virtual void PostRegisterAllComponents() override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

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

    void BuildNet();
    void BuildPanel(ENetPanel Part, TMap<FIntVector, int32>& ExistingKnots);
    FVector GetRestKnot(ENetPanel Part, double U, double V) const;
    void UpdateCords(FNetPanel& Panel) const;
    void SimulateNet(float DeltaSeconds);
    void InitializeNetDeformation();
    void UploadNetDeformation();
    void CheckGoalLine(const AFootballBall& Ball);
    TOptional<FNetContact> SweepNet(const FVector& Start, const FVector& End, double Radius) const;
    void ApplyNetContact(AFootballBall& Ball, float DeltaSeconds);

    UPROPERTY(Transient, VisibleAnywhere, Category="Goal")
    TObjectPtr<UProceduralMeshComponent> Net;

    UPROPERTY(Transient, VisibleAnywhere, Category="Goal")
    TObjectPtr<UProceduralMeshComponent> NetCollision;

    UPROPERTY(VisibleAnywhere, Category="Goal")
    TArray<TObjectPtr<UStaticMeshComponent>> Frame;

    UPROPERTY(VisibleAnywhere, Category="Goal")
    TObjectPtr<UStaticMeshComponent> ImportedFrame;

    UPROPERTY(VisibleAnywhere, Category="Goal")
    TObjectPtr<UStaticMeshComponent> ImportedSupports;

    UPROPERTY(VisibleAnywhere, Category="Goal")
    TObjectPtr<UStaticMeshComponent> ImportedNet;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> NetDisplacement;

    UPROPERTY(EditAnywhere, Category="Goal")
    TObjectPtr<UMaterialInterface> FrameMaterial;

    UPROPERTY(EditAnywhere, Category="Goal")
    TObjectPtr<UMaterialInterface> NetMaterial;

    UPROPERTY(EditInstanceOnly, Category="Goal")
    TObjectPtr<AFootballBall> MatchBall;

    TArray<FNetPanel> Panels;
    TArray<FNetKnot> Knots;
    TArray<FNetContact, TInlineAllocator<4>> ActiveContacts;
    FVector PreviousBallCenter = FVector::ZeroVector;
    float NetMotionRemaining = 0.0f;
    float PeakNetCompression = 0.0f;
    double LastGoalTime = -100.0;
    int32 GoalCount = 0;
    int32 NetHitCount = 0;
    bool bCanScore = true;
};
