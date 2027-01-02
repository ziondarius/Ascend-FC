#pragma once

#include "GameFramework/HUD.h"
#include "FootballHUD.generated.h"

class AFootballGoal;

UCLASS()
class AFootballHUD : public AHUD
{
    GENERATED_BODY()

protected:
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;

private:
    TArray<TWeakObjectPtr<AFootballGoal>> Goals;
};
