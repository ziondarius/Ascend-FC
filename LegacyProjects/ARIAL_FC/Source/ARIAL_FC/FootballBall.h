#pragma once

#include "GameFramework/Actor.h"
#include "FootballBall.generated.h"

class USphereComponent;
class UStaticMeshComponent;

UCLASS()
class ARIAL_FC_API AFootballBall : public AActor
{
    GENERATED_BODY()

public:
    AFootballBall();

    FVector GetBallVelocity() const;
    float GetRadius() const;
    bool IsOnGround() const { return bOnGround; }
    void Tap(const FVector& Direction, float Speed, const FVector& ContactPoint);
    void GuideRoll(const FVector& TargetVelocity, float MaxAcceleration);
    void ApplyNetResistance(const FVector& Velocity, float AngularRetention);
    void SettleRoll();
    void ResetBall();

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY(VisibleAnywhere, Category="Ball")
    TObjectPtr<USphereComponent> Body;

    UPROPERTY(VisibleAnywhere, Category="Ball")
    TObjectPtr<UStaticMeshComponent> Mesh;

    UPROPERTY(EditAnywhere, Category="Ball", meta=(ClampMin="0.0"))
    float RollingResistance = 2.0f;

    FTransform SpawnTransform;
    bool bOnGround = false;
};
