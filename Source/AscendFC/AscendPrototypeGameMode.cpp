#include "AscendPrototypeGameMode.h"
#include "AscendBall.h"
#include "AscendFootballPitch.h"
#include "AscendPlayerCharacter.h"
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

void AAscendTestHUD::DrawHUD()
{
    Super::DrawHUD();
#if !UE_BUILD_SHIPPING
    const FString Label = TEXT("AFC TEST VERSION ") TEXT(AFC_TEST_VERSION);
    float Width = 0.f, Height = 0.f;
    GetTextSize(Label, Width, Height, nullptr, 1.2f);
    DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.75f), 12.f, 12.f, Width + 20.f, Height + 12.f);
    DrawText(Label, FLinearColor::White, 22.f, 18.f, nullptr, 1.2f);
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
    // The empty Entry map has no sunlight for the lit turf and cord materials.
    if(!TActorIterator<ADirectionalLight>(GetWorld()))
    {
        GetWorld()->SpawnActor<ADirectionalLight>(FVector::ZeroVector,FRotator(-55,35,0));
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
