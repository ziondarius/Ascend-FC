#include "FootballHUD.h"

#include "FootballGoal.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"

void AFootballHUD::BeginPlay()
{
    Super::BeginPlay();
    for (TActorIterator<AFootballGoal> GoalActor(GetWorld()); GoalActor; ++GoalActor)
    {
        Goals.Add(*GoalActor);
    }
}

void AFootballHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || Goals.IsEmpty())
    {
        return;
    }

    int32 GoalCount = 0;
    double LastGoalTime = -100.0;
    for (const TWeakObjectPtr<AFootballGoal>& Goal : Goals)
    {
        if (const AFootballGoal* PracticeGoal = Goal.Get())
        {
            GoalCount += PracticeGoal->GetGoalCount();
            LastGoalTime = FMath::Max(LastGoalTime, PracticeGoal->GetLastGoalTime());
        }
    }

    const float Scale = FMath::Clamp(Canvas->SizeY / 720.0f, 0.75f, 1.6f);
    const float Margin = 22.0f * Scale;
    UFont* Font = GEngine->GetMediumFont();
    const FLinearColor Dark(0.012f, 0.024f, 0.020f, 0.88f);
    const FLinearColor Mint(0.55f, 1.0f, 0.75f);
    DrawRect(Dark, Margin, Margin, 111.0f * Scale, 34.0f * Scale);
    DrawRect(Mint, Margin, Margin, 3.0f * Scale, 34.0f * Scale);
    DrawText(FString::Printf(TEXT("GOALS  %d"), GoalCount), FLinearColor::White,
        Margin + 12.0f * Scale, Margin + 8.0f * Scale, Font, Scale);

    const float Bottom = Canvas->SizeY - Margin - 25.0f * Scale;
    DrawRect(Dark, Margin, Bottom, 166.0f * Scale, 25.0f * Scale);
    DrawText(TEXT("E  Shoot     R  Reset"), FLinearColor::White, Margin + 8.0f * Scale, Bottom + 3.0f * Scale, Font, Scale * 0.90f);

    if (GetWorld()->GetTimeSeconds() - LastGoalTime < 1.4)
    {
        float Width = 0.0f;
        float Height = 0.0f;
        GetTextSize(TEXT("GOAL"), Width, Height, Font, 1.7f * Scale);
        const float X = (Canvas->SizeX - Width) * 0.5f;
        const float Y = Canvas->SizeY * 0.14f;
        DrawRect(Dark, X - 20.0f * Scale, Y - 6.0f * Scale, Width + 40.0f * Scale, Height + 12.0f * Scale);
        DrawText(TEXT("GOAL"), Mint, X, Y, Font, 1.7f * Scale);
    }
}
