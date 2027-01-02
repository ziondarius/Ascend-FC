#pragma once

#include "GameFramework/Character.h"
#include "FootballPlayer.generated.h"

class AFootballBall;
class UCameraComponent;
class USpringArmComponent;
struct FFootballAnimationPose;

UCLASS()
class ARIAL_FC_API AFootballPlayer : public ACharacter
{
    GENERATED_BODY()

public:
    explicit AFootballPlayer(const FObjectInitializer& ObjectInitializer);

    bool GetFootballAnimationPose(FFootballAnimationPose& Pose) const;
    double GetLastShotContactGap() const { return LastShotContactGap; }

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
    void MoveForward(float AxisValue);
    void MoveRight(float AxisValue);
    void Shoot();
    void ResetPractice();
    bool IsShooting() const;
    void UpdateShotMovement(float DeltaSeconds);
    void UpdateDribble(float DeltaSeconds);
    void UpdateCut(const FVector& Direction, const AFootballBall& PracticeBall, float DeltaSeconds);
    FVector PredictControlVelocity(const FVector& Direction, const FVector& BallOffset) const;

    UPROPERTY(VisibleAnywhere, Category="Camera")
    TObjectPtr<USpringArmComponent> CameraArm;

    UPROPERTY(VisibleAnywhere, Category="Camera")
    TObjectPtr<UCameraComponent> Camera;

    TWeakObjectPtr<AFootballBall> Ball;
    FTransform StartTransform;
    FVector PreviousBallCenter = FVector::ZeroVector;
    FVector PreviousBallOffset = FVector::ZeroVector;
    FVector PreviousShoeCenters[2][3] = {};
    FVector PreviousDirection = FVector::ZeroVector;
    FVector ShotDirection = FVector::ForwardVector;
    FVector ShotPlantToe = FVector::ZeroVector;
    FVector BallAtStrike = FVector::ZeroVector;
    bool bHavePreviousPose = false;
    bool bHasBallControl = false;
    double LastTouchTime = -1.0;
    double LastControlTime = -10.0;
    double LastPickupTime = -10.0;
    double LastShotTime = -1.0;
    double ShotStartedAt = -10.0;
    double LastShotContactGap = 0.0;
    float TimeWithoutInput = 0.0f;
    float CutTimeRemaining = 0.0f;
    float CutSide = 1.0f;
    float BodyLean = 0.0f;
    bool bShotPlanted = false;
    bool bShotStruck = false;
};
