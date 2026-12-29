#pragma once

#include "Animation/AnimSingleNodeInstance.h"
#include "AscendDribbleAnimInstance.generated.h"

// The template locomotion blend space remains the base pose. Foot placement is
// adjusted in the animation proxy before the pose is sent to the mesh.
UCLASS(Transient)
class ASCENDFC_API UAscendDribbleAnimInstance : public UAnimSingleNodeInstance
{
    GENERATED_BODY()
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
