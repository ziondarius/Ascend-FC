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
        float PlantWeight=0.f;
        FVector PlantPosition=FVector::ZeroVector;
        FQuat PlantRotation=FQuat::Identity;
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
            PlantWeight=0.f;
            if(Turn.Phase==EAscendTurnPhase::Sweeping)
            {
                Weight=FMath::Sin(PI*Turn.Progress);
                TurnSign=Turn.Angle>=0.f?1.f:-1.f;
                bLeftFoot=TurnSign>0.f;
                TurnStrength=FMath::Clamp(FMath::Abs(Turn.Angle)/FMath::DegreesToRadians(90.f),0.f,1.f);
                Sharpness=Turn.Sharpness;
                // Hold the outside foot briefly through the middle of the cut.
                PlantWeight=Sharpness*FMath::SmoothStep(0.f,0.20f,Turn.Progress)*
                    (1.f-FMath::SmoothStep(0.60f,1.f,Turn.Progress));
                bLeftFoot=Turn.bPlantLeft;
                PlantPosition=Component.InverseTransformPosition(Turn.PlantLocation);
                PlantRotation=Component.GetRotation().Inverse()*Turn.PlantRotation;
            }
            SweepWeight=FMath::FInterpTo(SweepWeight,Weight,Delta,24.f);
        }

        virtual bool Evaluate(FPoseContext& Output) override
        {
            const bool bEvaluated=FAnimSingleNodeInstanceProxy::Evaluate(Output);
            if(!bEvaluated)return false;
            const FBoneContainer& Bones=Output.Pose.GetBoneContainer();
            auto ReadBone=[&](FName Name,FTransform& Out)
            {
                FBoneReference Ref;Ref.BoneName=Name;Ref.Initialize(Bones);
                if(!Ref.IsValidToEvaluate(Bones))return false;
                FCSPose<FCompactPose> Pose;Pose.InitPose(Output.Pose);
                Out=Pose.GetComponentSpaceTransform(Ref.GetCompactPoseIndex(Bones));
                return true;
            };
            auto SetBone=[&](FName Name,const FTransform& Bone)
            {
                FBoneReference Ref;Ref.BoneName=Name;Ref.Initialize(Bones);
                if(!Ref.IsValidToEvaluate(Bones))return;
                const FCompactPoseBoneIndex Index=Ref.GetCompactPoseIndex(Bones);
                const FCompactPoseBoneIndex ParentIndex=Bones.GetParentBoneIndex(Index);
                if(ParentIndex.GetInt()==INDEX_NONE)return;
                FCSPose<FCompactPose> Pose;Pose.InitPose(Output.Pose);
                Output.Pose[Index]=Bone.GetRelativeTransform(Pose.GetComponentSpaceTransform(ParentIndex));
            };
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
            // Drop the hips into the cut and lean into the new direction.
            FTransform Pelvis;
            if(PlantWeight>0.f&&ReadBone(TEXT("pelvis"),Pelvis))
            {
                Pelvis.AddToTranslation(-Up*(5.f*PlantWeight));
                SetBone(TEXT("pelvis"),Pelvis);
            }
            const float Lean=Motion*4.f+Low*13.f+Sprint*14.f+PlantWeight*5.f;
            const float Twist=TurnSign*SweepWeight*TurnStrength*FMath::Lerp(9.f,15.f,Sharpness);
            const float Bank=-TurnSign*PlantWeight*10.f;
            RotateBone(TEXT("spine_01"),FQuat(Up,FMath::DegreesToRadians(Twist*0.6f))*
                FQuat(Forward,FMath::DegreesToRadians(Bank*0.65f))*FQuat(RightAxis,FMath::DegreesToRadians(Lean*0.65f)));
            RotateBone(TEXT("spine_02"),FQuat(Up,FMath::DegreesToRadians(Twist*0.4f))*
                FQuat(Forward,FMath::DegreesToRadians(Bank*0.35f))*FQuat(RightAxis,FMath::DegreesToRadians(Lean*0.35f)));
            if(Sprint>0.01f||Low>0.01f)
            {
                RotateBone(TEXT("upperarm_l"),FQuat(RightAxis,FMath::DegreesToRadians(-Low*5.f)));
                RotateBone(TEXT("upperarm_r"),FQuat(RightAxis,FMath::DegreesToRadians(-Low*5.f)));
                RotateBone(TEXT("lowerarm_l"),FQuat(RightAxis,FMath::DegreesToRadians(-Sprint*8.f-Low*5.f)));
                RotateBone(TEXT("lowerarm_r"),FQuat(RightAxis,FMath::DegreesToRadians(-Sprint*8.f-Low*5.f)));
            }
            if(PlantWeight>0.001f)
            {
                // Two bone IK holds the outside foot near its ground contact.
                // Limit correction so the leg can always release into the stride.
                const FName Thigh=bLeftFoot?TEXT("thigh_l"):TEXT("thigh_r");
                const FName Calf=bLeftFoot?TEXT("calf_l"):TEXT("calf_r");
                const FName Foot=bLeftFoot?TEXT("foot_l"):TEXT("foot_r");
                FTransform H,K,F;
                if(ReadBone(Thigh,H)&&ReadBone(Calf,K)&&ReadBone(Foot,F))
                {
                    const FVector Hip=H.GetLocation(),Knee=K.GetLocation(),Ankle=F.GetLocation();
                    const float Upper=FVector::Distance(Hip,Knee),Lower=FVector::Distance(Knee,Ankle);
                    const FVector Goal=Ankle+(PlantPosition-Ankle).GetClampedToMaxSize(22.f)*PlantWeight;
                    const FVector Axis=(Goal-Hip).GetSafeNormal();
                    if(Upper>1.f&&Lower>1.f&&!Axis.IsNearlyZero())
                    {
                        const float D=FMath::Clamp(static_cast<float>(FVector::Distance(Hip,Goal)),
                            FMath::Abs(Upper-Lower)+0.1f,Upper+Lower-0.1f);
                        FVector Pole=(Knee-Hip)-Axis*FVector::DotProduct(Knee-Hip,Axis);
                        if(!Pole.Normalize())Pole=(Forward-Axis*FVector::DotProduct(Forward,Axis)).GetSafeNormal();
                        const float Along=(Upper*Upper-Lower*Lower+D*D)/(2.f*D);
                        const float Height=FMath::Sqrt(FMath::Max(0.f,Upper*Upper-Along*Along));
                        const FVector NewKnee=Hip+Axis*Along+Pole*Height;
                        RotateBone(Thigh,FQuat::FindBetweenNormals((Knee-Hip).GetSafeNormal(),(NewKnee-Hip).GetSafeNormal()));
                        if(ReadBone(Calf,K)&&ReadBone(Foot,F))
                            RotateBone(Calf,FQuat::FindBetweenNormals((F.GetLocation()-K.GetLocation()).GetSafeNormal(),
                                (Hip+Axis*D-K.GetLocation()).GetSafeNormal()));
                        if(ReadBone(Foot,F))
                        {
                            F.SetRotation(FQuat::Slerp(F.GetRotation(),PlantRotation,PlantWeight).GetNormalized());
                            SetBone(Foot,F);
                        }
                    }
                }
            }
            if(SweepWeight>0.001f)
            {
                // Guide the free foot into the touch; leave the planted foot to IK.
                const float Yaw=TurnSign*SweepWeight*TurnStrength*FMath::Lerp(4.f,10.f,Sharpness);
                const float Roll=TurnSign*SweepWeight*TurnStrength*FMath::Lerp(2.f,4.f,Sharpness);
                RotateBone(bLeftFoot?TEXT("foot_r"):TEXT("foot_l"),
                    FQuat(Up,FMath::DegreesToRadians(Yaw))*FQuat(Forward,FMath::DegreesToRadians(Roll)));
            }
            return true;
        }
    };
}

FAnimInstanceProxy* UAscendDribbleAnimInstance::CreateAnimInstanceProxy()
{
    return new FFootballPoseProxy(this);
}
