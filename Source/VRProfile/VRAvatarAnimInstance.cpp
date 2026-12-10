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

	if (Body.bHasHandTransforms && SkelMesh)
	{
		HandIKAlpha = 1.0f;
		LeftHandEffectorLocation = Body.LeftHandWorldTransform.GetLocation();
		RightHandEffectorLocation = Body.RightHandWorldTransform.GetLocation();

		const FVector TorsoCenter = Body.bHasHeadTransform
			? Body.HeadWorldTransform.GetLocation() - FVector(0.0f, 0.0f, 35.0f)
			: SkelMesh->GetComponentLocation() + FVector(0.0f, 0.0f, 125.0f);

		const FRotator FlatHeadYaw(0.0f, Body.HeadWorldTransform.Rotator().Yaw, 0.0f);
		const FVector Forward = FlatHeadYaw.Vector();
		const FVector Right = FRotationMatrix(FlatHeadYaw).GetUnitAxis(EAxis::Y);

		LeftElbowJointTarget = TorsoCenter - Forward * 35.0f - Right * 45.0f - FVector(0.0f, 0.0f, 15.0f);
		RightElbowJointTarget = TorsoCenter - Forward * 35.0f + Right * 45.0f - FVector(0.0f, 0.0f, 15.0f);
	}
	else
	{
		HandIKAlpha = 0.0f;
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
	HandAlpha = AnimInst->HandIKAlpha;
	NeckBlendWeight = AnimInst->NeckFollowWeight;

	const FQuat MeshForwardToCS = FRotator(0.0f, AnimInst->MeshForwardYawInComponentSpaceDeg, 0.0f).Quaternion();

	// Compute pure head delta in Component Space (0 when HMD looks straight along avatar forward).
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

	// Independent eye gaze delta mapped from UE (+X forward, +Y right, +Z up) into Mesh Component Space.
	const FQuat GazeUE = FRotator(AnimInst->EyeGazePitchDeg, AnimInst->EyeGazeYawDeg, 0.0f).Quaternion();
	EyeDeltaCS = MeshForwardToCS * GazeUE * MeshForwardToCS.Inverse();
	EyeDeltaCS.Normalize();

	if (HandAlpha > KINDA_SMALL_NUMBER)
	{
		LeftHandEffectorCS = CompWorldTransform.InverseTransformPosition(AnimInst->LeftHandEffectorLocation);
		LeftElbowTargetCS = CompWorldTransform.InverseTransformPosition(AnimInst->LeftElbowJointTarget);
		RightHandEffectorCS = CompWorldTransform.InverseTransformPosition(AnimInst->RightHandEffectorLocation);
		RightElbowTargetCS = CompWorldTransform.InverseTransformPosition(AnimInst->RightElbowJointTarget);
	}
}

void FVRAvatarAnimInstanceProxy::ApplyArmTwoBoneIK(
	FCSPose<FCompactPose>& CSPose,
	const FBoneContainer& BoneContainer,
	const FName& UpperArmBone,
	const FName& ForeArmBone,
	const FName& HandBone,
	const FVector& EffectorCS,
	const FVector& JointTargetCS) const
{
	const FCompactPoseBoneIndex UpperIdx = BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(BoneContainer.GetPoseBoneIndexForBoneName(UpperArmBone)));
	const FCompactPoseBoneIndex ForeIdx = BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(BoneContainer.GetPoseBoneIndexForBoneName(ForeArmBone)));
	const FCompactPoseBoneIndex HandIdx = BoneContainer.MakeCompactPoseIndex(FMeshPoseBoneIndex(BoneContainer.GetPoseBoneIndexForBoneName(HandBone)));

	if (!UpperIdx.IsValid() || !ForeIdx.IsValid() || !HandIdx.IsValid())
	{
		return;
	}

	FTransform UpperCS = CSPose.GetComponentSpaceTransform(UpperIdx);
	FTransform ForeCS = CSPose.GetComponentSpaceTransform(ForeIdx);
	FTransform HandCS = CSPose.GetComponentSpaceTransform(HandIdx);

	AnimationCore::SolveTwoBoneIK(UpperCS, ForeCS, HandCS, JointTargetCS, EffectorCS, false, 1.0, 1.0);

	CSPose.SetComponentSpaceTransform(UpperIdx, UpperCS);
	CSPose.SetComponentSpaceTransform(ForeIdx, ForeCS);
	CSPose.SetComponentSpaceTransform(HandIdx, HandCS);
}

bool FVRAvatarAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	// Start cleanly from the avatar's reference pose.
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

	// 1. Neck & Head orientation from HMD (live in VR, camera in desktop preview).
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

	// 2. LeftEye & RightEye rotations (strictly independent of Head rotation).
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

	// 3. Left & Right Arm TwoBoneIK from Touch Controllers.
	if (HandAlpha > KINDA_SMALL_NUMBER)
	{
		ApplyArmTwoBoneIK(CSPose, BoneContainer, TEXT("LeftArm"), TEXT("LeftForeArm"), TEXT("LeftHand"), LeftHandEffectorCS, LeftElbowTargetCS);
		ApplyArmTwoBoneIK(CSPose, BoneContainer, TEXT("RightArm"), TEXT("RightForeArm"), TEXT("RightHand"), RightHandEffectorCS, RightElbowTargetCS);
	}

	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(CSPose, Output.Pose);
	return true;
}
