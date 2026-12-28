#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AscendPrototypeGameMode.generated.h"

UCLASS()
class ASCENDFC_API AAscendPrototypeGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AAscendPrototypeGameMode();
    virtual void StartPlay() override;
};
