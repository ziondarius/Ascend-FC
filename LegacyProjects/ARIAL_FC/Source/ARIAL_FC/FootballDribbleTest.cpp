#if WITH_DEV_AUTOMATION_TESTS

#include "FootballBall.h"
#include "FootballPlayer.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFootballDribbleTest, "ArialFC.Practice.RunAndDribble",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
struct FDribbleSection
{
    const TCHAR* Name;
    FKey Key;
    FVector Direction;
    double Duration;
};

const FDribbleSection Sections[] = {
    {TEXT("Straight run"), EKeys::D, FVector(1, 0, 0), 2.5},
    {TEXT("90-degree left cut"), EKeys::W, FVector(0, -1, 0), 1.7},
    {TEXT("180-degree reversal"), EKeys::S, FVector(0, 1, 0), 1.9},
    {TEXT("90-degree right cut"), EKeys::A, FVector(-1, 0, 0), 1.7},
};
constexpr int32 SectionCount = UE_ARRAY_COUNT(Sections);

class FRunAndCheckBall : public IAutomationLatentCommand
{
public:
    FRunAndCheckBall(FAutomationTestBase& InTest, APlayerController& InController, AFootballPlayer& InPlayer, AFootballBall& InBall)
        : Test(InTest), Controller(&InController), Player(&InPlayer), Ball(&InBall)
    {
    }

    bool Update() override
    {
        if (!Controller.IsValid() || !Player.IsValid() || !Ball.IsValid())
        {
            Test.AddError(TEXT("The practice controller, player or ball disappeared."));
            return true;
        }

        const double Now = Player->GetWorld()->GetTimeSeconds();
        if (SectionIndex == INDEX_NONE)
        {
            CheckBroadcastFraming();
            BeginSection(0, Now);
            return false;
        }
        if (SectionIndex == SectionCount)
        {
            return CheckControlledStop(Now);
        }
        if (SectionIndex > SectionCount)
        {
            return CheckLooseBallPickup(Now);
        }

        const FDribbleSection& Section = Sections[SectionIndex];
        const FVector Separation = Ball->GetActorLocation() - Player->GetActorLocation();
        const double Speed = Ball->GetBallVelocity().Size2D();
        PeakDistance = FMath::Max(PeakDistance, Separation.Size2D());
        if (Speed - PreviousSpeed > 100.0)
        {
            ++Touches;
        }
        PreviousSpeed = Speed;
        if (Now - SectionStarted < Section.Duration)
        {
            return false;
        }

        const double DistanceAlongInput = FVector::DotProduct(Ball->GetActorLocation() - BallAtSectionStart, Section.Direction);
        const double PlayerSpeedAlongInput = FVector::DotProduct(Player->GetVelocity(), Section.Direction);
        const double Lead = FVector::DotProduct(Separation, Section.Direction);
        Test.AddInfo(FString::Printf(TEXT("%s: ball traveled %.0f cm, max separation %.0f cm, finished %.0f cm ahead, %d speed increases"),
            Section.Name, DistanceAlongInput, PeakDistance, Lead, Touches));
        Test.TestTrue(FString::Printf(TEXT("%s: key input drives the player in the intended direction"), Section.Name), PlayerSpeedAlongInput > 395.0);
        Test.TestTrue(FString::Printf(TEXT("%s: ball follows the new direction"), Section.Name), DistanceAlongInput > 300.0 && Lead > -8.0);
        Test.TestTrue(FString::Printf(TEXT("%s: ball stays within playing distance"), Section.Name), PeakDistance < 125.0 && Separation.Size2D() < 105.0);
        Test.TestTrue(FString::Printf(TEXT("%s: shoe taps continue"), Section.Name), Touches >= 2);
        Test.TestTrue(TEXT("The ball rolls along the ground"), FMath::Abs(Ball->GetActorLocation().Z - Ball->GetRadius()) < 4.0);

        Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Section.Key, IE_Released, 0.0f));
        BeginSection(SectionIndex + 1, Now);
        return false;
    }

