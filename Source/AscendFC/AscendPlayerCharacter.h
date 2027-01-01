#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AscendPlayerCharacter.generated.h"

enum class EAscendTurnPhase : uint8 { None, WaitingForTouch, Sweeping };

struct FAscendDribbleTurn
{
    EAscendTurnPhase Phase=EAscendTurnPhase::None;
    FVector StartFacing=FVector::ForwardVector;
    FVector Goal=FVector::ForwardVector;
    float Angle=0.f, TargetAngle=0.f, Progress=0.f, BodyProgress=0.f;
    float Elapsed=0.f, Duration=0.2f, Sharpness=0.f, LastBodyAngle=0.f;
    float BallStartAngle=0.f, BallStartRadius=0.f;
    FVector EntryVelocity=FVector::ZeroVector, PivotOffset=FVector::ZeroVector;
    FVector PlantLocation=FVector::ZeroVector;
    FQuat PlantRotation=FQuat::Identity;
    bool bPlantLeft=false;
};

UCLASS()
class ASCENDFC_API AAscendPlayerCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    AAscendPlayerCharacter();
    virtual void BeginPlay() override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void Tick(float DeltaSeconds) override;
    class AAscendBall* GetDribbledBall() const;
    const FAscendDribbleTurn& GetDribbleTurn() const { return Turn; }
    void StartBallSweep(FVector BallPosition);
    float GetLowPose() const { return LowPose; }
    float GetSprintPose() const { return SprintPose; }
    FVector GetDribbleHeading() const;
    static FVector CalculatePracticeShotVelocity(const FVector& Direction);
    static float CalculateBroadcastArmLength(float BallSeparation, float BaseDistance);
    void MovePracticeSpawn(const FTransform& Transform);
protected:
    TWeakObjectPtr<class AAscendBall> ControlledBall;
    void MoveForward(float Value);
    void MoveRight(float Value);
    void SetSlowControl(float Value);
    void SetSprint(float Value);
    void Shoot();
    void ResetPractice();
    void UpdateShot();
    void UpdateMovementSpeed();
    FVector GetMovementIntent() const;
    void UpdateDribbleTurn(float Delta);
    void UpdateLocomotionAnimation(float Delta);
    void UpdateTacticalCamera(float Delta);
    UPROPERTY(EditDefaultsOnly, Category="Football|Animation") TObjectPtr<class UBlendSpace> LocomotionBlendSpace;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class USpringArmComponent> CameraBoom;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UCameraComponent> BroadcastCamera;
    UPROPERTY(EditAnywhere, Category="Football|Camera") float TacticalDistance=4920.f;
    UPROPERTY(EditAnywhere, Category="Football|Camera") float TacticalPitch=-21.f;
    UPROPERTY(EditAnywhere, Category="Football|Camera") float TacticalFOV=48.f;
    UPROPERTY(EditAnywhere, Category="Football|Movement") float RunSpeed=420.f;
    UPROPERTY(EditAnywhere, Category="Football|Movement") float SprintSpeed=650.f;
    UPROPERTY(EditAnywhere, Category="Football|Movement") float SlowSpeed=220.f;
    FAscendDribbleTurn Turn;
    TWeakObjectPtr<class AAscendBall> ShotBall;
    FTransform PracticeSpawnTransform;
    FVector ShotDirection=FVector::ForwardVector;
    double ShotStartedAt=-10.0;
    bool bShotInProgress=false, bShotStruck=false;
    float ForwardInput=0.f, RightInput=0.f, SlowAmount=0.f, SprintAmount=0.f;
    float LowPose=0.f, SprintPose=0.f, SmoothedSpeed=0.f, SmoothedDirection=0.f;
    bool bLocomotionStarted=false, bCameraFocusInitialized=false;
    FVector SmoothedCameraFocus=FVector::ZeroVector;
};
