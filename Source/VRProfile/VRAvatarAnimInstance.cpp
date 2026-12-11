#include "VRAvatarAnimInstance.h"

#include "VRTrackingComponent.h"
#include "Animation/AnimNodeBase.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "TwoBoneIK.h"

FAnimInstanceProxy* UVRAvatarAnimInstance::CreateAnimInstanceProxy()
{
	return new FVRAvatarAnimInstanceProxy(this);
}

void UVRAvatarAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

void UVRAvatarAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	if (const AActor* Owner = GetOwningActor())
	{
		CachedTrackingComp = Owner->FindComponentByClass<UVRTrackingComponent>();
	}
}

void UVRAvatarAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	UVRTrackingComponent* Tracking = CachedTrackingComp.Get();
	if (!Tracking)
	{
		if (const AActor* Owner = GetOwningActor())
		{
			Tracking = Owner->FindComponentByClass<UVRTrackingComponent>();
			CachedTrackingComp = Tracking;
		}
	}

	if (!Tracking)
	{
		HeadTrackingAlpha = 0.0f;
		LeftHandIKAlpha = 0.0f;
		RightHandIKAlpha = 0.0f;
		HandIKAlpha = 0.0f;
		return;
	}

	const USkeletalMeshComponent* SkelMesh = GetSkelMeshComponent();
	const FVRBodyTrackingTargets& Body = Tracking->BodyTargets;

	EyeGazeYawDeg = Tracking->ResolvedEye.GazeYawDeg * EyeYawScale;
	EyeGazePitchDeg = Tracking->ResolvedEye.GazePitchDeg * EyePitchScale;

	if (Body.bHasHeadTransform)
	{
		HeadTrackingAlpha = 1.0f;
		HeadTargetWorldRotation = Body.HeadWorldTransform.Rotator();
		NeckTargetWorldRotation = FQuat::Slerp(
			SkelMesh ? SkelMesh->GetComponentQuat() : FQuat::Identity,
			Body.HeadWorldTransform.GetRotation(),
			NeckFollowWeight).Rotator();
	}
	else
	{
		HeadTrackingAlpha = 0.0f;
	}

	const float TargetLeftAlpha = (Body.bHasLeftHandTransform && SkelMesh) ? 1.0f : 0.0f;
	const float TargetRightAlpha = (Body.bHasRightHandTransform && SkelMesh) ? 1.0f : 0.0f;
	LeftHandIKAlpha = FMath::FInterpTo(LeftHandIKAlpha, TargetLeftAlpha, DeltaSeconds, 12.0f);
	RightHandIKAlpha = FMath::FInterpTo(RightHandIKAlpha, TargetRightAlpha, DeltaSeconds, 12.0f);
	HandIKAlpha = FMath::Max(LeftHandIKAlpha, RightHandIKAlpha);

	if (SkelMesh && (Body.bHasLeftHandTransform || Body.bHasRightHandTransform))
	{
		if (Body.bHasLeftHandTransform)
		{
			LeftHandEffectorLocation = Body.LeftHandWorldTransform.GetLocation();
			LeftHandEffectorRotation = Body.LeftHandWorldTransform.Rotator();
		}
		if (Body.bHasRightHandTransform)
		{
			RightHandEffectorLocation = Body.RightHandWorldTransform.GetLocation();
			RightHandEffectorRotation = Body.RightHandWorldTransform.Rotator();
		}

		const FVector TorsoCenter = Body.bHasHeadTransform
			? Body.HeadWorldTransform.GetLocation() - FVector(0.0f, 0.0f, 35.0f)
			: SkelMesh->GetComponentLocation() + FVector(0.0f, 0.0f, 125.0f);

		const FRotator FlatHeadYaw(0.0f, Body.HeadWorldTransform.Rotator().Yaw, 0.0f);
		const FVector Forward = FlatHeadYaw.Vector();
		const FVector Right = FRotationMatrix(FlatHeadYaw).GetUnitAxis(EAxis::Y);

		LeftElbowJointTarget = TorsoCenter - Forward * 35.0f - Right * 45.0f - FVector(0.0f, 0.0f, 20.0f);
		RightElbowJointTarget = TorsoCenter - Forward * 35.0f + Right * 45.0f - FVector(0.0f, 0.0f, 20.0f);
	}
}

void FVRAvatarAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	const UVRAvatarAnimInstance* AnimInst = Cast<UVRAvatarAnimInstance>(InAnimInstance);
	if (!AnimInst)
	{
		return;
	}

	const USkeletalMeshComponent* SkelMesh = AnimInst->GetSkelMeshComponent();
	CompWorldTransform = SkelMesh ? SkelMesh->GetComponentTransform() : FTransform::Identity;
	HeadAlpha = AnimInst->HeadTrackingAlpha;
	LeftHandAlpha = AnimInst->LeftHandIKAlpha;
	RightHandAlpha = AnimInst->RightHandIKAlpha;
	NeckBlendWeight = AnimInst->NeckFollowWeight;
	MaxReachRatio = AnimInst->MaxArmReachRatio;

	const FQuat MeshForwardToCS = FRotator(0.0f, AnimInst->MeshForwardYawInComponentSpaceDeg, 0.0f).Quaternion();

	if (HeadAlpha > KINDA_SMALL_NUMBER)
	{
		const FQuat CompWorldQuat = CompWorldTransform.GetRotation();
		const FQuat BodyForwardWorldQuat = CompWorldQuat * MeshForwardToCS;
		const FQuat HmdWorldQuat = AnimInst->HeadTargetWorldRotation.Quaternion();

		const FQuat DeltaWorld = HmdWorldQuat * BodyForwardWorldQuat.Inverse();
		HeadDeltaCS = CompWorldQuat.Inverse() * DeltaWorld * CompWorldQuat;
		HeadDeltaCS.Normalize();
	}
	else
	{
		HeadDeltaCS = FQuat::Identity;
	}

	const FQuat GazeUE = FRotator(AnimInst->EyeGazePitchDeg, AnimInst->EyeGazeYawDeg, 0.0f).Quaternion();
	EyeDeltaCS = MeshForwardToCS * GazeUE * MeshForwardToCS.Inverse();
	EyeDeltaCS.Normalize();

	const FQuat CompWorldInv = CompWorldTransform.GetRotation().Inverse();
	if (LeftHandAlpha > KINDA_SMALL_NUMBER)
	{
		LeftHandEffectorCS = CompWorldTransform.InverseTransformPosition(AnimInst->LeftHandEffectorLocation);
		LeftHandQuatCS = (CompWorldInv * AnimInst->LeftHandEffectorRotation.Quaternion()).GetNormalized();
		LeftElbowTargetCS = CompWorldTransform.InverseTransformPosition(AnimInst->LeftElbowJointTarget);
	}
	if (RightHandAlpha > KINDA_SMALL_NUMBER)
	{
		RightHandEffectorCS = CompWorldTransform.InverseTransformPosition(AnimInst->RightHandEffectorLocation);
		RightHandQuatCS = (CompWorldInv * AnimInst->RightHandEffectorRotation.Quaternion()).GetNormalized();
		RightElbowTargetCS = CompWorldTransform.InverseTransformPosition(AnimInst->RightElbowJointTarget);
	}
}

