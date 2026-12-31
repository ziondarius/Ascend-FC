#if WITH_DEV_AUTOMATION_TESTS

#include "AscendBall.h"
#include "AscendFootballPitch.h"
#include "AscendPlayerCharacter.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAFCPracticeMechanicsTest,
    "AscendFC.Practice.ShotGoalAndBroadcastFraming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAFCPracticeMechanicsTest::RunTest(const FString& Parameters)
{
    EAscendGoalEnd End=EAscendGoalEnd::NegativeX;
    const float HalfLength=10500.f*0.5f;
    const float Radius=AAscendBall::Radius;
    TestTrue(TEXT("The whole ball inside the positive goal mouth scores"),
        AAscendFootballPitch::IsGoalPosition(FVector(HalfLength+Radius+1.f,0.f,Radius),HalfLength,Radius,End));
    TestTrue(TEXT("The positive goal end is identified"),End==EAscendGoalEnd::PositiveX);
    TestTrue(TEXT("A whole ball inside the negative goal mouth scores"),
        AAscendFootballPitch::IsGoalPosition(FVector(-HalfLength-Radius-1.f,0.f,Radius),HalfLength,Radius,End));
    TestTrue(TEXT("The negative goal end is identified"),End==EAscendGoalEnd::NegativeX);
    TestFalse(TEXT("A ball that has not fully cleared the line does not score"),
        AAscendFootballPitch::IsGoalPosition(FVector(HalfLength+Radius-1.f,0.f,Radius),HalfLength,Radius,End));
    TestFalse(TEXT("A shot outside the posts does not score"),
        AAscendFootballPitch::IsGoalPosition(FVector(HalfLength+Radius+50.f,367.f,Radius),HalfLength,Radius,End));
    TestFalse(TEXT("A shot above the crossbar does not score"),
        AAscendFootballPitch::IsGoalPosition(FVector(HalfLength+Radius+50.f,0.f,244.f-Radius),HalfLength,Radius,End));
    TestTrue(TEXT("Crossing the positive goal line toward goal is detected"),
        AAscendFootballPitch::HasCrossedGoalLine(FVector(HalfLength+Radius-2.f,0,Radius),
            FVector(HalfLength+Radius+2.f,0,Radius),HalfLength,Radius,End));
    TestTrue(TEXT("Crossing back toward the field is not mistaken for a new goal"),
        !AAscendFootballPitch::HasCrossedGoalLine(FVector(HalfLength+Radius+2.f,0,Radius),
            FVector(HalfLength+Radius-2.f,0,Radius),HalfLength,Radius,End));

    const FVector Shot=AAscendPlayerCharacter::CalculatePracticeShotVelocity(FVector::ForwardVector);
    TestTrue(TEXT("The practice strike launches forward at the expected pace"),
        FMath::IsNearlyEqual(Shot.X,1850.f,0.1f)&&FMath::IsNearlyEqual(Shot.Size2D(),1850.f,0.1f));
    TestTrue(TEXT("The practice strike has a controlled lift"),FMath::IsNearlyEqual(Shot.Z,360.f,0.1f));
    TestTrue(TEXT("Broadcast framing widens as the ball separates from the player"),
        AAscendPlayerCharacter::CalculateBroadcastArmLength(2400.f,2500.f)>
        AAscendPlayerCharacter::CalculateBroadcastArmLength(0.f,2500.f));
    TestTrue(TEXT("Broadcast framing remains bounded at long separation"),
        FMath::IsNearlyEqual(AAscendPlayerCharacter::CalculateBroadcastArmLength(9000.f,2500.f),4600.f,0.1f));

    UWorld* World=nullptr;
    for(const FWorldContext& Context:GEngine->GetWorldContexts())
        if(Context.WorldType==EWorldType::Editor){World=Context.World();break;}
    if(!World)
    {
        AddError(TEXT("The editor world was unavailable for the practice reset check."));
        return false;
    }
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AAscendFootballPitch* Pitch=World->SpawnActor<AAscendFootballPitch>(FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    AAscendBall* Ball=World->SpawnActor<AAscendBall>(FVector(2000.f,1800.f,200.f),FRotator::ZeroRotator,Spawn);
    AAscendPlayerCharacter* Player=World->SpawnActor<AAscendPlayerCharacter>(FVector(260.f,0.f,96.f),FRotator::ZeroRotator,Spawn);
    if(!Pitch||!Ball||!Player)
    {
        if(Pitch)Pitch->Destroy();if(Ball)Ball->Destroy();if(Player)Player->Destroy();
        AddError(TEXT("Could not create temporary practice actors for reset verification."));
        return false;
    }
    Ball->Collision->SetPhysicsLinearVelocity(FVector(1000.f,0.f,0.f));
    Ball->ApplyNetImpact();
    TestTrue(TEXT("A goal-net impact damps ball speed"),Ball->GetBallVelocity().Size()<500.f);
    Ball->BeginDribble(Player);
    TestTrue(TEXT("The existing ball-control system can give the player possession"),Ball->IsDribbledBy(Player));
    Pitch->ResetPractice();
    const FVector ResetLocal=Pitch->GetActorTransform().InverseTransformPosition(Ball->GetActorLocation());
    TestTrue(TEXT("Practice reset returns the ball to the kickoff spot"),
        ResetLocal.Equals(FVector(260.f,0.f,-8.f+Radius+2.f),2.f));
    TestTrue(TEXT("Practice reset clears the ball velocity"),Ball->GetBallVelocity().IsNearlyZero(1.f));
    TestFalse(TEXT("Practice reset releases the old dribble attachment"),Ball->IsDribbled());
    Pitch->Destroy();Ball->Destroy();Player->Destroy();
    return true;
}

#endif
