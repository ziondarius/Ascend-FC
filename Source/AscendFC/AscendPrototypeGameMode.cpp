#include "AscendPrototypeGameMode.h"
#include "AscendBall.h"
#include "AscendFootballPitch.h"
#include "AscendPlayerCharacter.h"
#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void AAscendTestHUD::DrawHUD()
{
    Super::DrawHUD();
#if !UE_BUILD_SHIPPING
    if(!Canvas||!GetWorld())return;
    const FString Label = TEXT("AFC TEST VERSION ") TEXT(AFC_TEST_VERSION);
    const float Scale=FMath::Clamp(Canvas->SizeY/720.f,0.75f,1.6f);
    const float Margin=20.f*Scale;
    UFont* Font=GEngine->GetMediumFont();
    const FLinearColor Dark(0.012f,0.024f,0.020f,0.88f),Mint(0.55f,1.f,0.75f);
    float Width=0.f,Height=0.f;
    GetTextSize(Label,Width,Height,Font,Scale*0.85f);
    DrawRect(Dark,Margin,Margin,Width+20.f*Scale,Height+12.f*Scale);
    DrawText(Label,FLinearColor::White,Margin+10.f*Scale,Margin+6.f*Scale,Font,Scale*0.85f);

    int32 Goals=0;double LastGoal=-100.0;
    for(TActorIterator<AAscendFootballPitch> It(GetWorld());It;++It)
    {
        Goals+=It->GetGoalCount();LastGoal=FMath::Max(LastGoal,It->GetLastGoalTime());
    }
    const float ScoreY=Margin+Height+22.f*Scale;
    DrawRect(Dark,Margin,ScoreY,154.f*Scale,34.f*Scale);
    DrawRect(Mint,Margin,ScoreY,3.f*Scale,34.f*Scale);
    DrawText(FString::Printf(TEXT("GOALS  %d"),Goals),FLinearColor::White,
        Margin+12.f*Scale,ScoreY+7.f*Scale,Font,Scale);

    const FString Controls=TEXT("E / X  Shoot     R / Menu  Reset");
    float ControlsW=0.f,ControlsH=0.f;
    GetTextSize(Controls,ControlsW,ControlsH,Font,Scale*0.9f);
    const float ControlsY=Canvas->SizeY-Margin-ControlsH-12.f*Scale;
    DrawRect(Dark,Margin,ControlsY,ControlsW+16.f*Scale,ControlsH+8.f*Scale);
    DrawText(Controls,FLinearColor::White,Margin+8.f*Scale,ControlsY+4.f*Scale,Font,Scale*0.9f);

    if(GetWorld()->GetTimeSeconds()-LastGoal<1.4)
    {
        float GoalW=0.f,GoalH=0.f;
        GetTextSize(TEXT("GOAL"),GoalW,GoalH,Font,Scale*1.7f);
        const float X=(Canvas->SizeX-GoalW)*0.5f,Y=Canvas->SizeY*0.14f;
        DrawRect(Dark,X-20.f*Scale,Y-6.f*Scale,GoalW+40.f*Scale,GoalH+12.f*Scale);
        DrawText(TEXT("GOAL"),Mint,X,Y,Font,Scale*1.7f);
    }
#endif
}

AAscendPrototypeGameMode::AAscendPrototypeGameMode()
{
    DefaultPawnClass = AAscendPlayerCharacter::StaticClass();
    HUDClass = AAscendTestHUD::StaticClass();
}

void AAscendPrototypeGameMode::StartPlay()
{
    Super::StartPlay();
    if(!GetWorld())return;

    // Entry has no daylight of its own. Leave authored lighting alone.
    UWorld* World = GetWorld();
    if(World->GetNetMode()!=NM_DedicatedServer && !TActorIterator<ASkyAtmosphere>(World))
    {
        World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector,FRotator::ZeroRotator);
    }
    if (World->GetNetMode() != NM_DedicatedServer && !TActorIterator<ADirectionalLight>(World))
    {
        if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-52, -35, 0)))
        {
            Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
            Sun->GetLightComponent()->SetIntensity(3.4f);
        }
    }

    GetWorld()->SpawnActor<AAscendFootballPitch>(AAscendFootballPitch::StaticClass(),FVector::ZeroVector,FRotator::ZeroRotator);
    GetWorld()->SpawnActor<AAscendBall>(AAscendBall::StaticClass(),FVector(3953,10,AAscendBall::Radius+2.f),FRotator::ZeroRotator);
    if(APlayerController* PC=GetWorld()->GetFirstPlayerController())
    {
        const FTransform PracticeStart(FRotator::ZeroRotator,FVector(3900,0,100));
        if(AAscendPlayerCharacter* ExistingPlayer=Cast<AAscendPlayerCharacter>(PC->GetPawn()))
        {
            ExistingPlayer->MovePracticeSpawn(PracticeStart);
        }
        else if(!PC->GetPawn())
        {
            if(AAscendPlayerCharacter* NewPlayer=GetWorld()->SpawnActor<AAscendPlayerCharacter>(DefaultPawnClass,PracticeStart))
            {
                PC->Possess(NewPlayer);
                NewPlayer->MovePracticeSpawn(PracticeStart);
            }
        }
    }
}
