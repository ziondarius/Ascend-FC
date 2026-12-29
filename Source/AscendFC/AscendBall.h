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
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UProceduralMeshComponent> Panels;
    void BeginDribble(class ACharacter* Player);
    bool IsDribbled() const { return DribblingPlayer.IsValid(); }
protected:
    TWeakObjectPtr<class ACharacter> DribblingPlayer;
    float TimeSinceTouch=0.f;
    float TouchCooldown=0.f;
    FVector PreviousLeftFoot=FVector::ZeroVector, PreviousRightFoot=FVector::ZeroVector;
    bool bHavePreviousFeet=false;
    bool bPreferLeft=false;
    UPROPERTY() TObjectPtr<class UMaterialInterface> BallMaterial;
    void BuildPanels();
    void ApplyBallMaterials();
    void UpdateRollingSpin(float DeltaSeconds);
    virtual void BeginPlay() override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;
    void EndDribble();
};
