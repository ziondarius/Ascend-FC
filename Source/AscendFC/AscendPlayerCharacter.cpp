#include "AscendPlayerCharacter.h"
#include "AscendBall.h"
#include "AscendDribbleAnimInstance.h"
#include "AscendFootballPitch.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/SpringArmComponent.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    void ApplyKeyboardLayout(APlayerController* Controller)
    {
        if(!Controller||!Controller->PlayerInput)return;
        FString Contents;
        if(!FFileHelper::LoadFileToString(Contents,*(FPaths::ProjectDir()/TEXT("Controller-Mappings.json"))))return;
        TSharedPtr<FJsonObject> Layout;
        if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Contents),Layout)||!Layout.IsValid())return;
        UPlayerInput* Input=Controller->PlayerInput;
        auto ReadKeys=[&](const TCHAR* Control,const TCHAR* Action,TArray<FKey>& Keys)
        {
            const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
            if(!Layout->TryGetArrayField(Control,Rows))return false;
            for(const TSharedPtr<FJsonValue>& Row:*Rows)
            {
                const TSharedPtr<FJsonObject>* Object=nullptr;
                FString Name;
                const TArray<TSharedPtr<FJsonValue>>* Values=nullptr;
                if(!Row->TryGetObject(Object)||!(*Object)->TryGetStringField(TEXT("action"),Name)||Name!=Action||
                    !(*Object)->TryGetArrayField(TEXT("keys"),Values))continue;
                for(const TSharedPtr<FJsonValue>& Value:*Values)
                {
                    FString KeyName;
                    if(!Value->TryGetString(KeyName)||KeyName.Contains(TEXT("+")))return false;
                    const FKey Key{FName(*KeyName)};
                    if(!Key.IsValid()||Key.IsGamepadKey())return false;
                    Keys.Add(Key);
                }
                return true;
            }
            return false;
        };
        auto ClearKeyboard=[&](FName Axis)
        {
            const TArray<FInputAxisKeyMapping> Existing=Input->GetKeysForAxis(Axis);
            for(const FInputAxisKeyMapping& Mapping:Existing)
                if(!Mapping.Key.IsGamepadKey())Input->RemoveAxisMapping(Mapping);
        };
        auto Add=[&](FName Axis,FKey Key,float Scale)
        {
            Input->AddAxisMapping(FInputAxisKeyMapping(Axis,Key,Scale));
        };
        TArray<FKey> Motion,Slow,Speed;
        if(ReadKeys(TEXT("Left Stick"),TEXT("Motion"),Motion)&&Motion.Num()==4)
        {
            ClearKeyboard(TEXT("MoveForward"));ClearKeyboard(TEXT("MoveRight"));
            Add(TEXT("MoveForward"),Motion[0],1);Add(TEXT("MoveRight"),Motion[1],-1);
            Add(TEXT("MoveForward"),Motion[2],-1);Add(TEXT("MoveRight"),Motion[3],1);
        }
        if(ReadKeys(TEXT("LT"),TEXT("Slow"),Slow))
        {
            ClearKeyboard(TEXT("SlowControl"));
            for(FKey Key:Slow)Add(TEXT("SlowControl"),Key,1);
        }
        if(ReadKeys(TEXT("RT"),TEXT("Speed"),Speed))
        {
            ClearKeyboard(TEXT("Sprint"));
            for(FKey Key:Speed)Add(TEXT("Sprint"),Key,1);
        }
    }
}

