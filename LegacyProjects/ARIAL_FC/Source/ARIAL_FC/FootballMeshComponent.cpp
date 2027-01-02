#include "FootballMeshComponent.h"

#include "FootballPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "TwoBoneIK.h"

namespace
{
const FName Pelvis(TEXT("pelvis"));
const FName LowerSpine(TEXT("spine_01"));
const FName Neck(TEXT("neck_01"));
const FName Ankles[] = {TEXT("foot_l"), TEXT("foot_r")};
const FName Toes[] = {TEXT("ball_l"), TEXT("ball_r")};
const FName Thighs[] = {TEXT("thigh_l"), TEXT("thigh_r")};
const FName Calves[] = {TEXT("calf_l"), TEXT("calf_r")};
const FName UpperArms[] = {TEXT("upperarm_l"), TEXT("upperarm_r")};
const FName Forearms[] = {TEXT("lowerarm_l"), TEXT("lowerarm_r")};
const FName Hands[] = {TEXT("hand_l"), TEXT("hand_r")};

double Ease(double Value, double Start, double End)
{
    const double Alpha = FMath::Clamp((Value - Start) / (End - Start), 0.0, 1.0);
    return Alpha * Alpha * (3.0 - 2.0 * Alpha);
}

class FPlayerPose
{
public:
    FPlayerPose(USkeletalMeshComponent& Mesh, const FReferenceSkeleton& InSkeleton)
        : Skeleton(InSkeleton), Bones(Mesh.GetEditableComponentSpaceTransforms()), MeshSpace(Mesh.GetComponentTransform())
    {
    }

    FVector Position(FName BoneName) const
    {
        const int32 Index = Skeleton.FindBoneIndex(BoneName);
        return Bones.IsValidIndex(Index) ? MeshSpace.TransformPosition(Bones[Index].GetLocation()) : MeshSpace.GetLocation();
    }

    void Move(FName BoneName, const FVector& Offset)
    {
        const int32 Index = Skeleton.FindBoneIndex(BoneName);
        if (Bones.IsValidIndex(Index))
        {
            FTransform Bone = Bones[Index];
            Bone.AddToTranslation(MeshSpace.InverseTransformVector(Offset));
            SetBone(Index, Bone);
        }
    }

    void Rotate(FName BoneName, const FVector& Axis, double Degrees)
    {
        const int32 Index = Skeleton.FindBoneIndex(BoneName);
        if (Bones.IsValidIndex(Index))
        {
            FTransform Bone = Bones[Index];
            const FQuat Turn(MeshSpace.InverseTransformVectorNoScale(Axis).GetSafeNormal(), FMath::DegreesToRadians(Degrees));
            Bone.SetRotation(Turn * Bone.GetRotation());
            SetBone(Index, Bone);
        }
    }

    void PlaceToe(int32 Side, const FVector& Target, const FVector& ToeAxis, const FVector& KneePole, double Alpha)
    {
        const int32 AnkleIndex = Skeleton.FindBoneIndex(Ankles[Side]);
        const int32 ToeIndex = Skeleton.FindBoneIndex(Toes[Side]);
        if (!Bones.IsValidIndex(AnkleIndex) || !Bones.IsValidIndex(ToeIndex))
        {
            return;
        }

        const FTransform& Ankle = Bones[AnkleIndex];
        const FVector CurrentToe = Bones[ToeIndex].GetLocation();
        const FVector Offset = CurrentToe - Ankle.GetLocation();
        const FVector NewAxis = MeshSpace.InverseTransformVectorNoScale(ToeAxis).GetSafeNormal();
        const FQuat Turn = Offset.IsNearlyZero() ? FQuat::Identity : FQuat::FindBetweenNormals(Offset.GetSafeNormal(), NewAxis);
        const FQuat Alignment = FQuat::Slerp(FQuat::Identity, Turn, Alpha);
        const FVector TargetToe = FMath::Lerp(CurrentToe, MeshSpace.InverseTransformPosition(Target), Alpha);
        Solve(Thighs[Side], Calves[Side], Ankles[Side], TargetToe - Alignment.RotateVector(Offset),
            MeshSpace.InverseTransformPosition(KneePole), Alignment * Ankle.GetRotation());
    }