private:
    void CheckBroadcastFraming()
    {
        const APlayerCameraManager* View = Controller->PlayerCameraManager;
        const FRotator Rotation = View->GetCameraRotation();
        const FRotationMatrix Axes(Rotation);
        const FVector CameraLocation = View->GetCameraLocation();
        const FVector Forward = Axes.GetUnitAxis(EAxis::X);
        const FVector Up = Axes.GetUnitAxis(EAxis::Z);
        const double VerticalTangent = FMath::Tan(FMath::DegreesToRadians(View->GetFOVAngle() * 0.5)) / (16.0 / 9.0);
        const auto ScreenY = [=](const FVector& Location)
        {
            const FVector Offset = Location - CameraLocation;
            return 0.5 - 0.5 * FVector::DotProduct(Offset, Up) / (VerticalTangent * FVector::DotProduct(Offset, Forward));
        };

        const FVector Center = Player->GetActorLocation();
        const double FeetY = ScreenY(Center - FVector(0, 0, 90));
        const double HeadY = ScreenY(Center + FVector(0, 0, 90));
        const double PlayerHeight = FeetY - HeadY;
        Test.AddInfo(FString::Printf(TEXT("Broadcast camera: pitch %.0f degrees, player %.1f%% of frame, feet at %.1f%% down"),
            Rotation.Pitch, PlayerHeight * 100.0, FeetY * 100.0));
        Test.TestTrue(TEXT("The broadcast camera looks across the field at a shallow angle"),
            Rotation.Pitch > -27.0 && Rotation.Pitch < -16.0 && FMath::IsNearlyEqual(Rotation.Yaw, -90.0, 1.0));
        Test.TestTrue(TEXT("The player is small and below center in the broadcast frame"),
            PlayerHeight > 0.065 && PlayerHeight < 0.10 && FeetY > 0.64 && FeetY < 0.75);
    }

    bool CheckControlledStop(double Now)
    {
        const double Elapsed = Now - SectionStarted;
        const double Speed = Ball->GetBallVelocity().Size2D();
        const double Separation = FVector::Dist2D(Ball->GetActorLocation(), Player->GetActorLocation());
        const double Rollout = FVector::DotProduct(Ball->GetActorLocation() - BallAtSectionStart, Sections[SectionCount - 1].Direction);
        PeakRollout = FMath::Max(PeakRollout, Rollout);
        if (Elapsed < 0.45)
        {
            return false;
        }
        if (!bCheckedBraking)
        {
            bCheckedBraking = true;
            Test.AddInfo(FString::Printf(TEXT("Release stop: ball braked from %.0f to %.0f cm/s in %.2f seconds, %.0f cm from player"),
                PreviousSpeed, Speed, Elapsed, Separation));
            Test.TestTrue(TEXT("Releasing the key stops the player and brakes the controlled ball together"),
                Player->GetVelocity().SizeSquared2D() < 1.0 && Speed < 28.0 && Separation < 65.0 && PeakRollout < 65.0);
        }
        if (Elapsed < 1.2)
        {
            return false;
        }

        Test.TestTrue(FString::Printf(TEXT("The ball stays settled near the player's shoes (%.1f cm/s, %.0f cm away)"),
            Speed, Separation), Speed < 8.0 && Separation < 54.0);
        const FVector Approach = Sections[SectionCount - 1].Direction;
        const FVector Start = Player->GetActorLocation() + Approach * 160.0 + FVector(0, 46, 0);
        Ball->ResetBall();
        Ball->SetActorLocation(FVector(Start.X, Start.Y, Ball->GetRadius() + 0.5), false, nullptr, ETeleportType::ResetPhysics);
        BeginSection(SectionCount + 1, Now);
        Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::A, IE_Pressed, 1.0f));
        return false;
    }

    bool CheckLooseBallPickup(double Now)
    {
        if (Now - SectionStarted < 0.95)
        {
            return false;
        }
        const double Travel = BallAtSectionStart.X - Ball->GetActorLocation().X;
        const double Separation = FVector::Dist2D(Ball->GetActorLocation(), Player->GetActorLocation());
        Test.AddInfo(FString::Printf(TEXT("Off-center loose ball moved %.0f cm on the first approach, %.0f cm from Manny"), Travel, Separation));
        Test.TestTrue(TEXT("An off-center grounded ball is collected on the first pass"), Travel > 130.0 && Separation < 110.0);
        Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::A, IE_Released, 0.0f));
        return true;
    }

    void BeginSection(int32 Index, double Now)
    {
        SectionIndex = Index;
        SectionStarted = Now;
        PeakDistance = 0.0;
        Touches = 0;
        PreviousSpeed = Ball->GetBallVelocity().Size2D();
        BallAtSectionStart = Ball->GetActorLocation();
        if (Index < SectionCount)
        {
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Sections[Index].Key, IE_Pressed, 1.0f));
        }
    }

    FAutomationTestBase& Test;
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<AFootballPlayer> Player;
    TWeakObjectPtr<AFootballBall> Ball;
    FVector BallAtSectionStart = FVector::ZeroVector;
    int32 SectionIndex = INDEX_NONE;
    int32 Touches = 0;
    double SectionStarted = 0.0;
    double PreviousSpeed = 0.0;
    double PeakDistance = 0.0;
    double PeakRollout = 0.0;
    bool bCheckedBraking = false;
};
}

bool FFootballDribbleTest::RunTest(const FString& Parameters)
{
    UWorld* World = GEngine->GetCurrentPlayWorld();
    APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
    AFootballPlayer* Player = Controller ? Controller->GetPawn<AFootballPlayer>() : nullptr;
    if (!TestNotNull(TEXT("Run the test in the practice map with a possessed player"), Player))
    {
        return false;
    }

    TActorIterator<AFootballBall> Ball(World);
    if (!TestTrue(TEXT("The practice map has a physics football"), static_cast<bool>(Ball)))
    {
        return false;
    }

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FRunAndCheckBall>(*this, *Controller, *Player, **Ball));
    return true;
}

#endif