AAscendPlayerCharacter::AAscendPlayerCharacter()
{
    PrimaryActorTick.bCanEverTick=true;
    GetCapsuleComponent()->SetCapsuleSize(42,96);
    GetCharacterMovement()->MaxWalkSpeed=RunSpeed;
    GetCharacterMovement()->bOrientRotationToMovement=true;
    GetCharacterMovement()->RotationRate=FRotator(0,500,0);
    bUseControllerRotationYaw=false;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if(Manny.Succeeded())
    {
        GetMesh()->SetSkeletalMesh(Manny.Object);
        GetMesh()->SetRelativeLocation(FVector(0,0,-92));
        GetMesh()->SetRelativeRotation(FRotator(0,-90,0));
    }
    static ConstructorHelpers::FObjectFinder<UBlendSpace> BlendSpace(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/BS_Idle_Walk_Run.BS_Idle_Walk_Run"));
    if(BlendSpace.Succeeded())LocomotionBlendSpace=BlendSpace.Object;
    CameraBoom=CreateDefaultSubobject<USpringArmComponent>(TEXT("TacticalCameraBoom"));
    CameraBoom->SetupAttachment(RootComponent);
    CameraBoom->TargetArmLength=TacticalDistance;
    CameraBoom->SetRelativeRotation(FRotator(TacticalPitch,-90,0));
    CameraBoom->SetUsingAbsoluteRotation(true);
    CameraBoom->bUsePawnControlRotation=false;
    CameraBoom->bDoCollisionTest=false;
    BroadcastCamera=CreateDefaultSubobject<UCameraComponent>(TEXT("BroadcastCamera"));
    BroadcastCamera->SetupAttachment(CameraBoom);
    BroadcastCamera->FieldOfView=TacticalFOV;
    BroadcastCamera->bOverrideAspectRatioAxisConstraint=true;
    BroadcastCamera->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainYFOV);
}

void AAscendPlayerCharacter::BeginPlay()
{
    Super::BeginPlay();
    PracticeSpawnTransform=GetActorTransform();
}

void AAscendPlayerCharacter::MovePracticeSpawn(const FTransform& Transform)
{
    SetActorTransform(Transform,false,nullptr,ETeleportType::ResetPhysics);
    PracticeSpawnTransform=Transform;
    bCameraFocusInitialized=false;
}

void AAscendPlayerCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    ApplyKeyboardLayout(Cast<APlayerController>(GetController()));
    Input->BindAxis(TEXT("MoveForward"),this,&AAscendPlayerCharacter::MoveForward);
    Input->BindAxis(TEXT("MoveRight"),this,&AAscendPlayerCharacter::MoveRight);
    Input->BindAxis(TEXT("SlowControl"),this,&AAscendPlayerCharacter::SetSlowControl);
    Input->BindAxis(TEXT("Sprint"),this,&AAscendPlayerCharacter::SetSprint);
    Input->BindAction(TEXT("Shoot"),IE_Pressed,this,&AAscendPlayerCharacter::Shoot);
    Input->BindAction(TEXT("ResetPractice"),IE_Pressed,this,&AAscendPlayerCharacter::ResetPractice);
}
void AAscendPlayerCharacter::MoveForward(float V){ForwardInput=V;}
void AAscendPlayerCharacter::MoveRight(float V){RightInput=V;}
void AAscendPlayerCharacter::SetSlowControl(float V){SlowAmount=FMath::Clamp(V,0.f,1.f);UpdateMovementSpeed();}
void AAscendPlayerCharacter::SetSprint(float V){SprintAmount=FMath::Clamp(V,0.f,1.f);UpdateMovementSpeed();}
void AAscendPlayerCharacter::UpdateMovementSpeed()
{
    GetCharacterMovement()->MaxWalkSpeed=FMath::Lerp(FMath::Lerp(RunSpeed,SprintSpeed,SprintAmount),SlowSpeed,SlowAmount);
}

FVector AAscendPlayerCharacter::CalculatePracticeShotVelocity(const FVector& Direction)
{
    return Direction.GetSafeNormal2D()*1850.f+FVector(0,0,360.f);
}

float AAscendPlayerCharacter::CalculateBroadcastArmLength(float BallSeparation,float BaseDistance)
{
    return BaseDistance+FMath::GetMappedRangeValueClamped(FVector2D(0,4800),FVector2D(0,2100),BallSeparation);
}

