#include "AscendDribbleAnimInstance.h"
#include "AscendPlayerCharacter.h"
#include "Animation/AnimSingleNodeInstanceProxy.h"
#include "Animation/BoneReference.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
    struct FFootballPoseProxy : FAnimSingleNodeInstanceProxy
    {
        explicit FFootballPoseProxy(UAnimInstance* Instance):FAnimSingleNodeInstanceProxy(Instance){}
        FVector Up=FVector::UpVector,RightAxis=FVector::RightVector,Forward=FVector::ForwardVector;
        float Low=0.f,Sprint=0.f,Motion=0.f,SweepWeight=0.f,TurnSign=0.f,TurnStrength=0.f,Sharpness=0.f;
        bool bLeftFoot=false;

        virtual void PreUpdate(UAnimInstance* Instance,float Delta) override
        {
            FAnimSingleNodeInstanceProxy::PreUpdate(Instance,Delta);
            const AAscendPlayerCharacter* Player=Cast<AAscendPlayerCharacter>(Instance->GetOwningActor());
            if(!Player)return;
            const FTransform& Component=Player->GetMesh()->GetComponentTransform();
            Up=Component.InverseTransformVectorNoScale(FVector::UpVector).GetSafeNormal();
            RightAxis=Component.InverseTransformVectorNoScale(Player->GetActorRightVector()).GetSafeNormal();
            Forward=Component.InverseTransformVectorNoScale(Player->GetActorForwardVector()).GetSafeNormal();
            Low=Player->GetLowPose();Sprint=Player->GetSprintPose();
            Motion=FMath::SmoothStep(15.f,150.f,static_cast<float>(Player->GetVelocity().Size2D()));
            const FAscendDribbleTurn& Turn=Player->GetDribbleTurn();
            float Weight=0.f;
            if(Turn.Phase==EAscendTurnPhase::Sweeping)
            {
                Weight=FMath::Sin(PI*Turn.Progress);
                TurnSign=Turn.Angle>=0.f?1.f:-1.f;
                bLeftFoot=TurnSign>0.f;
                TurnStrength=FMath::Clamp(FMath::Abs(Turn.Angle)/FMath::DegreesToRadians(90.f),0.f,1.f);
                Sharpness=Turn.Sharpness;
            }
            SweepWeight=FMath::FInterpTo(SweepWeight,Weight,Delta,24.f);
        }

        virtual bool Evaluate(FPoseContext& Output) override
        {
            const bool bEvaluated=FAnimSingleNodeInstanceProxy::Evaluate(Output);
            if(!bEvaluated)return false;
            const FBoneContainer& Bones=Output.Pose.GetBoneContainer();
            auto RotateBone=[&](FName Name,const FQuat& Rotation)
            {
                FBoneReference Ref;Ref.BoneName=Name;Ref.Initialize(Bones);
                if(!Ref.IsValidToEvaluate(Bones))return;
                const FCompactPoseBoneIndex Index=Ref.GetCompactPoseIndex(Bones);
                const FCompactPoseBoneIndex ParentIndex=Bones.GetParentBoneIndex(Index);
                if(ParentIndex.GetInt()==INDEX_NONE)return;
                FCSPose<FCompactPose> Pose;Pose.InitPose(Output.Pose);
                FTransform Bone=Pose.GetComponentSpaceTransform(Index);
                const FTransform Parent=Pose.GetComponentSpaceTransform(ParentIndex);
                Bone.SetRotation((Rotation*Bone.GetRotation()).GetNormalized());
                Output.Pose[Index]=Bone.GetRelativeTransform(Parent);
            };
            const float Lean=Motion*4.f+Low*13.f+Sprint*14.f;
            const float Twist=TurnSign*SweepWeight*TurnStrength*FMath::Lerp(9.f,15.f,Sharpness);
            RotateBone(TEXT("spine_01"),FQuat(Up,FMath::DegreesToRadians(Twist*0.6f))*
                FQuat(RightAxis,FMath::DegreesToRadians(Lean*0.65f)));
            RotateBone(TEXT("spine_02"),FQuat(Up,FMath::DegreesToRadians(Twist*0.4f))*
                FQuat(RightAxis,FMath::DegreesToRadians(Lean*0.35f)));
            if(Sprint>0.01f||Low>0.01f)
            {
                RotateBone(TEXT("upperarm_l"),FQuat(RightAxis,FMath::DegreesToRadians(-Low*5.f)));
                RotateBone(TEXT("upperarm_r"),FQuat(RightAxis,FMath::DegreesToRadians(-Low*5.f)));
                RotateBone(TEXT("lowerarm_l"),FQuat(RightAxis,FMath::DegreesToRadians(-Sprint*8.f-Low*5.f)));
                RotateBone(TEXT("lowerarm_r"),FQuat(RightAxis,FMath::DegreesToRadians(-Sprint*8.f-Low*5.f)));
            }
            if(SweepWeight>0.001f)
            {
                // Rotate the ankle a few degrees. The running leg pose stays intact.
                const float Yaw=TurnSign*SweepWeight*TurnStrength*FMath::Lerp(4.f,10.f,Sharpness);
                const float Roll=TurnSign*SweepWeight*TurnStrength*FMath::Lerp(2.f,4.f,Sharpness);
                RotateBone(bLeftFoot?TEXT("foot_l"):TEXT("foot_r"),
                    FQuat(Up,FMath::DegreesToRadians(Yaw))*FQuat(Forward,FMath::DegreesToRadians(Roll)));
                // Let the planted foot swivel less than the torso in a sharp pivot.
                RotateBone(bLeftFoot?TEXT("foot_r"):TEXT("foot_l"),
                    FQuat(Up,FMath::DegreesToRadians(-TurnSign*SweepWeight*Sharpness*14.f)));
            }
            return true;
        }
    };
}

FAnimInstanceProxy* UAscendDribbleAnimInstance::CreateAnimInstanceProxy()
{
    return new FFootballPoseProxy(this);
}
