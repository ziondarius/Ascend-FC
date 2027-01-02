#include "FootballPlayer.h"
#include "FootballBall.h"
#include "FootballMeshComponent.h"

#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogFootballPlayer, Log, All);

namespace
{
constexpr float RunSpeed = 500.0f;
constexpr float CutSpeed = 320.0f;
constexpr float BallStopWindow = 0.70f;
constexpr double PickupRadius = 43.0;
constexpr double PickupLead = 31.0;
constexpr double PickupAssistTime = 0.27;
constexpr double ShotDuration = 0.64;
constexpr double PlantTime = 0.205;
constexpr double StrikeStart = 0.245;
constexpr double StrikeEnd = 0.405;
constexpr float TacticalYaw = -90.0f;
const FVector CameraForward = FRotator(0, TacticalYaw, 0).Vector();
const FVector CameraRight = FVector::CrossProduct(FVector::UpVector, CameraForward);
const FVector CameraFocusOffset = CameraForward * 980.0 + FVector(0, 0, -45);
const FQuat MeshYaw = FRotator(0, -90, 0).Quaternion();

FVector Flat(const FVector& Vector)
{
    return FVector(Vector.X, Vector.Y, 0.0);
}
}

AFootballPlayer::AFootballPlayer(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer.SetDefaultSubobjectClass<UFootballMeshComponent>(ACharacter::MeshComponentName))
{
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    GetCapsuleComponent()->InitCapsuleSize(34.0f, 90.0f);
    bUseControllerRotationYaw = false;

    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = true;
    Movement->RotationRate = FRotator(0.0, 760.0, 0.0);
    Movement->MaxWalkSpeed = RunSpeed;
    Movement->MaxAcceleration = 1550.0f;
    Movement->BrakingDecelerationWalking = 1800.0f;
    Movement->GroundFriction = 7.0f;
    Movement->JumpZVelocity = 450.0f;
    Movement->AirControl = 0.30f;

    USkeletalMeshComponent* Body = GetMesh();
    Body->SetRelativeLocationAndRotation(FVector(0, 0, -90), FRotator(0, -90, 0));
    Body->SetRelativeScale3D(FVector(1.05));
    Body->SetCollisionProfileName(TEXT("NoCollision"));
    Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(
        TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    static ConstructorHelpers::FClassFinder<UAnimInstance> Locomotion(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
    Body->SetSkeletalMesh(Manny.Object);
    Body->SetAnimInstanceClass(Locomotion.Class);

    CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
    CameraArm->SetupAttachment(RootComponent);
    CameraArm->SetUsingAbsoluteRotation(true);
    CameraArm->SetRelativeRotation(FRotator(-21.0, TacticalYaw, 0.0));
    CameraArm->TargetArmLength = 4920.0f;
    CameraArm->TargetOffset = CameraFocusOffset;
    CameraArm->bDoCollisionTest = false;
    CameraArm->bEnableCameraLag = true;
    CameraArm->CameraLagSpeed = 4.5f;
    CameraArm->CameraLagMaxDistance = 190.0f;
    CameraArm->bUseCameraLagSubstepping = true;

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
    Camera->SetFieldOfView(48.0f);
    Camera->bOverrideAspectRatioAxisConstraint = true;
    Camera->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainYFOV);
}

void AFootballPlayer::BeginPlay()
{
    Super::BeginPlay();
    StartTransform = GetActorTransform();
    for (TActorIterator<AFootballBall> BallActor(GetWorld()); BallActor; ++BallActor)
    {
        Ball = *BallActor;
        break;
    }
    AddTickPrerequisiteComponent(GetMesh());
}

void AFootballPlayer::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AFootballPlayer::MoveForward);
    PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AFootballPlayer::MoveRight);
    PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &ACharacter::Jump);
    PlayerInputComponent->BindAction(TEXT("Jump"), IE_Released, this, &ACharacter::StopJumping);
    PlayerInputComponent->BindAction(TEXT("Shoot"), IE_Pressed, this, &AFootballPlayer::Shoot);
    PlayerInputComponent->BindAction(TEXT("Reset"), IE_Pressed, this, &AFootballPlayer::ResetPractice);
}

void AFootballPlayer::MoveForward(float AxisValue)
{
    if (!IsShooting())
    {
        AddMovementInput(CameraForward, AxisValue);
    }
}