void AAscendPlayerCharacter::Shoot()
{
    if(bShotInProgress||!GetCharacterMovement()->IsMovingOnGround())return;
    AAscendBall* Ball=GetDribbledBall();
    if(!Ball)
    {
        float BestDistance=220.f;
        for(TActorIterator<AAscendBall> It(GetWorld());It;++It)
        {
            AAscendBall* Candidate=*It;
            if(!Candidate->CanBeDribbled())continue;
            const float Distance=FVector::DistSquared2D(Candidate->GetActorLocation(),GetActorLocation());
            if(Distance<BestDistance*BestDistance){Ball=Candidate;BestDistance=FMath::Sqrt(Distance);}
        }
    }
    if(!Ball)return;
    const FVector Input=GetMovementIntent();
    ShotDirection=Input.SizeSquared2D()>0.04f?Input.GetSafeNormal2D():GetActorForwardVector().GetSafeNormal2D();
    ShotBall=Ball;ShotStartedAt=GetWorld()->GetTimeSeconds();bShotInProgress=true;bShotStruck=false;
    Turn=FAscendDribbleTurn();
    GetCharacterMovement()->bOrientRotationToMovement=false;
    SetActorRotation(FRotator(0,ShotDirection.Rotation().Yaw,0));
}

void AAscendPlayerCharacter::UpdateShot()
{
    if(!bShotInProgress)return;
    const double Elapsed=GetWorld()->GetTimeSeconds()-ShotStartedAt;
    if(!bShotStruck&&Elapsed>=0.26)
    {
        if(AAscendBall* Ball=ShotBall.Get())
        {
            const bool bStillPlayable=Ball->IsDribbledBy(this)||
                FVector::DistSquared2D(Ball->GetActorLocation(),GetActorLocation())<FMath::Square(360.f);
            if(bStillPlayable)Ball->KickAway(CalculatePracticeShotVelocity(ShotDirection));
        }
        bShotStruck=true;
    }
    if(Elapsed>=0.58)
    {
        bShotInProgress=false;ShotBall.Reset();
        GetCharacterMovement()->bOrientRotationToMovement=true;
    }
}

void AAscendPlayerCharacter::ResetPractice()
{
    for(TActorIterator<AAscendFootballPitch> It(GetWorld());It;++It)
    {
        It->ResetPractice();
        break;
    }
    SetActorTransform(PracticeSpawnTransform,false,nullptr,ETeleportType::ResetPhysics);
    GetCharacterMovement()->StopMovementImmediately();
    ConsumeMovementInputVector();
    ForwardInput=0.f;RightInput=0.f;SlowAmount=0.f;SprintAmount=0.f;
    UpdateMovementSpeed();
    ControlledBall.Reset();Turn=FAscendDribbleTurn();ShotBall.Reset();
    bShotInProgress=false;bShotStruck=false;
    bCameraFocusInitialized=false;
}
AAscendBall* AAscendPlayerCharacter::GetDribbledBall() const
{
    AAscendBall* Ball=ControlledBall.Get();
    return Ball&&Ball->IsDribbledBy(this)?Ball:nullptr;
}
FVector AAscendPlayerCharacter::GetDribbleHeading() const
{
    return GetActorForwardVector().GetSafeNormal2D();
}

FVector AAscendPlayerCharacter::GetMovementIntent() const
{
    // Apply a circular dead zone to the combined stick vector. Its direction
    // remains continuous near the axes and diagonals.
    const FVector Raw=FVector::RightVector*ForwardInput-FVector::ForwardVector*RightInput;
    const float Magnitude=Raw.Size2D();
    constexpr float DeadZone=0.16f;
    if(Magnitude<=DeadZone)return FVector::ZeroVector;
    const float Strength=FMath::Clamp((Magnitude-DeadZone)/(1.f-DeadZone),0.f,1.f);
    return Raw.GetSafeNormal2D()*Strength;
}

