#if WITH_DEV_AUTOMATION_TESTS

#include "FootballBall.h"
#include "FootballGoal.h"
#include "FootballPlayer.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFootballGoalTest, "ArialFC.Practice.ShootAndScore",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
class FCheckGoalPhysics : public IAutomationLatentCommand
{
public:
    FCheckGoalPhysics(FAutomationTestBase& InTest, APlayerController& InController, AFootballGoal& InGoal, AFootballBall& InBall)
        : Test(InTest), Controller(&InController), Goal(&InGoal), Ball(&InBall)
    {
    }

    bool Update() override
    {
        AFootballPlayer* Player = Controller.IsValid() ? Controller->GetPawn<AFootballPlayer>() : nullptr;
        if (!Goal.IsValid() || !Ball.IsValid() || !Player)
        {
            Test.AddError(TEXT("The practice controller, goal, or football disappeared."));
            return true;
        }
        const double Now = Ball->GetWorld()->GetTimeSeconds();
        if (Stage == 0)
        {
            StartToe = Player->GetMesh()->GetSocketLocation(TEXT("ball_r"));
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::E, IE_Pressed, 1.0f));
            StageStart = Now;
            Stage = 1;
            return false;
        }

        const FTransform Transform = Goal->GetActorTransform();
        const FVector Position = Transform.InverseTransformPosition(Ball->GetActorLocation());
        const FVector Velocity = Transform.InverseTransformVectorNoScale(Ball->GetBallVelocity());
        if (Stage >= 7)
        {
            return CheckRunningShot(*Player, Now);
        }
        MaximumSpeed = FMath::Max(MaximumSpeed, Velocity.Size());
        MinimumForwardSpeed = FMath::Min(MinimumForwardSpeed, Velocity.X);
        if (Stage == 1)
        {
            const FVector Toe = Player->GetMesh()->GetSocketLocation(TEXT("ball_r"));
            if (Velocity.Size() > 1800.0 && ShotFlightStart < 0.0)
            {
                ShotFlightStart = Now - StageStart;
            }
            if (ShotFlightStart < 0.0)
            {
                Backswing = FMath::Max(Backswing, FVector::DotProduct(StartToe - Toe, Transform.GetUnitAxis(EAxis::X)));
            }
            else if (Now - StageStart < 0.54)
            {
                FollowThroughLift = FMath::Max(FollowThroughLift, Toe.Z - StartToe.Z);
            }
        }
        const float Deflection = Goal->GetNetDeflection();
        MaximumDeflection = FMath::Max(MaximumDeflection, Deflection);
        if (Deflection > 8.0f)
        {
            LastVisibleWave = Now;
            if (FirstVisibleWave < 0.0)
            {
                FirstVisibleWave = Now;
            }
        }
        if (Now - StageStart < (Stage == 1 ? 1.82 : 1.35))
        {
            return false;
        }

        if (Stage == 1)
        {
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::E, IE_Released, 0.0f));
            Test.AddInfo(FString::Printf(TEXT("Shot speed %.0f cm/s, goals %d, net impacts %d, speed after net %.0f cm/s"),
                MaximumSpeed, Goal->GetGoalCount(), Goal->GetNetHitCount(), Velocity.Size()));
            Test.TestTrue(TEXT("The keyboard shot kicks the free ball toward the goal"), MaximumSpeed > 1800.0);
            Test.AddInfo(FString::Printf(TEXT("Kick wound up %.2f seconds with %.0f cm of backswing, %.2f cm contact gap and %.0f cm of follow-through lift"),
                ShotFlightStart, Backswing, Player->GetLastShotContactGap(), FollowThroughLift));
            Test.TestTrue(TEXT("The ball stays put during the backswing and leaves when the right boot reaches it"),
                ShotFlightStart >= 0.245 && ShotFlightStart < 0.45 && Backswing >= 30.0 && Player->GetLastShotContactGap() <= 0.0);
            Test.TestTrue(TEXT("The boot follows through after the strike"), FollowThroughLift >= 42.0);
            Test.TestEqual(TEXT("The whole ball crossed the goal line once"), Goal->GetGoalCount(), 1);
            Test.TestTrue(TEXT("The net caught the center shot and damped its speed"),
                Goal->GetNetHitCount() > 0 && Velocity.Size() < 720.0 && Position.X < 340.0 && FMath::Abs(Position.Y) < 440.0);
            Test.AddInfo(FString::Printf(TEXT("Ball pushed %.0f cm into the net, which moved %.0f cm and kept rippling for %.2f seconds"),
                Goal->GetPeakNetCompression(), MaximumDeflection, LastVisibleWave - FirstVisibleWave));
            Test.TestTrue(TEXT("The impact visibly displaces the cord mesh and sends a lasting ripple through it"),
                Goal->GetPeakNetCompression() > 20.0f && MaximumDeflection >= 82.0f
                && FirstVisibleWave >= 0.0 && LastVisibleWave - FirstVisibleWave >= 0.50);
            LaunchAtFrame(FVector(-250, 372, 11.6), Now);
            return false;
        }

        if (Stage == 4)
        {
            Test.AddInfo(FString::Printf(TEXT("Angled shot finished at %.0f cm/s, position %s, after %d net contacts"),
                Velocity.Size(), *Position.ToCompactString(), Goal->GetNetHitCount() - NetHitsBeforeAngledShot));
            Test.TestEqual(TEXT("An angled shot inside the posts also scores"), Goal->GetGoalCount(), 2);
            Test.TestTrue(TEXT("The side net also catches and slows the ball"), Goal->GetNetHitCount() > NetHitsBeforeAngledShot
                && Velocity.Size() < 720.0 && Position.X < 340.0 && FMath::Abs(Position.Y) < 440.0);
            Ball->ResetBall();
            StartPlayerRun(*Player, FVector(-100, 0, 92), EKeys::D, Now);
            return false;
        }

        if (Stage == 5)
        {
            const FVector PlayerPosition = Transform.InverseTransformPosition(Player->GetActorLocation());
            Test.AddInfo(FString::Printf(TEXT("Manny stopped at %.0f cm inside the goal mouth"), PlayerPosition.X));
            Test.TestTrue(TEXT("The mouth is open and the back net blocks a sprint"),
                PlayerPosition.X > 55.0 && PlayerPosition.X < 220.0 && Player->GetVelocity().Size2D() < 15.0);
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::D, IE_Released, 0.0f));
            StartPlayerRun(*Player, FVector(110, 535, 92), EKeys::W, Now);
            return false;
        }

        if (Stage == 6)
        {
            const FVector PlayerPosition = Transform.InverseTransformPosition(Player->GetActorLocation());
            Test.TestTrue(TEXT("The side net also blocks a sprint"), PlayerPosition.Y > 380.0 && PlayerPosition.Y < 505.0
                && Player->GetVelocity().Size2D() < 15.0);
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W, IE_Released, 0.0f));
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::R, IE_Pressed, 1.0f));
            Stage = 7;
            StageStart = Now;
            return false;
        }

        const TCHAR* FramePiece = Stage == 2 ? TEXT("Post") : TEXT("Crossbar");
        Test.AddInfo(FString::Printf(TEXT("%s rebound speed %.0f cm/s"), FramePiece, -MinimumForwardSpeed));
        Test.TestTrue(FString::Printf(TEXT("%s returns the shot toward the field"), FramePiece), MinimumForwardSpeed < -250.0);
        Test.TestEqual(TEXT("A shot hitting the goal frame does not score"), Goal->GetGoalCount(), 1);
        if (Stage == 2)
        {
            LaunchAtFrame(FVector(-220, 0, 257), Now);
            return false;
        }

        NetHitsBeforeAngledShot = Goal->GetNetHitCount();
        LaunchAtFrame(FVector(-90, 262, 88), Now, FVector(0.86, 0.51, 0).GetSafeNormal());
        return false;
    }