void AFootballPlayer::MoveRight(float AxisValue)
{
    if (!IsShooting())
    {
        AddMovementInput(CameraRight, AxisValue);
    }
}

bool AFootballPlayer::IsShooting() const
{
    const UWorld* World = GetWorld();
    return World && World->GetTimeSeconds() - ShotStartedAt < ShotDuration;
}

void AFootballPlayer::Shoot()
{
    AFootballBall* PracticeBall = Ball.Get();
    if (IsShooting() || !PracticeBall || !PracticeBall->IsOnGround() || !GetCharacterMovement()->IsMovingOnGround())
    {
        return;
    }

    FVector Direction = GetLastMovementInputVector().GetSafeNormal2D();
    if (Direction.IsNearlyZero())
    {
        Direction = GetActorForwardVector().GetSafeNormal2D();
    }
    const FVector Center = PracticeBall->GetActorLocation();
    const FVector Offset = Flat(Center - GetActorLocation());
    const double Now = GetWorld()->GetTimeSeconds();
    if (Offset.SizeSquared2D() > FMath::Square(94.0) || FVector::DotProduct(Offset, Direction) < -12.0 || Now - LastShotTime < 0.35)
    {
        return;
    }

    ShotStartedAt = Now;
    ShotDirection = Direction;
    bShotPlanted = false;
    bShotStruck = false;
    LastShotContactGap = TNumericLimits<double>::Max();
    CutTimeRemaining = 0.0f;
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = false;
    Movement->Velocity = Movement->Velocity.GetClampedToMaxSize2D(240.0);
}

void AFootballPlayer::UpdateShotMovement(float DeltaSeconds)
{
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (!IsShooting())
    {
        Movement->bOrientRotationToMovement = true;
        return;
    }

    AFootballBall* PracticeBall = Ball.Get();
    if (!PracticeBall || !Movement->IsMovingOnGround())
    {
        ShotStartedAt = -10.0;
        return;
    }

    SetActorRotation(FMath::RInterpTo(GetActorRotation(), ShotDirection.Rotation(), DeltaSeconds, 23.0f));
    const FVector Right(-ShotDirection.Y, ShotDirection.X, 0);
    const double Time = GetWorld()->GetTimeSeconds() - ShotStartedAt;
    if (Time < PlantTime)
    {
        const FVector Approach = Flat(PracticeBall->GetActorLocation() - GetActorLocation()) - ShotDirection * 42.0 - Right * 10.0;
        const double Distance = Approach.Size2D();
        Movement->MaxWalkSpeed = FMath::Clamp(Distance * 12.0, 38.0, 250.0);
        if (Distance > 3.5)
        {
            AddMovementInput(Approach.GetSafeNormal());
        }
        else
        {
            Movement->StopMovementImmediately();
            ConsumeMovementInputVector();
        }

        if (bHasBallControl && PracticeBall->GetBallVelocity().SizeSquared2D() > 4.0)
        {
            PracticeBall->GuideRoll(FVector::ZeroVector, 8400.0f);
        }
    }
    else if (!bShotPlanted)
    {
        Movement->StopMovementImmediately();
        ConsumeMovementInputVector();
        ShotPlantToe = GetActorLocation() + ShotDirection * 15.0 - Right * 18.0
            + FVector(0, 0, 6.0 - GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        bShotPlanted = true;
    }
}

bool AFootballPlayer::GetFootballAnimationPose(FFootballAnimationPose& Pose) const
{
    const AFootballBall* PracticeBall = Ball.Get();
    if (!IsShooting() || !PracticeBall || !GetCharacterMovement()->IsMovingOnGround())
    {
        return false;
    }

    Pose.Forward = ShotDirection;
    Pose.BallCenter = bShotStruck ? BallAtStrike : PracticeBall->GetActorLocation();
    Pose.BallRadius = PracticeBall->GetRadius();
    Pose.GroundZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Right(-ShotDirection.Y, ShotDirection.X, 0);
    Pose.ShotTime = static_cast<float>(GetWorld()->GetTimeSeconds() - ShotStartedAt);
    Pose.PlantToe = bShotPlanted ? ShotPlantToe : FVector(GetActorLocation().X, GetActorLocation().Y, Pose.GroundZ + 6.0)
        + ShotDirection * 15.0 - Right * 18.0;
    return true;
}

void AFootballPlayer::ResetPractice()
{
    SetActorTransform(StartTransform, false, nullptr, ETeleportType::ResetPhysics);
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    ConsumeMovementInputVector();
    bHavePreviousPose = false;
    bHasBallControl = false;
    PreviousDirection = FVector::ZeroVector;
    LastTouchTime = -1.0;
    LastControlTime = -10.0;
    LastPickupTime = -10.0;
    LastShotTime = -1.0;
    ShotStartedAt = -10.0;
    bShotPlanted = false;
    bShotStruck = false;
    CutTimeRemaining = 0.0f;
    TimeWithoutInput = 0.0f;
    BodyLean = 0.0f;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->MaxWalkSpeed = RunSpeed;
    if (AFootballBall* PracticeBall = Ball.Get())
    {
        PracticeBall->ResetBall();
    }
}

void AFootballPlayer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateShotMovement(DeltaSeconds);
    UpdateDribble(DeltaSeconds);
    const FVector CameraLead = CameraFocusOffset + Flat(GetVelocity()) * 0.30;
    CameraArm->TargetOffset = FMath::VInterpTo(CameraArm->TargetOffset, CameraLead, DeltaSeconds, 4.0f);
}

