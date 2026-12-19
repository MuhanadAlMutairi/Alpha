#include "OmegaHandsComponent.h"

#include "Engine/SkeletalMesh.h"
#include "Math/RotationMatrix.h"
#include "UObject/ConstructorHelpers.h"

UOmegaHandsComponent::UOmegaHandsComponent()
{
	static const ConstructorHelpers::FObjectFinder<USkeletalMesh> Arms(
		TEXT("/Game/InspectionSystemPro/ExampleContent/Mannequins/FirstPersonArms/Character/Mesh/SK_Mannequin_Arms.SK_Mannequin_Arms"));
	SetSkinnedAsset(Arms.Object);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetOnlyOwnerSee(true);
	SetCastShadow(false);
}

bool UOmegaHandsComponent::PrepareRig()
{
	if (!ReferenceComponentSpace.IsEmpty())
	{
		return RightArm.Hand != INDEX_NONE && LeftArm.Hand != INDEX_NONE;
	}
	const USkeletalMesh* Mesh = Cast<USkeletalMesh>(GetSkinnedAsset());
	if (!Mesh || BoneSpaceTransforms.IsEmpty())
	{
		return false;
	}

	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	const TArray<FTransform>& Reference = Skeleton.GetRefBonePose();
	ReferenceComponentSpace.SetNum(Reference.Num());
	for (int32 Index = 0; Index < Reference.Num(); ++Index)
	{
		const int32 Parent = Skeleton.GetParentIndex(Index);
		ReferenceComponentSpace[Index] = Parent == INDEX_NONE ? Reference[Index] : Reference[Index] * ReferenceComponentSpace[Parent];
	}

	const auto CacheArm = [this, &Skeleton](FArm& Arm, const TCHAR* Side, float PalmSign)
	{
		const auto Bone = [&Skeleton, Side](const TCHAR* Stem)
		{
			return Skeleton.FindBoneIndex(FName(FString::Printf(TEXT("%s_%s"), Stem, Side)));
		};
		Arm.Upper = Bone(TEXT("upperarm"));
		Arm.Lower = Bone(TEXT("lowerarm"));
		Arm.Hand = Bone(TEXT("hand"));
		const int32 Middle = Bone(TEXT("middle_01"));
		const int32 Index = Bone(TEXT("index_01"));
		const int32 Pinky = Bone(TEXT("pinky_01"));
		if (Arm.Upper == INDEX_NONE || Arm.Lower == INDEX_NONE || Arm.Hand == INDEX_NONE ||
			Middle == INDEX_NONE || Index == INDEX_NONE || Pinky == INDEX_NONE)
		{
			Arm.Hand = INDEX_NONE;
			return;
		}

		const FVector Direction = ReferenceComponentSpace[Middle].GetLocation() - ReferenceComponentSpace[Arm.Hand].GetLocation();
		const FVector Across = ReferenceComponentSpace[Index].GetLocation() - ReferenceComponentSpace[Pinky].GetLocation();
		Arm.PalmBasis = FRotationMatrix::MakeFromXY(Direction, Across).ToQuat();
		const FVector IntoPalm = Arm.PalmBasis.GetAxisZ() * PalmSign;
		for (const TCHAR* Finger : {TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("index"), TEXT("thumb")})
		{
			for (int32 Joint = 1; Joint <= 3; ++Joint)
			{
				const FString Name = FString::Printf(TEXT("%s_%02d"), Finger, Joint);
				const int32 JointIndex = Bone(*Name);
				if (JointIndex == INDEX_NONE)
				{
					continue;
				}
				const FVector Segment = ReferenceComponentSpace[JointIndex].GetLocation() -
					ReferenceComponentSpace[Skeleton.GetParentIndex(JointIndex)].GetLocation();
				const FVector Axis = FVector::CrossProduct(Segment, IntoPalm).GetSafeNormal();
				const FVector LocalAxis = ReferenceComponentSpace[JointIndex].GetRotation().UnrotateVector(Axis);
				const bool bTriggerFinger = Arm.Hand == RightArm.Hand && FCString::Strcmp(Finger, TEXT("index")) == 0;
				const bool bThumb = FCString::Strcmp(Finger, TEXT("thumb")) == 0;
				const float Angle = bThumb ? 13.0f : (bTriggerFinger ? 12.0f : 34.0f);
				if (!LocalAxis.IsNearlyZero())
				{
					Arm.FingerCurl.Emplace(JointIndex, FQuat(LocalAxis, FMath::DegreesToRadians(Angle)));
				}
			}
		}
	};

	CacheArm(RightArm, TEXT("r"), -1.0f);
	CacheArm(LeftArm, TEXT("l"), 1.0f);
	if (RightArm.Hand == INDEX_NONE || LeftArm.Hand == INDEX_NONE)
	{
		return false;
	}
	const FVector RestShoulders = (ReferenceComponentSpace[RightArm.Upper].GetLocation() +
		ReferenceComponentSpace[LeftArm.Upper].GetLocation()) * 0.5;
	BodyOffset = FVector(-18.0, 0.0, -42.0) - RestShoulders;
	return true;
}

