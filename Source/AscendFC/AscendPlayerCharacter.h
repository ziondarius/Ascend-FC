#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AscendPlayerCharacter.generated.h"

UCLASS()
class ASCENDFC_API AAscendPlayerCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    AAscendPlayerCharacter();
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void Tick(float DeltaSeconds) override;
protected:
    void MoveForward(float Value);
    void MoveRight(float Value);
    void SetSlowControl(float Value);
    void SetSprint(float Value);
    void UpdateMovementSpeed();
    void UpdateLocomotionAnimation(float DeltaSeconds);
    void UpdateTacticalCamera(float DeltaSeconds);
    UPROPERTY(EditDefaultsOnly, Category="Football|Animation") TObjectPtr<class UBlendSpace> LocomotionBlendSpace;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class USpringArmComponent> CameraBoom;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UCameraComponent> BroadcastCamera;
    UPROPERTY(EditAnywhere, Category="Football|Camera") float TacticalDistance=3900.f;
    UPROPERTY(EditAnywhere, Category="Football|Camera") float TacticalPitch=-55.f;
    UPROPERTY(EditAnywhere, Category="Football|Camera") float TacticalFOV=58.f;
    FVector SmoothedCameraFocus=FVector::ZeroVector;
    bool bCameraFocusInitialized=false;
    bool bLocomotionStarted=false;
    float SmoothedSpeed=0.f, SmoothedDirection=0.f, ForwardLean=0.f, SideLean=0.f;
    FVector PreviousVelocity=FVector::ZeroVector;
    UPROPERTY(EditAnywhere, Category="Football|Movement") float WalkSpeed=420.0f;
    UPROPERTY(EditAnywhere, Category="Football|Movement") float SprintSpeed=650.0f;
    UPROPERTY(EditAnywhere, Category="Football|Movement") float SlowSpeed=220.0f;
    float SlowAmount=0, SprintAmount=0;
};
