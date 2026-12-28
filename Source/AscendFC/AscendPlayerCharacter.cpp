#include "AscendPlayerCharacter.h"
#include "AscendBall.h"
#include "Animation/AnimSequence.h"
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
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Walk(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Jog(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd"));
    if(Idle.Succeeded())IdleAnimation=Idle.Object;if(Walk.Succeeded())WalkAnimation=Walk.Object;if(Jog.Succeeded())JogAnimation=Jog.Object;
    CameraBoom=CreateDefaultSubobject<USpringArmComponent>(TEXT("BroadcastCameraBoom"));CameraBoom->SetupAttachment(RootComponent);CameraBoom->TargetArmLength=1450;CameraBoom->SetRelativeRotation(FRotator(-62,-35,0));CameraBoom->SetUsingAbsoluteRotation(true);CameraBoom->bUsePawnControlRotation=false;CameraBoom->bDoCollisionTest=false;
    BroadcastCamera=CreateDefaultSubobject<UCameraComponent>(TEXT("BroadcastCamera"));BroadcastCamera->SetupAttachment(CameraBoom);
    ThirdPersonBoom=CreateDefaultSubobject<USpringArmComponent>(TEXT("ThirdPersonCameraBoom"));ThirdPersonBoom->SetupAttachment(RootComponent);ThirdPersonBoom->TargetArmLength=430;ThirdPersonBoom->SocketOffset=FVector(0,55,65);ThirdPersonBoom->SetRelativeRotation(FRotator(-12,0,0));ThirdPersonBoom->bUsePawnControlRotation=false;ThirdPersonBoom->bDoCollisionTest=true;
    ThirdPersonCamera=CreateDefaultSubobject<UCameraComponent>(TEXT("ThirdPersonCamera"));ThirdPersonCamera->SetupAttachment(ThirdPersonBoom);ThirdPersonCamera->SetActive(false);
}
void AAscendPlayerCharacter::SetupPlayerInputComponent(UInputComponent* Input){Super::SetupPlayerInputComponent(Input);Input->BindAxis(TEXT("MoveForward"),this,&AAscendPlayerCharacter::MoveForward);Input->BindAxis(TEXT("MoveRight"),this,&AAscendPlayerCharacter::MoveRight);Input->BindAxis(TEXT("SlowControl"),this,&AAscendPlayerCharacter::SetSlowControl);Input->BindAxis(TEXT("Sprint"),this,&AAscendPlayerCharacter::SetSprint);Input->BindAction(TEXT("TopDownCamera"),IE_Pressed,this,&AAscendPlayerCharacter::UseTopDownCamera);Input->BindAction(TEXT("ThirdPersonCamera"),IE_Pressed,this,&AAscendPlayerCharacter::UseThirdPersonCamera);}
void AAscendPlayerCharacter::MoveForward(float V){if(Controller&&FMath::Abs(V)>.08f)AddMovementInput(FVector::ForwardVector,V);}
void AAscendPlayerCharacter::MoveRight(float V){if(Controller&&FMath::Abs(V)>.08f)AddMovementInput(FVector::RightVector,V);}
void AAscendPlayerCharacter::SetSlowControl(float V){SlowAmount=FMath::Clamp(V,0.f,1.f);UpdateMovementSpeed();}
void AAscendPlayerCharacter::SetSprint(float V){SprintAmount=FMath::Clamp(V,0.f,1.f);UpdateMovementSpeed();}
void AAscendPlayerCharacter::UpdateMovementSpeed(){GetCharacterMovement()->MaxWalkSpeed=SlowAmount>.35f?FMath::Lerp(WalkSpeed,SlowSpeed,SlowAmount):FMath::Lerp(WalkSpeed,SprintSpeed,SprintAmount);}
void AAscendPlayerCharacter::UseTopDownCamera(){BroadcastCamera->SetActive(true);ThirdPersonCamera->SetActive(false);}
void AAscendPlayerCharacter::UseThirdPersonCamera(){BroadcastCamera->SetActive(false);ThirdPersonCamera->SetActive(true);}
void AAscendPlayerCharacter::UpdateLocomotionAnimation(){const float Speed=GetVelocity().Size2D();UAnimSequence* Desired=Speed<10.f?IdleAnimation.Get():(Speed<300.f?WalkAnimation.Get():JogAnimation.Get());if(Desired&&Desired!=CurrentLocomotion){CurrentLocomotion=Desired;GetMesh()->PlayAnimation(Desired,true);}}
void AAscendPlayerCharacter::Tick(float Delta){Super::Tick(Delta);UpdateLocomotionAnimation();if(!GetWorld())return;for(TActorIterator<AAscendBall>It(GetWorld());It;++It){AAscendBall*Ball=*It;if(!Ball->IsDribbled()&&FVector::DistSquared2D(GetActorLocation(),Ball->GetActorLocation())<FMath::Square(145.f)){Ball->BeginDribble(this);break;}}}