void AFootballPlayer::UpdateCut(const FVector& Direction, const AFootballBall& PracticeBall, float DeltaSeconds)
{
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    const bool bHasInput = !Direction.IsNearlyZero();
    TimeWithoutInput = bHasInput ? 0.0f : TimeWithoutInput + DeltaSeconds;
    const double Separation = FVector::DistSquared2D(GetActorLocation(), PracticeBall.GetActorLocation());
    const double TimeSinceControl = GetWorld()->GetTimeSeconds() - LastControlTime;
    if (!Movement->IsMovingOnGround() || !PracticeBall.IsOnGround() || Separation > FMath::Square(125.0)
        || TimeWithoutInput > BallStopWindow || TimeSinceControl - TimeWithoutInput > 1.0)
    {
        bHasBallControl = false;
        CutTimeRemaining = 0.0f;
    }

    if (bHasBallControl && bHasInput && !PreviousDirection.IsNearlyZero()
        && FVector::DotProduct(PreviousDirection, Direction) < 0.86)
    {
        CutTimeRemaining = 0.52f;
        const double Turn = FVector::CrossProduct(PreviousDirection, Direction).Z;
        if (FMath::Abs(Turn) > 0.1)
        {
            CutSide = FMath::Sign(Turn);
        }
    }
    CutTimeRemaining = FMath::Max(0.0f, CutTimeRemaining - DeltaSeconds);
    if (bHasInput)
    {
        PreviousDirection = Direction;
    }

    const bool bCutting = CutTimeRemaining > 0.0f;
    Movement->MaxWalkSpeed = FMath::FInterpTo(Movement->MaxWalkSpeed, bCutting ? CutSpeed : RunSpeed, DeltaSeconds, 15.0f);
    const FVector Motion = GetVelocity().GetSafeNormal2D();
    const float LeanTarget = bCutting ? static_cast<float>(FVector::CrossProduct(Direction, Motion).Z * 8.0) : 0.0f;
    BodyLean = FMath::FInterpTo(BodyLean, LeanTarget, DeltaSeconds, 15.0f);
    GetMesh()->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(BodyLean)) * MeshYaw);
    GetMesh()->GlobalAnimRateScale = FMath::FInterpTo(GetMesh()->GlobalAnimRateScale, bCutting ? 1.14f : 1.0f, DeltaSeconds, 12.0f);
}