private:
    bool CheckRunningShot(const AFootballPlayer& Player, double Now)
    {
        const double Elapsed = Now - StageStart;
        if (Stage == 7 && Elapsed >= 0.10)
        {
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::R, IE_Released, 0.0f));
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::D, IE_Pressed, 1.0f));
            Stage = 8;
            StageStart = Now;
        }
        else if (Stage == 8 && Elapsed >= 0.67)
        {
            Test.TestTrue(TEXT("Manny is moving with the ball before the second shot"),
                Player.GetVelocity().Size2D() > 340.0 && Ball->GetBallVelocity().Size2D() > 260.0);
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::E, IE_Pressed, 1.0f));
            Stage = 9;
            StageStart = Now;
        }
        else if (Stage == 9 && Elapsed >= 1.5)
        {
            Test.TestTrue(TEXT("A shot out of a running dribble also waits for boot contact"), Player.GetLastShotContactGap() <= 0.0);
            Test.TestEqual(TEXT("The running shot also reaches the net"), Goal->GetGoalCount(), 3);
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::E, IE_Released, 0.0f));
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::D, IE_Released, 0.0f));
            return true;
        }
        return false;
    }

    void StartPlayerRun(AFootballPlayer& Player, const FVector& Start, const FKey& Key, double Now)
    {
        Player.SetActorLocation(Goal->GetActorTransform().TransformPosition(Start), false, nullptr, ETeleportType::ResetPhysics);
        Player.GetCharacterMovement()->StopMovementImmediately();
        Player.ConsumeMovementInputVector();
        Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.0f));
        StageStart = Now;
        ++Stage;
    }

    void LaunchAtFrame(const FVector& Start, double Now, const FVector& Aim = FVector::ForwardVector)
    {
        const FTransform Transform = Goal->GetActorTransform();
        Ball->ResetBall();
        Ball->SetActorLocation(Transform.TransformPosition(Start), false, nullptr, ETeleportType::ResetPhysics);
        const FVector Direction = Transform.TransformVectorNoScale(Aim);
        Ball->Tap(Direction, 1840.0f, Ball->GetActorLocation());
        StageStart = Now;
        MinimumForwardSpeed = 0.0;
        ++Stage;
    }

    FAutomationTestBase& Test;
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<AFootballGoal> Goal;
    TWeakObjectPtr<AFootballBall> Ball;
    double StageStart = 0.0;
    double MinimumForwardSpeed = 0.0;
    double MaximumSpeed = 0.0;
    double ShotFlightStart = -1.0;
    double Backswing = 0.0;
    double FollowThroughLift = 0.0;
    FVector StartToe = FVector::ZeroVector;
    double FirstVisibleWave = -1.0;
    double LastVisibleWave = -1.0;
    float MaximumDeflection = 0.0f;
    int32 NetHitsBeforeAngledShot = 0;
    int32 Stage = 0;
};
}

