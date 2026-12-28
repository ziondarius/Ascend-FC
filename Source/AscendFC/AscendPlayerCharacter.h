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
    void UseTopDownCamera();
    void UseThirdPersonCamera();
    void UpdateLocomotionAnimation();
    UPROPERTY(EditDefaultsOnly, Category="Football|Animation") TObjectPtr<class UAnimSequence> IdleAnimation;
    UPROPERTY(EditDefaultsOnly, Category="Football|Animation") TObjectPtr<class UAnimSequence> WalkAnimation;
    UPROPERTY(EditDefaultsOnly, Category="Football|Animation") TObjectPtr<class UAnimSequence> JogAnimation;
    UPROPERTY(Transient) TObjectPtr<class UAnimSequence> CurrentLocomotion;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class USpringArmComponent> CameraBoom;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UCameraComponent> BroadcastCamera;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class USpringArmComponent> ThirdPersonBoom;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UCameraComponent> ThirdPersonCamera;
    UPROPERTY(EditAnywhere, Category="Football|Movement") float WalkSpeed=420.0f;
    UPROPERTY(EditAnywhere, Category="Football|Movement") float SprintSpeed=650.0f;
    UPROPERTY(EditAnywhere, Category="Football|Movement") float SlowSpeed=220.0f;
    float SlowAmount=0, SprintAmount=0;
};
