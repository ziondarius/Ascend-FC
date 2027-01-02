#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendFootballPitch.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UPrimitiveComponent;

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
    virtual void Tick(float DeltaSeconds) override;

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
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> NegativeGoalZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> PositiveGoalZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> OutOfBoundsZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> OtherOutOfBoundsZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> NegativeEndZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> PositiveEndZone;

    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Turf;
    UPROPERTY() TObjectPtr<class UMaterialInterface> TurfMaterial;
    UPROPERTY() TObjectPtr<class UAscendGoalNet> PositiveNet;
    UPROPERTY() TObjectPtr<class UAscendGoalNet> NegativeNet;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> PlayerBarriers;
    TWeakObjectPtr<class AAscendBall> MatchBall;
    float GoalResetRemaining = 0.f;
#if !UE_BUILD_SHIPPING
    void FireNetShot(APlayerController& Controller, AAscendBall& Ball, float Sign);
    TWeakObjectPtr<AActor> PreviousView;
    float ShotRemaining = 0.f;
#endif
    TSet<TWeakObjectPtr<AActor>> OutsidePlayers;
    void BuildPitch();
    void AddMarking(FVector Center, FVector Size, float Yaw = 0.0f);
    void AddBarrier(FVector Center, FVector Size);
    void AddGoalFrame(FVector Center, FVector Size);
    void AddLineBetween(FVector A, FVector B, float Thickness = 10.0f);
    void ResetBall(class AAscendBall* Ball);
    void ResetMatchBall(AActor* Player);
};