bool FFootballGoalTest::RunTest(const FString& Parameters)
{
    UWorld* World = GEngine->GetCurrentPlayWorld();
    APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
    if (!Controller || !Controller->GetPawn<AFootballPlayer>())
    {
        AddError(TEXT("Run this test in the practice map with Manny possessed."));
        return false;
    }

    TActorIterator<AFootballGoal> Goal(World);
    TActorIterator<AFootballBall> Ball(World);
    if (!Goal || !Ball)
    {
        AddError(TEXT("The practice map must contain a goal and a physics ball."));
        return false;
    }

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FCheckGoalPhysics>(*this, *Controller, **Goal, **Ball));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFootballLeftGoalTest, "ArialFC.Practice.LeftGoal",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
class FCheckLeftGoal : public IAutomationLatentCommand
{
public:
    FCheckLeftGoal(FAutomationTestBase& InTest, AFootballGoal& InGoal, AFootballGoal& InOther, AFootballBall& InBall)
        : Test(InTest), Goal(&InGoal), Other(&InOther), Ball(&InBall) {}

    bool Update() override
    {
        if (!Goal.IsValid() || !Other.IsValid() || !Ball.IsValid())
        {
            Test.AddError(TEXT("The two goals or ball disappeared."));
            return true;
        }
        const double Now = Ball->GetWorld()->GetTimeSeconds();
        if (Started < 0.0)
        {
            const FTransform Transform = Goal->GetActorTransform();
            Ball->ResetBall();
            Ball->SetActorLocation(Transform.TransformPosition(FVector(-300, 0, 95)), false, nullptr, ETeleportType::ResetPhysics);
            Ball->Tap(Transform.GetUnitAxis(EAxis::X), 1840.0f, Ball->GetActorLocation());
            Started = Now;
            return false;
        }
        if (Now - Started < 1.5)
        {
            return false;
        }
        Test.TestEqual(TEXT("The left goal registers the shot"), Goal->GetGoalCount(), 1);
        Test.TestEqual(TEXT("The opposite goal does not score"), Other->GetGoalCount(), 0);
        Test.TestTrue(TEXT("The left net catches and deforms"), Goal->GetNetHitCount() > 0 && Goal->GetPeakNetCompression() > 20.0f);
        const FVector Position = Goal->GetActorTransform().InverseTransformPosition(Ball->GetActorLocation());
        Test.TestTrue(TEXT("The left net stops the ball"), Ball->GetBallVelocity().Size() < 720.0 && Position.X < 340.0);
        return true;
    }

private:
    FAutomationTestBase& Test;
    TWeakObjectPtr<AFootballGoal> Goal;
    TWeakObjectPtr<AFootballGoal> Other;
    TWeakObjectPtr<AFootballBall> Ball;
    double Started = -1.0;
};
}

bool FFootballLeftGoalTest::RunTest(const FString& Parameters)
{
    UWorld* World = GEngine->GetCurrentPlayWorld();
    if (!World)
    {
        AddError(TEXT("Run this test in the practice world."));
        return false;
    }
    AFootballGoal* Left = nullptr;
    AFootballGoal* Right = nullptr;
    for (TActorIterator<AFootballGoal> Goal(World); Goal; ++Goal)
    {
        (Goal->GetActorLocation().X < 0 ? Left : Right) = *Goal;
    }
    TActorIterator<AFootballBall> Ball(World);
    if (!Left || !Right || !Ball)
    {
        AddError(TEXT("The practice level needs a goal at each end and a ball."));
        return false;
    }
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FCheckLeftGoal>(*this, *Left, *Right, **Ball));
    return true;
}

#endif
