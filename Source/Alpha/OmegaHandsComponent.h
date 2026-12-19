#pragma once

#include "Components/PoseableMeshComponent.h"
#include "OmegaHandsComponent.generated.h"

UCLASS()
class ALPHA_API UOmegaHandsComponent : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	UOmegaHandsComponent();
	void Present(const FTransform& Weapon, int32 Slot, float Reload, float Reach);

private:
	struct FArm
	{
		int32 Upper = INDEX_NONE;
		int32 Lower = INDEX_NONE;
		int32 Hand = INDEX_NONE;
		FQuat PalmBasis = FQuat::Identity;
		TArray<TPair<int32, FQuat>> FingerCurl;
	};

	bool PrepareRig();
	void PoseArm(const FArm& Arm, const FVector& Shoulder, const FVector& Wrist, const FVector& Pole,
		const FVector& Forward, float Curl);

	TArray<FTransform> ReferenceComponentSpace;
	FVector BodyOffset = FVector::ZeroVector;
	FArm RightArm;
	FArm LeftArm;
};