void FVRAvatarAnimInstanceProxy::ApplyArmTwoBoneIK(
	FCSPose<FCompactPose>& CSPose,
	const FBoneContainer& BoneContainer,
	const FName& UpperArmBone,
	const FName& ForeArmBone,
	const FName& HandBone,
	const FName& MiddleFingerBone,
	const FName& ThumbBone,
	const FVector& EffectorCS,
	const FQuat& ControllerQuatCS,
	const FVector& JointTargetCS,
	float Alpha) const
{
	const int32 UpperPoseIdx = BoneContainer.GetPoseBoneIndexForBoneName(UpperArmBone);
	const int32 ForePoseIdx = BoneContainer.GetPoseBoneIndexForBoneName(ForeArmBone);
	const int32 HandPoseIdx = BoneContainer.GetPoseBoneIndexForBoneName(HandBone);
	if (UpperPoseIdx == INDEX_NONE || ForePoseIdx == INDEX_NONE || HandPoseIdx == INDEX_NONE)
	{
		return;
	}

	const FCompactPoseBoneIndex UpperIdx = BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(UpperPoseIdx));
	const FCompactPoseBoneIndex ForeIdx = BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(ForePoseIdx));
	const FCompactPoseBoneIndex HandIdx = BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(HandPoseIdx));
	if (!UpperIdx.IsValid() || !ForeIdx.IsValid() || !HandIdx.IsValid())
	{
		return;
	}

	const FTransform RefUpperCS = CSPose.GetComponentSpaceTransform(UpperIdx);
	const FTransform RefForeCS = CSPose.GetComponentSpaceTransform(ForeIdx);
	const FTransform RefHandCS = CSPose.GetComponentSpaceTransform(HandIdx);

	// Capture reference finger/thumb vectors BEFORE modifying arm bones so wrist orientation maps 1:1 to controller grip.
	const int32 MidPoseIdx = BoneContainer.GetPoseBoneIndexForBoneName(MiddleFingerBone);
	const int32 ThumbPoseIdx = BoneContainer.GetPoseBoneIndexForBoneName(ThumbBone);
	bool bHasRefHandBasis = false;
	FQuat RefHandBasis = FQuat::Identity;
	if (MidPoseIdx != INDEX_NONE && ThumbPoseIdx != INDEX_NONE)
	{
		const FCompactPoseBoneIndex MidIdx = BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(MidPoseIdx));
		const FCompactPoseBoneIndex ThumbIdx = BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(ThumbPoseIdx));
		if (MidIdx.IsValid() && ThumbIdx.IsValid())
		{
			const FVector RefFingerDir = (CSPose.GetComponentSpaceTransform(MidIdx).GetLocation() - RefHandCS.GetLocation()).GetSafeNormal();
			const FVector RefThumbDir = (CSPose.GetComponentSpaceTransform(ThumbIdx).GetLocation() - RefHandCS.GetLocation()).GetSafeNormal();
			if (!RefFingerDir.IsNearlyZero() && !RefThumbDir.IsNearlyZero())
			{
				RefHandBasis = FRotationMatrix::MakeFromXZ(RefFingerDir, RefThumbDir).ToQuat();
				bHasRefHandBasis = true;
			}
		}
	}

	const FVector UpperPos = RefUpperCS.GetLocation();
	const FVector ForePos = RefForeCS.GetLocation();
	const FVector HandPos = RefHandCS.GetLocation();

	const double UpperLen = (ForePos - UpperPos).Size();
	const double LowerLen = (HandPos - ForePos).Size();
	const double SoftMaxReach = (UpperLen + LowerLen) * FMath::Clamp(static_cast<double>(MaxReachRatio), 0.75, 0.995);

	FVector ClampedEffector = EffectorCS;
	const FVector ToEffector = EffectorCS - UpperPos;
	const double Dist = ToEffector.Size();
	if (Dist > SoftMaxReach && Dist > DOUBLE_KINDA_SMALL_NUMBER)
	{
		ClampedEffector = UpperPos + (ToEffector / Dist) * SoftMaxReach;
	}

	FVector OutForePos = ForePos;
	FVector OutHandPos = HandPos;
	AnimationCore::SolveTwoBoneIK(UpperPos, ForePos, HandPos, JointTargetCS, ClampedEffector, OutForePos, OutHandPos, UpperLen, LowerLen, false, 1.0, 1.0);

	const FVector OldUpperDir = (ForePos - UpperPos).GetSafeNormal();
	const FVector NewUpperDir = (OutForePos - UpperPos).GetSafeNormal();
	const FQuat UpperDelta = FQuat::FindBetweenNormals(OldUpperDir, NewUpperDir);

	const FVector CarriedForeDir = UpperDelta.RotateVector((HandPos - ForePos).GetSafeNormal());
	const FVector NewForeDir = (OutHandPos - OutForePos).GetSafeNormal();
	const FQuat ForeDelta = FQuat::FindBetweenNormals(CarriedForeDir, NewForeDir);
	const FQuat CombinedForeDelta = (ForeDelta * UpperDelta).GetNormalized();

	FTransform SolvedUpperCS = RefUpperCS;
	SolvedUpperCS.SetRotation((UpperDelta * RefUpperCS.GetRotation()).GetNormalized());

	FTransform SolvedForeCS = RefForeCS;
	SolvedForeCS.SetLocation(OutForePos);
	SolvedForeCS.SetRotation((CombinedForeDelta * RefForeCS.GetRotation()).GetNormalized());

	FTransform SolvedHandCS = RefHandCS;
	SolvedHandCS.SetLocation(OutHandPos);
	if (bHasRefHandBasis)
	{
		const FQuat TargetHandBasis = FRotationMatrix::MakeFromXZ(ControllerQuatCS.GetAxisX(), ControllerQuatCS.GetAxisZ()).ToQuat();
		const FQuat WristDelta = TargetHandBasis * RefHandBasis.Inverse();
		SolvedHandCS.SetRotation((WristDelta * RefHandCS.GetRotation()).GetNormalized());
	}
	else
	{
		SolvedHandCS.SetRotation((CombinedForeDelta * RefHandCS.GetRotation()).GetNormalized());
	}

	if (Alpha < 0.999f)
	{
		SolvedUpperCS.BlendWith(RefUpperCS, 1.0f - Alpha);
		SolvedForeCS.BlendWith(RefForeCS, 1.0f - Alpha);
		SolvedHandCS.BlendWith(RefHandCS, 1.0f - Alpha);
	}

	CSPose.SetComponentSpaceTransform(UpperIdx, SolvedUpperCS);
	CSPose.SetComponentSpaceTransform(ForeIdx, SolvedForeCS);
	CSPose.SetComponentSpaceTransform(HandIdx, SolvedHandCS);
}