    void PlaceHand(int32 Side, const FVector& Target, const FVector& Elbow, double Alpha)
    {
        const int32 HandIndex = Skeleton.FindBoneIndex(Hands[Side]);
        if (Bones.IsValidIndex(HandIndex))
        {
            const FTransform& Hand = Bones[HandIndex];
            Solve(UpperArms[Side], Forearms[Side], Hands[Side],
                FMath::Lerp(Hand.GetLocation(), MeshSpace.InverseTransformPosition(Target), Alpha),
                MeshSpace.InverseTransformPosition(Elbow), Hand.GetRotation());
        }
    }

private:
    void Solve(FName UpperName, FName LowerName, FName EndName, const FVector& Target, const FVector& Pole, FQuat EndRotation)
    {
        const int32 UpperIndex = Skeleton.FindBoneIndex(UpperName);
        const int32 LowerIndex = Skeleton.FindBoneIndex(LowerName);
        const int32 EndIndex = Skeleton.FindBoneIndex(EndName);
        if (!Bones.IsValidIndex(UpperIndex) || !Bones.IsValidIndex(LowerIndex) || !Bones.IsValidIndex(EndIndex))
        {
            return;
        }

        FTransform Upper = Bones[UpperIndex];
        FTransform Lower = Bones[LowerIndex];
        FTransform End = Bones[EndIndex];
        AnimationCore::SolveTwoBoneIK(Upper, Lower, End, Pole, Target, false, 1.0, 1.0);
        End.SetRotation(EndRotation);
        SetBone(UpperIndex, Upper);
        SetBone(LowerIndex, Lower);
        SetBone(EndIndex, End);
    }

    void SetBone(int32 Index, const FTransform& NewTransform)
    {
        const FTransform Old = Bones[Index];
        for (int32 Child = Index + 1; Child < Bones.Num(); ++Child)
        {
            if (Skeleton.BoneIsChildOf(Child, Index))
            {
                Bones[Child] = Bones[Child].GetRelativeTransform(Old) * NewTransform;
                Bones[Child].NormalizeRotation();
            }
        }
        Bones[Index] = NewTransform;
    }

