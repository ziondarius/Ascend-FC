#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "FootballMeshComponent.generated.h"

struct FFootballAnimationPose
{
    FVector Forward = FVector::ForwardVector;
    FVector BallCenter = FVector::ZeroVector;
    FVector PlantToe = FVector::ZeroVector;
    double GroundZ = 0.0;
    double BallRadius = 0.0;
    float ShotTime = 0.0f;
};

UCLASS()
class UFootballMeshComponent : public USkeletalMeshComponent
{
    GENERATED_BODY()

public:
    virtual void FinalizeBoneTransform() override;
};
