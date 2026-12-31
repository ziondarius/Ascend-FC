#include "AscendPrototypeGameMode.h"
#include "AscendBall.h"
#include "AscendFootballPitch.h"
#include "AscendPlayerCharacter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

AAscendPrototypeGameMode::AAscendPrototypeGameMode(){DefaultPawnClass=AAscendPlayerCharacter::StaticClass();}
void AAscendPrototypeGameMode::StartPlay()
{
    Super::StartPlay();
    if(!GetWorld())return;
    FString TestVersion;
    const FString VersionFile = FPaths::ProjectConfigDir() / TEXT("AscendVersion.txt");
    if(FFileHelper::LoadFileToString(TestVersion, *VersionFile))
    {
        TestVersion.TrimStartAndEndInline();
        if(GEngine) GEngine->AddOnScreenDebugMessage(-1, 0.0f, FColor::White, FString::Printf(TEXT("AFC TEST VERSION %s"), *TestVersion));
    }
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