bool FVRAvatarAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();

	const FBoneContainer& BoneContainer = Output.Pose.GetBoneContainer();
	FCSPose<FCompactPose> CSPose;
	CSPose.InitPose(Output.Pose);

	auto ResolveBone = [&BoneContainer](const FName& BoneName) -> FCompactPoseBoneIndex
	{
		const int32 PoseIdx = BoneContainer.GetPoseBoneIndexForBoneName(BoneName);
		return (PoseIdx != INDEX_NONE)
			? BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIdx))
			: FCompactPoseBoneIndex(INDEX_NONE);
	};

	if (HeadAlpha > KINDA_SMALL_NUMBER)
	{
		const FCompactPoseBoneIndex NeckIdx = ResolveBone(TEXT("Neck"));
		if (NeckIdx.IsValid())
		{
			FTransform NeckCS = CSPose.GetComponentSpaceTransform(NeckIdx);
			const FQuat NeckDelta = FQuat::Slerp(FQuat::Identity, HeadDeltaCS, NeckBlendWeight * HeadAlpha);
			NeckCS.SetRotation((NeckDelta * NeckCS.GetRotation()).GetNormalized());
			CSPose.SetComponentSpaceTransform(NeckIdx, NeckCS);
		}

		const FCompactPoseBoneIndex HeadIdx = ResolveBone(TEXT("Head"));
		if (HeadIdx.IsValid())
		{
			FTransform HeadCS = CSPose.GetComponentSpaceTransform(HeadIdx);
			const FQuat RemainingHeadDelta = FQuat::Slerp(FQuat::Identity, HeadDeltaCS, (1.0f - NeckBlendWeight) * HeadAlpha);
			HeadCS.SetRotation((RemainingHeadDelta * HeadCS.GetRotation()).GetNormalized());
			CSPose.SetComponentSpaceTransform(HeadIdx, HeadCS);
		}
	}

	if (!EyeDeltaCS.IsIdentity(KINDA_SMALL_NUMBER))
	{
		const FQuat EyeDeltaInRotatedHeadCS = HeadDeltaCS * EyeDeltaCS * HeadDeltaCS.Inverse();

		const FCompactPoseBoneIndex LeftEyeIdx = ResolveBone(TEXT("LeftEye"));
		if (LeftEyeIdx.IsValid())
		{
			FTransform LeftEyeCS = CSPose.GetComponentSpaceTransform(LeftEyeIdx);
			LeftEyeCS.SetRotation((EyeDeltaInRotatedHeadCS * LeftEyeCS.GetRotation()).GetNormalized());
			CSPose.SetComponentSpaceTransform(LeftEyeIdx, LeftEyeCS);
		}

		const FCompactPoseBoneIndex RightEyeIdx = ResolveBone(TEXT("RightEye"));
		if (RightEyeIdx.IsValid())
		{
			FTransform RightEyeCS = CSPose.GetComponentSpaceTransform(RightEyeIdx);
			RightEyeCS.SetRotation((EyeDeltaInRotatedHeadCS * RightEyeCS.GetRotation()).GetNormalized());
			CSPose.SetComponentSpaceTransform(RightEyeIdx, RightEyeCS);
		}
	}

	if (LeftHandAlpha > KINDA_SMALL_NUMBER)
	{
		ApplyArmTwoBoneIK(CSPose, BoneContainer, TEXT("LeftArm"), TEXT("LeftForeArm"), TEXT("LeftHand"), TEXT("LeftHandMiddle1"), TEXT("LeftHandThumb1"), LeftHandEffectorCS, LeftHandQuatCS, LeftElbowTargetCS, LeftHandAlpha);
	}
	if (RightHandAlpha > KINDA_SMALL_NUMBER)
	{
		ApplyArmTwoBoneIK(CSPose, BoneContainer, TEXT("RightArm"), TEXT("RightForeArm"), TEXT("RightHand"), TEXT("RightHandMiddle1"), TEXT("RightHandThumb1"), RightHandEffectorCS, RightHandQuatCS, RightElbowTargetCS, RightHandAlpha);
	}

	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(CSPose, Output.Pose);
	return true;
}
