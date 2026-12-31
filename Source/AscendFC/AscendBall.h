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
    void EndDribble();
    void KickAway(FVector VelocityChange);
    void ApplyNetImpact(float VelocityRetention = 0.42f);
    void ResetToLocation(const FVector& Location);
    bool IsDribbled() const { return DribblingPlayer.IsValid(); }
    bool IsDribbledBy(const ACharacter* Player) const { return DribblingPlayer.Get()==Player; }
    bool CanBeDribbled() const { return !IsDribbled()&&RecaptureCooldown<=0.f; }
    FVector GetBallVelocity() const;
    static constexpr float Radius=69.f/(2.f*PI);
protected:
    TWeakObjectPtr<class ACharacter> DribblingPlayer;
    float RecaptureCooldown=0.f;
    FVector ControlledVelocity=FVector::ZeroVector;
    float FrontLead=0.f;
    float SideOffset=0.f;
    UPROPERTY() TObjectPtr<class UMaterialInterface> BallMaterial;
    void BuildPanels();
    void ApplyBallMaterials();
    void UpdateRollingSpin(float DeltaSeconds);
    UFUNCTION() void HandleBallHit(UPrimitiveComponent* HitComponent,AActor* OtherActor,
        UPrimitiveComponent* OtherComponent,FVector NormalImpulse,const FHitResult& Hit);
    UFUNCTION() void HandlePlayerOverlap(UPrimitiveComponent* Overlapped,AActor* OtherActor,
        UPrimitiveComponent* OtherComponent,int32 BodyIndex,bool bFromSweep,const FHitResult& Sweep);
    virtual void BeginPlay() override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;
};