void AAscendPlayerCharacter::StartBallSweep(FVector BallPosition)
{
    if(Turn.Phase!=EAscendTurnPhase::WaitingForTouch)return;
    const FVector Offset=FVector(BallPosition.X-GetActorLocation().X,BallPosition.Y-GetActorLocation().Y,0);
    Turn.BallStartRadius=Offset.Size();
    Turn.BallStartAngle=FMath::Atan2(FVector::CrossProduct(Turn.StartFacing,Offset).Z,
        FVector::DotProduct(Turn.StartFacing,Offset));
    Turn.Sharpness=FMath::SmoothStep(FMath::DegreesToRadians(65.f),FMath::DegreesToRadians(125.f),FMath::Abs(Turn.Angle));
    const float Size=FMath::Clamp(FMath::Abs(Turn.Angle)/PI,0.f,1.f);
    Turn.Duration=FMath::Lerp(0.16f,0.43f,FMath::SmoothStep(0.10f,1.f,Size));
    Turn.EntryVelocity=FVector(GetVelocity().X,GetVelocity().Y,0);
    // Push off the outside foot, keeping its contact point in world space.
    Turn.bPlantLeft=Turn.Angle>=0.f;
    const FName PlantFoot=Turn.bPlantLeft?TEXT("foot_l"):TEXT("foot_r");
    const FTransform Plant=GetMesh()->GetSocketTransform(PlantFoot,RTS_World);
    Turn.PlantLocation=Plant.GetLocation();Turn.PlantRotation=Plant.GetRotation();
    FHitResult Ground;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(DribblePlant),false,this);
    if(GetWorld()->LineTraceSingleByChannel(Ground,Turn.PlantLocation+FVector(0,0,20),
        Turn.PlantLocation-FVector(0,0,65),ECC_Visibility,Params))
        Turn.PlantLocation.Z=Ground.ImpactPoint.Z+8.f;
    FVector PlantOffset=Turn.PlantLocation-GetActorLocation();
    PlantOffset.Z=0.f;
    Turn.PivotOffset=PlantOffset.GetClampedToMaxSize(14.f)*Turn.Sharpness;
    Turn.Elapsed=0.f;Turn.Progress=0.f;Turn.BodyProgress=0.f;Turn.LastBodyAngle=0.f;
    Turn.Phase=EAscendTurnPhase::Sweeping;
}

