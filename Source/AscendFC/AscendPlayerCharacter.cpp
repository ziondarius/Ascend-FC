#include "AscendPlayerCharacter.h"
#include "AscendBall.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"

AAscendPlayerCharacter::AAscendPlayerCharacter()
{
    PrimaryActorTick.bCanEverTick=true;GetCapsuleComponent()->SetCapsuleSize(42,96);
    GetCharacterMovement()->MaxWalkSpeed=WalkSpeed;GetCharacterMovement()->bOrientRotationToMovement=true;GetCharacterMovement()->RotationRate=FRotator(0,500,0);
    bUseControllerRotationYaw=false;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if(Manny.Succeeded()){GetMesh()->SetSkeletalMesh(Manny.Object);GetMesh()->SetRelativeLocation(FVector(0,0,-92));GetMesh()->SetRelativeRotation(FRotator(0,-90,0));}
    static ConstructorHelpers::FObjectFinder<UBlendSpace> BlendSpace(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/BS_Idle_Walk_Run.BS_Idle_Walk_Run"));
    if(BlendSpace.Succeeded())LocomotionBlendSpace=BlendSpace.Object;
    CameraBoom=CreateDefaultSubobject<USpringArmComponent>(TEXT("TacticalCameraBoom"));CameraBoom->SetupAttachment(RootComponent);CameraBoom->TargetArmLength=TacticalDistance;CameraBoom->SetRelativeRotation(FRotator(TacticalPitch,90,0));CameraBoom->SetUsingAbsoluteRotation(true);CameraBoom->bUsePawnControlRotation=false;CameraBoom->bDoCollisionTest=false;
    BroadcastCamera=CreateDefaultSubobject<UCameraComponent>(TEXT("BroadcastCamera"));BroadcastCamera->SetupAttachment(CameraBoom);
    BroadcastCamera->FieldOfView=TacticalFOV;
}
void AAscendPlayerCharacter::SetupPlayerInputComponent(UInputComponent* Input){Super::SetupPlayerInputComponent(Input);Input->BindAxis(TEXT("MoveForward"),this,&AAscendPlayerCharacter::MoveForward);Input->BindAxis(TEXT("MoveRight"),this,&AAscendPlayerCharacter::MoveRight);Input->BindAxis(TEXT("SlowControl"),this,&AAscendPlayerCharacter::SetSlowControl);Input->BindAxis(TEXT("Sprint"),this,&AAscendPlayerCharacter::SetSprint);}
void AAscendPlayerCharacter::MoveForward(float V){if(Controller&&FMath::Abs(V)>.08f)AddMovementInput(FVector::RightVector,V);}
void AAscendPlayerCharacter::MoveRight(float V){if(Controller&&FMath::Abs(V)>.08f)AddMovementInput(-FVector::ForwardVector,V);}
void AAscendPlayerCharacter::SetSlowControl(float V){SlowAmount=FMath::Clamp(V,0.f,1.f);UpdateMovementSpeed();}
void AAscendPlayerCharacter::SetSprint(float V){SprintAmount=FMath::Clamp(V,0.f,1.f);UpdateMovementSpeed();}
void AAscendPlayerCharacter::UpdateMovementSpeed(){GetCharacterMovement()->MaxWalkSpeed=SlowAmount>.35f?FMath::Lerp(WalkSpeed,SlowSpeed,SlowAmount):FMath::Lerp(WalkSpeed,SprintSpeed,SprintAmount);}
void AAscendPlayerCharacter::UpdateLocomotionAnimation(float Delta)
{
    if(!LocomotionBlendSpace)return;
    if(!bLocomotionStarted){GetMesh()->PlayAnimation(LocomotionBlendSpace,true);bLocomotionStarted=true;}
    const FVector Velocity=GetVelocity();const float Speed=Velocity.Size2D();
    const float Direction=Speed>10.f?FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Velocity,GetActorRightVector()),FVector::DotProduct(Velocity,GetActorForwardVector()))):0.f;
    SmoothedSpeed=FMath::FInterpTo(SmoothedSpeed,Speed,Delta,8.f);
    SmoothedDirection=FMath::UnwindDegrees(SmoothedDirection+FMath::FindDeltaAngleDegrees(SmoothedDirection,Direction)*FMath::Clamp(Delta*8.f,0.f,1.f));
    FVector BlendInput=FVector::ZeroVector;
    for(int32 Axis=0;Axis<2;++Axis){const FBlendParameter P=LocomotionBlendSpace->GetAxisParameter(Axis);BlendInput[Axis]=FMath::Clamp(P.DisplayName.Contains(TEXT("Speed"))?SmoothedSpeed:SmoothedDirection,P.Min,P.Max);}
    if(UAnimSingleNodeInstance* Anim=GetMesh()->GetSingleNodeInstance())
    {
        Anim->SetBlendSpacePosition(BlendInput);
        // Increase cadence gradually above the template's running speed.
        Anim->SetPlayRate(FMath::Clamp(Speed/520.f,1.f,1.25f));
    }
    const float SprintLean=FMath::GetMappedRangeValueClamped(FVector2D(WalkSpeed,SprintSpeed),FVector2D(3,11),Speed);
    const float TargetLean=Speed<30.f?0.f:SprintLean;
    const FVector Acceleration=(Velocity-PreviousVelocity)/FMath::Max(Delta,0.001f);
    PreviousVelocity=Velocity;
    const float Lateral=FVector::DotProduct(Acceleration,GetActorRightVector());
    const float Braking=FVector::DotProduct(Acceleration,GetActorForwardVector());
    ForwardLean=FMath::FInterpTo(ForwardLean,FMath::Clamp(TargetLean+Braking/350.f,-3.f,14.f),Delta,6.f);
    SideLean=FMath::FInterpTo(SideLean,FMath::Clamp(Lateral/250.f,-7.f,7.f),Delta,5.f);
    GetMesh()->SetRelativeRotation(FRotator(-ForwardLean,0,SideLean).Quaternion()*FRotator(0,-90,0).Quaternion());
}
void AAscendPlayerCharacter::UpdateTacticalCamera(float Delta)
{
    CameraBoom->SetWorldRotation(FRotator(TacticalPitch,90.f,0.f));
    BroadcastCamera->SetFieldOfView(TacticalFOV);
    FVector Focus=GetActorLocation();Focus.Z-=55.f;
    const FVector Velocity=GetVelocity();Focus+=FVector(Velocity.X,Velocity.Y,0).GetClampedToMaxSize(650.f)*0.35f;
    float Separation=0.f;
    for(TActorIterator<AAscendBall>It(GetWorld());It;++It){const FVector D=(*It)->GetActorLocation()-GetActorLocation();const float Dist=D.Size2D();if(Dist<2200.f){Focus+=FVector(D.X,D.Y,0).GetClampedToMaxSize(1000.f)*0.32f;Separation=Dist;break;}}
    if(!bCameraFocusInitialized){SmoothedCameraFocus=Focus;bCameraFocusInitialized=true;}
    SmoothedCameraFocus=FMath::VInterpTo(SmoothedCameraFocus,Focus,Delta,5.f);CameraBoom->TargetOffset=SmoothedCameraFocus-GetActorLocation();
    const float Zoom=TacticalDistance+FMath::GetMappedRangeValueClamped(FVector2D(0,1600),FVector2D(0,850),Separation);
    CameraBoom->TargetArmLength=FMath::FInterpTo(CameraBoom->TargetArmLength,Zoom,Delta,3.f);
}
void AAscendPlayerCharacter::Tick(float Delta){Super::Tick(Delta);if(!GetWorld())return;UpdateLocomotionAnimation(Delta);UpdateTacticalCamera(Delta);for(TActorIterator<AAscendBall>It(GetWorld());It;++It){AAscendBall*Ball=*It;if(!Ball->IsDribbled()&&FVector::DistSquared2D(GetActorLocation(),Ball->GetActorLocation())<FMath::Square(120.f)){Ball->BeginDribble(this);break;}}}