FVector AFootballPlayer::PredictControlVelocity(const FVector& Direction, const FVector& BallOffset) const
{
    FVector LeadDirection = Direction;
    FVector PlayerVelocity = Flat(GetVelocity());
    const bool bCutting = CutTimeRemaining > 0.0f;
    if (bCutting && BallOffset.SizeSquared2D() > 1.0)
    {
        const FVector BallDirection = BallOffset.GetSafeNormal2D();
        double Turn = FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(BallDirection, Direction).Z,
            FVector::DotProduct(BallDirection, Direction)));
        if (FMath::Abs(Turn) > 155.0)
        {
            Turn = CutSide * FMath::Abs(Turn);
        }
        // Move the next touch around the planted foot during a cut instead of pulling across both ankles.
        LeadDirection = BallDirection.RotateAngleAxis(FMath::Clamp(Turn, -48.0, 48.0), FVector::UpVector);
        PlayerVelocity = FMath::Lerp(PlayerVelocity, Direction * FMath::Min(PlayerVelocity.Size2D(), static_cast<double>(CutSpeed)), 0.35);
    }

    const FVector LeadOffset = LeadDirection * (bCutting ? 41.0 : 49.0);
    return PlayerVelocity + ((LeadOffset - BallOffset) * 10.0).GetClampedToMaxSize(405.0);
}