    const FReferenceSkeleton& Skeleton;
    TArray<FTransform>& Bones;
    FTransform MeshSpace;
};

void PoseShot(FPlayerPose& MeshPose, const FFootballAnimationPose& State, const FVector& Origin)
{
    const double Time = State.ShotTime;
    constexpr double BackswingEnd = 0.19;
    constexpr double ImpactPose = 0.33;
    constexpr double FollowThroughEnd = 0.455;
    const double Blend = Ease(Time, 0.0, 0.105) * (1.0 - Ease(Time, 0.49, 0.64));
    const double Load = Ease(Time, 0.025, BackswingEnd) * (1.0 - Ease(Time, BackswingEnd, ImpactPose));
    const double Drive = Ease(Time, BackswingEnd, 0.405) * (1.0 - Ease(Time, FollowThroughEnd, 0.64));
    const double Transfer = Ease(Time, 0.085, 0.23);
    const FVector Forward = State.Forward;
    const FVector Right(-Forward.Y, Forward.X, 0);
    const FVector Floor(Origin.X, Origin.Y, State.GroundZ);
    const FVector Up = FVector::UpVector;

    MeshPose.Move(Pelvis, (Forward * (11.0 * Drive - 3.0 * Load) - Right * (13.0 * Transfer) - Up * (4.0 + 8.0 * Load)) * Blend);
    MeshPose.Rotate(Pelvis, Up, Blend * (28.0 * Load - 38.0 * Drive));
    MeshPose.Rotate(Pelvis, Forward, Blend * (8.0 * Transfer - 3.0 * Drive));
    MeshPose.Rotate(LowerSpine, Right, Blend * (4.0 - 16.0 * Load + 26.0 * Drive));
    MeshPose.Rotate(LowerSpine, Up, Blend * (17.0 * Drive - 13.0 * Load));
    MeshPose.Rotate(Neck, Right, Blend * (14.0 * Load - 12.0 * Drive));

    const FVector SetUp = Floor + Forward * 7.0 + Right * 17.0 + Up * 7.0;
    const FVector DrawBack = Floor - Forward * 53.0 + Right * 24.0 + Up * 52.0;
    // This is the boot's strike pose. The swept boot contact still decides when the ball is launched.
    const FVector Strike = State.BallCenter - Forward * (State.BallRadius + 1.1) - Up * 1.8;
    const FVector BootSpeed = Forward * 880.0 - Right * 125.0 + Up * 34.0;
    const FVector Follow = Strike + Forward * 47.0 - Right * 24.0 + Up * 66.0;
    const FVector Recover = Floor + Forward * 37.0 + Right * 13.0 + Up * 6.5;

    FVector SwingToe;
    if (Time < BackswingEnd)
    {
        SwingToe = FMath::Lerp(SetUp, DrawBack, Ease(Time, 0.02, BackswingEnd));
    }
    else if (Time < ImpactPose)
    {
        const double Span = ImpactPose - BackswingEnd;
        SwingToe = FMath::CubicInterp(DrawBack, FVector::ZeroVector, Strike, BootSpeed * Span, (Time - BackswingEnd) / Span);
    }
    else if (Time < FollowThroughEnd)
    {
        const double Span = FollowThroughEnd - ImpactPose;
        SwingToe = FMath::CubicInterp(Strike, BootSpeed * Span, Follow, FVector::ZeroVector, (Time - ImpactPose) / Span);
    }
    else
    {
        SwingToe = FMath::Lerp(Follow, Recover, Ease(Time, FollowThroughEnd, 0.624));
    }

    const double Step = Ease(Time, 0.025, 0.205);
    const FVector SupportToe = State.PlantToe - Forward * (16.0 * (1.0 - Step)) + Up * (12.0 * FMath::Sin(UE_PI * Step));
    MeshPose.PlaceToe(0, SupportToe, Forward - Right * 0.15 - Up * 0.38,
        Floor + Forward * 67.0 - Right * 29.0 + Up * 54.0, Blend);
    MeshPose.PlaceToe(1, SwingToe, Forward + Right * (0.27 * Load - 0.17 * Drive) + Up * (-0.40 - 0.43 * Load + 0.74 * Drive),
        Floor + Forward * (65.0 + 19.0 * Drive) + Right * (26.0 + 17.0 * Load - 27.0 * Drive) + Up * (50.0 + 21.0 * Load), Blend);

    const FVector LeftShoulder = MeshPose.Position(UpperArms[0]);
    const FVector LeftHand = LeftShoulder - Right * (33.0 + 23.0 * Load - 6.0 * Drive)
        + Forward * (9.0 + 18.0 * Load - 28.0 * Drive) - Up * (30.0 - 18.0 * Load + 8.0 * Drive);
    MeshPose.PlaceHand(0, LeftHand, LeftShoulder - Right * 36.0 - Forward * 20.0 - Up * 24.0, Blend * 0.92);

    const FVector RightShoulder = MeshPose.Position(UpperArms[1]);
    const FVector RightHand = RightShoulder + Right * (21.0 + 9.0 * Load - 19.0 * Drive)
        + Forward * (7.0 - 37.0 * Load + 40.0 * Drive) - Up * (38.0 - 21.0 * Drive);
    MeshPose.PlaceHand(1, RightHand, RightShoulder + Right * 30.0 - Forward * 26.0 - Up * 36.0, Blend * 0.92);
}

}

void UFootballMeshComponent::FinalizeBoneTransform()
{
    const AFootballPlayer* Player = Cast<AFootballPlayer>(GetOwner());
    const USkeletalMesh* Asset = GetSkeletalMeshAsset();
    FFootballAnimationPose State;
    if (bNeedToFlipSpaceBaseBuffers && Player && Asset && Player->GetFootballAnimationPose(State))
    {
        FPlayerPose MeshPose(*this, Asset->GetRefSkeleton());
        PoseShot(MeshPose, State, Player->GetActorLocation());
    }

    Super::FinalizeBoneTransform();
}
