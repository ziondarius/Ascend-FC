#include "AscendPrototypeGameMode.h"
#include "AscendBall.h"
#include "AscendFootballPitch.h"
#include "AscendPlayerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

AAscendPrototypeGameMode::AAscendPrototypeGameMode(){DefaultPawnClass=AAscendPlayerCharacter::StaticClass();}
void AAscendPrototypeGameMode::StartPlay()
{
    Super::StartPlay();
    if(!GetWorld())return;
    GetWorld()->SpawnActor<AAscendFootballPitch>(AAscendFootballPitch::StaticClass(),FVector::ZeroVector,FRotator::ZeroRotator);
    GetWorld()->SpawnActor<AAscendBall>(AAscendBall::StaticClass(),FVector(260,0,13),FRotator::ZeroRotator);
    if(APlayerController* PC=GetWorld()->GetFirstPlayerController())
    {
        if(!PC->GetPawn())
        {
            const FVector SpawnAt(0,0,100);
            if(AAscendPlayerCharacter* Player=GetWorld()->SpawnActor<AAscendPlayerCharacter>(DefaultPawnClass,SpawnAt,FRotator::ZeroRotator))PC->Possess(Player);
        }
    }
}
