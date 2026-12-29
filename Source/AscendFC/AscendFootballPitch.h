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

    UPROPERTY(BlueprintAssignable, Category="Pitch|Events") FAscendGoalEvent OnGoalScored;
    UPROPERTY(BlueprintAssignable, Category="Pitch|Events") FAscendOutEvent OnOutOfBounds;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pitch|Dimensions", meta=(ClampMin="90", ClampMax="120")) float LengthMeters = 105.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pitch|Dimensions", meta=(ClampMin="45", ClampMax="90")) float WidthMeters = 68.0f;

protected:
    UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Ground;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Markings;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> BoundaryAndGoalCollision;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> GoalFrame;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> NegativeGoalZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> PositiveGoalZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> OutOfBoundsZone;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> OtherOutOfBoundsZone;

    UFUNCTION() void HandleNegativeGoal(UPrimitiveComponent* Overlapped, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);
    UFUNCTION() void HandlePositiveGoal(UPrimitiveComponent* Overlapped, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);
    UFUNCTION() void HandleOut(UPrimitiveComponent* Overlapped, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);
    UFUNCTION() void HandleBoundaryHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
    void BuildPitch();
    void AddMarking(FVector Center, FVector Size, float Yaw = 0.0f);
    void AddBarrier(FVector Center, FVector Size);
    void AddGoalFrame(FVector Center, FVector Size);
    void AddLineBetween(FVector A, FVector B, float Thickness = 10.0f);
    void HandleGoal(AActor* OtherActor, EAscendGoalEnd End);
};