void UOmegaHandsComponent::PoseArm(const FArm& Arm, const FVector& Shoulder, const FVector& Wrist, const FVector& Pole,
	const FVector& Forward, float Curl)
{
	const USkeletalMesh* Mesh = CastChecked<USkeletalMesh>(GetSkinnedAsset());
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	const FTransform& UpperRef = ReferenceComponentSpace[Arm.Upper];
	const FTransform& LowerRef = ReferenceComponentSpace[Arm.Lower];
	const FTransform& HandRef = ReferenceComponentSpace[Arm.Hand];
	const FVector UpperSegment = LowerRef.GetLocation() - UpperRef.GetLocation();
	const FVector LowerSegment = HandRef.GetLocation() - LowerRef.GetLocation();
	const double UpperLength = UpperSegment.Size();
	const double LowerLength = LowerSegment.Size();
	const FVector Line = (Wrist - Shoulder).GetSafeNormal();
	const double Reach = FMath::Clamp(FVector::Distance(Wrist, Shoulder), FMath::Abs(UpperLength - LowerLength) + 0.1,
		UpperLength + LowerLength - 0.1);
	const double Along = (UpperLength * UpperLength - LowerLength * LowerLength + Reach * Reach) / (2.0 * Reach);
	const double Height = FMath::Sqrt(FMath::Max(0.0, UpperLength * UpperLength - Along * Along));
	const FVector Bend = (Pole - Line * FVector::DotProduct(Pole, Line)).GetSafeNormal();
	const FVector Elbow = Shoulder + Line * Along + Bend * Height;
	const FVector Target = Shoulder + Line * Reach;

	const FTransform Upper(FQuat::FindBetweenNormals(UpperSegment.GetSafeNormal(), (Elbow - Shoulder).GetSafeNormal()) *
		UpperRef.GetRotation(), Shoulder, UpperRef.GetScale3D());
	const FTransform Lower(FQuat::FindBetweenNormals(LowerSegment.GetSafeNormal(), (Target - Elbow).GetSafeNormal()) *
		LowerRef.GetRotation(), Elbow, LowerRef.GetScale3D());
	const FQuat Grip = FRotationMatrix::MakeFromXY(Forward, FVector::UpVector).ToQuat() *
		Arm.PalmBasis.Inverse() * HandRef.GetRotation();
	const FTransform Hand(Grip, Target, HandRef.GetScale3D());
	FTransform ShoulderParent = ReferenceComponentSpace[Skeleton.GetParentIndex(Arm.Upper)];
	ShoulderParent.AddToTranslation(BodyOffset);
	BoneSpaceTransforms[Arm.Upper] = Upper.GetRelativeTransform(ShoulderParent);
	BoneSpaceTransforms[Arm.Lower] = Lower.GetRelativeTransform(Upper);
	BoneSpaceTransforms[Arm.Hand] = Hand.GetRelativeTransform(Lower);
	for (const TPair<int32, FQuat>& Finger : Arm.FingerCurl)
	{
		BoneSpaceTransforms[Finger.Key].ConcatenateRotation(FQuat::Slerp(FQuat::Identity, Finger.Value, Curl));
	}
}

void UOmegaHandsComponent::Present(const FTransform& Weapon, int32 Slot, float Reload, float Reach)
{
	if (!PrepareRig())
	{
		return;
	}
	const USkeletalMesh* Mesh = CastChecked<USkeletalMesh>(GetSkinnedAsset());
	BoneSpaceTransforms = Mesh->GetRefSkeleton().GetRefBonePose();
	BoneSpaceTransforms[0].AddToTranslation(BodyOffset);
	const FVector Origin = Weapon.GetLocation();
	const FVector RightWrist = Origin + FVector(Slot == 1 ? -5.0 : -2.0, 3.0, -9.0);
	const FVector Support = Origin + FVector(Slot == 1 ? 13.0 : 5.0, -5.0, -8.0);
	const FVector LeftWrist = FMath::Lerp(Support + FVector(-8.0 * Reload, -11.0 * Reload, -12.0 * Reload),
		FVector(55.0, -8.0, -13.0), Reach);

	PoseArm(RightArm, FVector(3.0, 20.0, -37.0), RightWrist, FVector(0.0, 0.85, -1.0),
		FVector(0.92, -0.04, 0.38), 0.95f);
	PoseArm(LeftArm, FVector(3.0, -16.0, -37.0), LeftWrist, FVector(0.0, -1.0, -1.0),
		FVector(0.94, 0.22, 0.26), 0.75f * (1.0f - Reach));
	MarkRefreshTransformDirty();
}