void AFootballPlayer::UpdateDribble(float DeltaSeconds)
{
    AFootballBall* PracticeBall = Ball.Get();
    if (!PracticeBall)
    {
        return;
    }

    static const FName Ankles[] = {TEXT("foot_l"), TEXT("foot_r")};
    static const FName Toes[] = {TEXT("ball_l"), TEXT("ball_r")};
    static constexpr double ShoeRadii[] = {5.2, 5.0, 4.1};

    const FVector BallCenter = PracticeBall->GetActorLocation();
    const FVector BallOffset = Flat(BallCenter - GetActorLocation());
    const FVector Velocity = GetVelocity();
    const FVector Direction = GetLastMovementInputVector().GetSafeNormal2D();
    const double Time = GetWorld()->GetTimeSeconds();
    const bool bInShot = IsShooting();
    if (!bInShot)
    {
        UpdateCut(Direction, *PracticeBall, DeltaSeconds);
    }
    const double ShotTime = Time - ShotStartedAt;
    const bool bCanStrike = bInShot && bHavePreviousPose && !bShotStruck && ShotTime >= StrikeStart && ShotTime <= StrikeEnd;
    const bool bCanPlayBall = !bInShot && bHavePreviousPose && GetCharacterMovement()->IsMovingOnGround()
        && !Direction.IsNearlyZero() && Time - LastShotTime > 0.42;
    const bool bCanTap = bCanPlayBall && Velocity.SizeSquared2D() > FMath::Square(65.0) && Time - LastTouchTime > 0.13;
    const FVector PickupCenter = Direction * PickupLead;
    const FVector ClosestApproach = FMath::ClosestPointOnSegment(PickupCenter, PreviousBallOffset, BallOffset);
    const bool bCanCollect = !bHasBallControl && bCanPlayBall && PracticeBall->IsOnGround()
        && Velocity.SizeSquared2D() > FMath::Square(30.0) && PracticeBall->GetBallVelocity().SizeSquared2D() < FMath::Square(620.0)
        && BallOffset.SizeSquared2D() <= FMath::Square(105.0) && FVector::DotProduct(BallOffset, Direction) > -24.0
        && FVector::DistSquared2D(ClosestApproach, PickupCenter) <= FMath::Square(PickupRadius + PracticeBall->GetRadius());

    double ClosestContact = TNumericLimits<double>::Max();
    FVector ContactPoint = FVector::ZeroVector;
    for (int32 Foot = 0; Foot < 2; ++Foot)
    {
        const FVector Ankle = GetMesh()->GetSocketLocation(Ankles[Foot]);
        const FVector Toe = GetMesh()->GetSocketLocation(Toes[Foot]);
        const FVector SoleDirection = (Toe - Ankle).GetSafeNormal();
        const FVector ShoeCenters[] = {
            Ankle - FVector(0.0, 0.0, 3.5) - SoleDirection * 3.0,
            FMath::Lerp(Ankle, Toe, 0.56) - FVector(0.0, 0.0, 1.2),
            Toe + SoleDirection * 3.2
        };

        for (int32 Sample = 0; Sample < 3; ++Sample)
        {
            FVector& Previous = PreviousShoeCenters[Foot][Sample];
            if (bCanTap || (bCanStrike && Foot == 1))
            {
                // Sweep in ball-relative space so fast-moving balls and shoes cannot cross between frames.
                const FVector Start = Previous - PreviousBallCenter;
                const FVector End = ShoeCenters[Sample] - BallCenter;
                const FVector Closest = FMath::ClosestPointOnSegment(FVector::ZeroVector, Start, End);
                const double Gap = Closest.Size() - PracticeBall->GetRadius() - ShoeRadii[Sample];
                if (Gap <= 0.0 && Gap < ClosestContact)
                {
                    ClosestContact = Gap;
                    ContactPoint = BallCenter + Closest.GetSafeNormal() * PracticeBall->GetRadius();
                }
            }
            Previous = ShoeCenters[Sample];
        }
    }
    PreviousBallCenter = BallCenter;
    PreviousBallOffset = BallOffset;
    bHavePreviousPose = true;

    if (bInShot)
    {
        if (bCanStrike && ClosestContact <= 0.0)
        {
            const FVector Launch = ShotDirection * 2350.0 + FVector(0, 0, 450);
            PracticeBall->Tap(Launch.GetSafeNormal(), Launch.Size(), ContactPoint);
            BallAtStrike = BallCenter;
            LastShotTime = Time;
            LastShotContactGap = ClosestContact;
            bShotStruck = true;
            bHasBallControl = false;
            UE_LOG(LogFootballPlayer, Verbose, TEXT("Shot struck at %.3f seconds by right boot, contact gap %.2f cm"), ShotTime, LastShotContactGap);
        }
        return;
    }

    const FVector Right(-Direction.Y, Direction.X, 0.0);
    const double LateralOffset = FVector::DotProduct(BallOffset, Right);
    const double ForwardOffset = FVector::DotProduct(BallOffset, Direction);
    const bool bCutting = CutTimeRemaining > 0.0f;
    if (ClosestContact <= 0.0)
    {
        FVector TapDirection = (Direction - Right * FMath::Clamp(LateralOffset * 0.013, -0.35, 0.35)).GetSafeNormal();
        float TapSpeed = FMath::Clamp(static_cast<float>(Velocity.Size2D() * 1.33 + 25.0), 205.0f, 725.0f);
        if (bCutting)
        {
            const FVector CutVelocity = PredictControlVelocity(Direction, BallOffset);
            TapDirection = CutVelocity.GetSafeNormal2D();
            TapSpeed = FMath::Min(static_cast<float>(CutVelocity.Size2D()) + 55.0f, 510.0f);
        }
        PracticeBall->Tap(TapDirection, TapSpeed, ContactPoint);
        LastTouchTime = Time;
        LastControlTime = Time;
        bHasBallControl = PracticeBall->IsOnGround();
        UE_LOG(LogFootballPlayer, Verbose, TEXT("Shoe contact at %.3f: gap %.1f cm, impulse target %.0f cm/s"), Time, ClosestContact, TapSpeed);
    }
    else if (bCanCollect)
    {
        // This sweep only collects a loose ball. Subsequent kicks still use the animated shoes.
        bHasBallControl = true;
        LastControlTime = Time;
        LastPickupTime = Time;
        PracticeBall->GuideRoll(PredictControlVelocity(Direction, BallOffset), 6200.0f);
    }
    else if (bHasBallControl && Direction.IsNearlyZero())
    {
        // A controlled stop brakes the roll and leaves the ball on the side of the last touch.
        if (Velocity.SizeSquared2D() < 4.0 && BallOffset.SizeSquared2D() < FMath::Square(50.0)
            && PracticeBall->GetBallVelocity().SizeSquared2D() < FMath::Square(22.0))
        {
            PracticeBall->SettleRoll();
            return;
        }
        const FVector StopOffset = BallOffset.GetClampedToMaxSize(41.0);
        const FVector SettleVelocity = Flat(Velocity) * 0.55 + (StopOffset - BallOffset) * 11.0;
        PracticeBall->GuideRoll(SettleVelocity, 7200.0f);
    }
    else if (bHasBallControl
        && (Time - LastPickupTime < PickupAssistTime || bCutting || FMath::Abs(LateralOffset) > 18.0 || ForwardOffset < 19.0 || ForwardOffset > 86.0))
    {
        // Apply bounded steering only while a recent shoe contact is still in playing range.
        const bool bNeedsStrongGuidance = bCutting || Time - LastPickupTime < PickupAssistTime;
        PracticeBall->GuideRoll(PredictControlVelocity(Direction, BallOffset), bNeedsStrongGuidance ? 5500.0f : 2400.0f);
    }
}
