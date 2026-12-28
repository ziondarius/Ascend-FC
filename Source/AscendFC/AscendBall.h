#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendBall.generated.h"

UCLASS()
class ASCENDFC_API AAscendBall : public AActor
{
    GENERATED_BODY()
public:
    AAscendBall();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class USphereComponent> Collision;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UStaticMeshComponent> BallMesh;
    void BeginDribble(class ACharacter* Player);
    bool IsDribbled() const { return DribblingPlayer.IsValid(); }
protected:
    TWeakObjectPtr<class ACharacter> DribblingPlayer;
    float TimeSinceTouch=0.f;
    float TouchCooldown=0.f;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void EndDribble();
};
