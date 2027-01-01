#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendFootballPitch.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UPrimitiveComponent;
class AAscendBall;

UENUM(BlueprintType)
enum class EAscendGoalEnd : uint8 { NegativeX, PositiveX };

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAscendGoalEvent, AActor*, Ball, EAscendGoalEnd, GoalEnd);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAscendOutEvent, AActor*, Actor);

UCLASS()
class ASCENDFC_API AAscendFootballPitch : public AActor
{
    GENERATED_BODY()
public:
    AAscendFootballPitch();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    void ResetPractice();
    int32 GetGoalCount() const { return GoalCount; }
    double GetLastGoalTime() const { return LastGoalTime; }
    int32 GetNetHitCount() const { return NetHitCount; }
    float GetNetDeflection() const { return FMath::Max(NetPulse[0],NetPulse[1])*90.f; }
    static bool IsGoalPosition(const FVector& LocalBallCenter, float FieldHalfLength,
        float BallRadius, EAscendGoalEnd& OutEnd);
    static bool HasCrossedGoalLine(const FVector& PreviousBallCenter, const FVector& CurrentBallCenter,
        float FieldHalfLength, float BallRadius, EAscendGoalEnd& OutEnd);

    UPROPERTY(BlueprintAssignable, Category="Pitch|Events") FAscendGoalEvent OnGoalScored;
    UPROPERTY(BlueprintAssignable, Category="Pitch|Events") FAscendOutEvent OnOutOfBounds;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pitch|Dimensions", meta=(ClampMin="90", ClampMax="120")) float LengthMeters = 105.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pitch|Dimensions", meta=(ClampMin="45", ClampMax="90")) float WidthMeters = 68.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pitch|Dimensions", meta=(ClampMin="3", ClampMax="12")) float RunoffMeters = 5.0f;

protected:
    UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Ground;
    UPROPERTY() TObjectPtr<class UMaterialInterface> ShapeMaterial;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Markings;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> BoundaryAndGoalCollision;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> GoalFrame;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> GoalNetVisual;
    UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<USceneComponent>> ImportedGoalRoots;
    UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> ImportedGoalFrames;
    UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> ImportedGoalSupports;
    UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> ImportedGoalNets;
    UPROPERTY(Transient) TArray<TObjectPtr<class UTexture2D>> NetDisplacements;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> NegativeGoalZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> PositiveGoalZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> OutOfBoundsZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> OtherOutOfBoundsZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> NegativeEndZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> PositiveEndZone;

    TSet<TWeakObjectPtr<AActor>> OutsidePlayers;
    TSet<TWeakObjectPtr<AAscendBall>> ScoredBalls;
    TMap<TWeakObjectPtr<AAscendBall>,FVector> PreviousBallPositions;
    struct FNetCordVisual
    {
        int32 InstanceIndex = INDEX_NONE;
        FTransform RestTransform;
        FVector Outward = FVector::ZeroVector;
        float Weight = 0.f;
        int32 GoalIndex = 0;
    };
    TArray<FNetCordVisual> NetCords;
    float NetPulse[2] = {0.f,0.f};
    float NetWaveAge[2] = {0.f,0.f};
    bool bNetVisualDirty = false;
    int32 GoalCount = 0;
    int32 NetHitCount = 0;
    double LastGoalTime = -100.0;
    void BuildPitch();
    void AddMarking(FVector Center, FVector Size, float Yaw = 0.0f);
    void AddBarrier(FVector Center, FVector Size);
    void AddGoalFrame(FVector Center, FVector Size);
    void AddNetCord(FVector A, FVector B, FVector Outward, float Weight, int32 GoalIndex);
    void AddLineBetween(FVector A, FVector B, float Thickness = 10.0f);
    void ResetBall(class AAscendBall* Ball);
    void ResetMatchBall(AActor* Player);
    void UpdateGoalNet(float DeltaSeconds);
    void UploadNetDeformation(int32 GoalIndex);
    UFUNCTION() void HandleBoundaryHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);
};