void AAscendPlayerCharacter::UpdateDribbleTurn(float Delta)
{
    const FVector Input=GetMovementIntent();
    UCharacterMovementComponent* Movement=GetCharacterMovement();
    const float InputStrength=Input.Size2D();
    if(!GetDribbledBall())
    {
        Turn=FAscendDribbleTurn();
        Movement->bOrientRotationToMovement=true;
        if(Controller&&InputStrength>0.f)AddMovementInput(Input.GetSafeNormal2D(),InputStrength);
        return;
    }
    Movement->bOrientRotationToMovement=false;
    const FVector Facing=GetActorForwardVector().GetSafeNormal2D();
    const bool bHasInput=InputStrength>0.f;
    const FVector Desired=bHasInput?Input.GetSafeNormal2D():Facing;
    const float Angle=FMath::Atan2(FVector::CrossProduct(Facing,Desired).Z,FVector::DotProduct(Facing,Desired));
    float MoveScale=1.f;
    if(Turn.Phase==EAscendTurnPhase::Sweeping)
    {
        // Track the stick during the pivot, unwrapping the angle across 180 degrees.
        if(bHasInput)
        {
            const float RawTarget=FMath::Atan2(FVector::CrossProduct(Turn.StartFacing,Desired).Z,
                FVector::DotProduct(Turn.StartFacing,Desired));
            const float Candidate=Turn.TargetAngle+FMath::UnwindRadians(RawTarget-Turn.TargetAngle);
            // Finish this plant before changing the turning side. A new input
            // can start the next plant without reversing the planted leg.
            const float Sign=Turn.Angle>=0.f?1.f:-1.f;
            if(Sign*Candidate>FMath::DegreesToRadians(20.f))
                Turn.TargetAngle=Sign*FMath::Min(Sign*Candidate,FMath::DegreesToRadians(195.f));
            Turn.Angle=FMath::FInterpTo(Turn.Angle,Turn.TargetAngle,Delta,18.f);
        }
        Turn.Elapsed+=Delta;
        const float Time=FMath::Clamp(Turn.Elapsed/Turn.Duration,0.f,1.f);
        // A single quintic curve gives the sweep and body zero acceleration
        // at their endpoints. Avoid stacking easing curves around the pivot.
        const auto Ease=[](float T)
        {
            T=FMath::Clamp(T,0.f,1.f);
            return T*T*T*(T*(T*6.f-15.f)+10.f);
        };
        Turn.Progress=Ease(Time);
        const float BodyDelay=FMath::Lerp(0.04f,0.14f,Turn.Sharpness);
        Turn.BodyProgress=Ease((Time-BodyDelay)/(1.f-BodyDelay));
        const float BodyAngle=Turn.Angle*Turn.BodyProgress;
        const FVector FacingNow=FQuat(FVector::UpVector,BodyAngle).RotateVector(Turn.StartFacing);
        SetActorRotation(FRotator(0,FacingNow.Rotation().Yaw,0));
        const FVector PreviousPlant=FQuat(FVector::UpVector,Turn.LastBodyAngle).RotateVector(Turn.PivotOffset);
        const FVector CurrentPlant=FQuat(FVector::UpVector,BodyAngle).RotateVector(Turn.PivotOffset);
        if(!Turn.PivotOffset.IsNearlyZero())AddActorWorldOffset(PreviousPlant-CurrentPlant,true);
        Turn.LastBodyAngle=BodyAngle;

        // Brake into a sharp pivot, then accelerate in the new direction.
        if(Turn.Sharpness>0.f)
        {
            const float Brake=1.f-Turn.Sharpness*Ease(Time/0.32f);
            if(Time<0.88f)
            {
                const FVector Planar(Movement->Velocity.X,Movement->Velocity.Y,0);
                const float Limit=FMath::Lerp(Turn.EntryVelocity.Size2D()*Brake,
                    FMath::Max(Movement->MaxWalkSpeed,Turn.EntryVelocity.Size2D()),Ease((Time-0.32f)/0.56f));
                const FVector Limited=Planar.GetClampedToMaxSize(Limit);
                Movement->Velocity.X=Limited.X;Movement->Velocity.Y=Limited.Y;
            }
            MoveScale=FMath::Lerp(1.f,Ease((Time-0.32f)/0.60f),Turn.Sharpness);
        }
        if(Time>=1.f&&FMath::Abs(Turn.TargetAngle-Turn.Angle)<FMath::DegreesToRadians(1.f))
            Turn=FAscendDribbleTurn();
    }
    else if(bHasInput&&FMath::Abs(Angle)>FMath::DegreesToRadians(12.f))
    {
        const float PreviousAngle=Turn.Angle;
        const bool bWasWaiting=Turn.Phase==EAscendTurnPhase::WaitingForTouch;
        Turn.Phase=EAscendTurnPhase::WaitingForTouch;
        Turn.StartFacing=Facing;
        Turn.Angle=bWasWaiting?PreviousAngle+FMath::UnwindRadians(Angle-PreviousAngle):Angle;
        Turn.TargetAngle=Turn.Angle;
        Turn.Goal=FQuat(FVector::UpVector,Turn.Angle).RotateVector(Facing);
    }
    else
    {
        Turn=FAscendDribbleTurn();
        if(bHasInput)
        {
            const FRotator Target(0,Desired.Rotation().Yaw,0);
            SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(),Target,Delta,480.f));
        }
    }
    if(Controller&&bHasInput&&MoveScale>0.f)
        AddMovementInput(GetActorForwardVector().GetSafeNormal2D(),InputStrength*MoveScale);
}

