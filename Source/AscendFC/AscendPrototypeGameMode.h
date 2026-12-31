#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "AscendPrototypeGameMode.generated.h"

UCLASS()
class ASCENDFC_API AAscendTestHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

UCLASS()
class ASCENDFC_API AAscendPrototypeGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AAscendPrototypeGameMode();
    virtual void StartPlay() override;
};