void AAscendPlayerCharacter::UpdateLocomotionAnimation(float Delta)
{
    if(!LocomotionBlendSpace)return;
    if(!bLocomotionStarted)
    {
        GetMesh()->SetAnimInstanceClass(UAscendDribbleAnimInstance::StaticClass());
        if(UAnimSingleNodeInstance* Anim=GetMesh()->GetSingleNodeInstance())
        {
            Anim->SetAnimationAsset(LocomotionBlendSpace,true);
            bLocomotionStarted=true;
        }
    }
    const FVector Velocity=GetVelocity();
    const float Speed=Velocity.Size2D();
    const float Direction=Speed>10.f?FMath::RadiansToDegrees(FMath::Atan2(
        FVector::DotProduct(Velocity,GetActorRightVector()),FVector::DotProduct(Velocity,GetActorForwardVector()))):0.f;
    SmoothedSpeed=FMath::FInterpTo(SmoothedSpeed,Speed,Delta,10.f);
    SmoothedDirection=FMath::UnwindDegrees(SmoothedDirection+FMath::FindDeltaAngleDegrees(SmoothedDirection,Direction)*FMath::Clamp(Delta*10.f,0.f,1.f));
    FVector BlendInput=FVector::ZeroVector;
    for(int32 Axis=0;Axis<2;++Axis)
    {
        const FBlendParameter P=LocomotionBlendSpace->GetAxisParameter(Axis);
        BlendInput[Axis]=FMath::Clamp(P.DisplayName.Contains(TEXT("Speed"))?SmoothedSpeed:SmoothedDirection,P.Min,P.Max);
    }
    if(UAnimSingleNodeInstance* Anim=GetMesh()->GetSingleNodeInstance())
    {
        Anim->SetBlendSpacePosition(BlendInput);
        // Match stride cadence to the actual speed, including acceleration.
        const float Reference=FMath::Lerp(190.f,470.f,FMath::SmoothStep(100.f,430.f,SmoothedSpeed));
        Anim->SetPlayRate(FMath::Clamp(SmoothedSpeed/Reference,0.8f,1.4f));
    }
    const float LowTarget=FMath::SmoothStep(0.2f,0.7f,SlowAmount)*FMath::SmoothStep(15.f,90.f,Speed);
    const float SprintTarget=FMath::SmoothStep(0.15f,0.85f,SprintAmount)*FMath::SmoothStep(300.f,570.f,Speed);
    LowPose=FMath::FInterpTo(LowPose,LowTarget,Delta,10.f);
    SprintPose=FMath::FInterpTo(SprintPose,SprintTarget,Delta,8.f);
}

void AAscendPlayerCharacter::UpdateTacticalCamera(float Delta)
{
    CameraBoom->SetWorldRotation(FRotator(TacticalPitch,-90.f,0.f));
    BroadcastCamera->SetFieldOfView(TacticalFOV);
    FVector Focus=GetActorLocation()+FVector(0,-980.f,-45.f);
    Focus+=GetVelocity().GetClampedToMaxSize(650.f)*0.35f;
    float Separation=0.f;
    float Closest=MAX_flt;
    FVector BallOffset=FVector::ZeroVector;
    for(TActorIterator<AAscendBall> It(GetWorld());It;++It)
    {
        const FVector D=(*It)->GetActorLocation()-GetActorLocation();
        if(D.Size2D()<Closest)
        {
            Closest=D.Size2D();
            BallOffset=FVector(D.X,D.Y,0);
            Separation=Closest;
        }
    }
    Focus+=BallOffset*0.48f;
    if(!bCameraFocusInitialized){SmoothedCameraFocus=Focus;bCameraFocusInitialized=true;}
    SmoothedCameraFocus=FMath::VInterpTo(SmoothedCameraFocus,Focus,Delta,5.f);
    CameraBoom->TargetOffset=SmoothedCameraFocus-GetActorLocation();
    const float Zoom=CalculateBroadcastArmLength(Separation,TacticalDistance);
    CameraBoom->TargetArmLength=FMath::FInterpTo(CameraBoom->TargetArmLength,Zoom,Delta,3.f);
}

void AAscendPlayerCharacter::Tick(float Delta)
{
    Super::Tick(Delta);
    if(!GetWorld())return;
    if(!GetDribbledBall())
    {
        ControlledBall.Reset();
        for(TActorIterator<AAscendBall> It(GetWorld());It;++It)
        {
            AAscendBall* Ball=*It;
            const FVector ToBall=Ball->GetActorLocation()-GetActorLocation();
            if(Ball->CanBeDribbled()&&ToBall.SizeSquared2D()<FMath::Square(120.f)
                &&FVector::DotProduct(ToBall,GetActorForwardVector())>25.f
                &&FMath::Abs(ToBall.Z+85.f)<18.f&&FMath::Abs(Ball->GetBallVelocity().Z)<100.f)
            {
                Ball->BeginDribble(this);ControlledBall=Ball;break;
            }
        }
    }
    UpdateDribbleTurn(Delta);
    UpdateLocomotionAnimation(Delta);
    UpdateShot();
    UpdateTacticalCamera(Delta);
}
