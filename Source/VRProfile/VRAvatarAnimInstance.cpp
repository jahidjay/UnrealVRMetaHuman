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

UVRTrackingComponent* UVRAvatarAnimInstance::ResolveTrackingComponent()
{
	if (!CachedTrackingComp.IsValid())
	{
		if (const AActor* Owner = GetOwningActor())
		{
			CachedTrackingComp = Owner->FindComponentByClass<UVRTrackingComponent>();
		}
	}
	return CachedTrackingComp.Get();
}

void UVRAvatarAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	ResolveTrackingComponent();
}

void UVRAvatarAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
}

void FVRAvatarAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	UVRAvatarAnimInstance* AnimInst = Cast<UVRAvatarAnimInstance>(InAnimInstance);
	if (!AnimInst)
	{
		return;
	}

	// Read directly from UVRTrackingComponent on Game Thread in PreUpdate so CompWorldTransform
	// and all HMD/Controller targets come from the EXACT same tick with zero 1-frame desync!
	UVRTrackingComponent* Tracking = AnimInst->ResolveTrackingComponent();
	const USkeletalMeshComponent* SkelMesh = AnimInst->GetSkelMeshComponent();
	if (!Tracking || !SkelMesh)
	{
		HeadAlpha = 0.0f;
		LeftHandAlpha = 0.0f;
		RightHandAlpha = 0.0f;
		return;
	}

	CompWorldTransform = SkelMesh->GetComponentTransform();
	MaxReachRatio = AnimInst->MaxArmReachRatio;

	const FVRBodyTrackingTargets& Body = Tracking->BodyTargets;
	const FQuat MeshForwardToCS = FRotator(0.0f, AnimInst->MeshForwardYawInComponentSpaceDeg, 0.0f).Quaternion();

	// 1. Head & Neck targets (clamped to human anatomical range so neck never twists inside-out)
	if (Body.bHasHeadTransform)
	{
		HeadAlpha = 1.0f;
		AnimInst->HeadTrackingAlpha = 1.0f;
		AnimInst->HeadTargetWorldRotation = Body.HeadWorldTransform.Rotator();

		const FQuat CompWorldQuat = CompWorldTransform.GetRotation();
		const FQuat BodyForwardWorldQuat = CompWorldQuat * MeshForwardToCS;
		const FQuat RawDeltaWorld = Body.HeadWorldTransform.GetRotation() * BodyForwardWorldQuat.Inverse();

		// Clamp relative head angles in UE Forward frame (+X fwd, +Y right, +Z up) before conjugating to CS.
		FRotator RelRot = RawDeltaWorld.Rotator();
		RelRot.Yaw = FMath::Clamp(FMath::UnwindDegrees(RelRot.Yaw), -58.0f, 58.0f);
		RelRot.Pitch = FMath::Clamp(FMath::UnwindDegrees(RelRot.Pitch), -48.0f, 48.0f);
		RelRot.Roll = FMath::Clamp(FMath::UnwindDegrees(RelRot.Roll), -32.0f, 32.0f);

		const FQuat ClampedLocalUE = RelRot.Quaternion();
		const FQuat NeckLocalUE = FRotator(
			RelRot.Pitch * AnimInst->NeckFollowWeight,
			RelRot.Yaw * AnimInst->NeckFollowWeight,
			RelRot.Roll * AnimInst->NeckFollowWeight).Quaternion();

		HeadDeltaCS = (MeshForwardToCS * ClampedLocalUE * MeshForwardToCS.Inverse()).GetNormalized();
		NeckDeltaCS = (MeshForwardToCS * NeckLocalUE * MeshForwardToCS.Inverse()).GetNormalized();
	}
	else
	{
		HeadAlpha = 0.0f;
		AnimInst->HeadTrackingAlpha = 0.0f;
		HeadDeltaCS = FQuat::Identity;
		NeckDeltaCS = FQuat::Identity;
	}

	// 2. Eye gaze delta (strictly decoupled from Head)
	AnimInst->EyeGazeYawDeg = Tracking->ResolvedEye.GazeYawDeg * AnimInst->EyeYawScale;
	AnimInst->EyeGazePitchDeg = Tracking->ResolvedEye.GazePitchDeg * AnimInst->EyePitchScale;
	const FQuat GazeUE = FRotator(AnimInst->EyeGazePitchDeg, AnimInst->EyeGazeYawDeg, 0.0f).Quaternion();
	EyeDeltaCS = (MeshForwardToCS * GazeUE * MeshForwardToCS.Inverse()).GetNormalized();

	// 3. Hand IK targets + behind-torso elbow pole targets
	const float TargetLeft = Body.bHasLeftHandTransform ? 1.0f : 0.0f;
	const float TargetRight = Body.bHasRightHandTransform ? 1.0f : 0.0f;
	AnimInst->LeftHandIKAlpha = FMath::FInterpTo(AnimInst->LeftHandIKAlpha, TargetLeft, DeltaSeconds, 14.0f);
	AnimInst->RightHandIKAlpha = FMath::FInterpTo(AnimInst->RightHandIKAlpha, TargetRight, DeltaSeconds, 14.0f);
	AnimInst->HandIKAlpha = FMath::Max(AnimInst->LeftHandIKAlpha, AnimInst->RightHandIKAlpha);

	LeftHandAlpha = AnimInst->LeftHandIKAlpha;
	RightHandAlpha = AnimInst->RightHandIKAlpha;

	if (LeftHandAlpha > KINDA_SMALL_NUMBER || RightHandAlpha > KINDA_SMALL_NUMBER)
	{
		const FVector TorsoCenter = Body.bHasHeadTransform
			? Body.HeadWorldTransform.GetLocation() - FVector(0.0f, 0.0f, 36.0f)
			: CompWorldTransform.GetLocation() + FVector(0.0f, 0.0f, 125.0f);

		// Base elbow pole targets off the stable avatar torso forward/right (not head pitch/roll!).
		const FQuat BodyForwardWorldQuat = CompWorldTransform.GetRotation() * MeshForwardToCS;
		const FVector Forward = BodyForwardWorldQuat.GetAxisX();
		const FVector Right = BodyForwardWorldQuat.GetAxisY();

		const FVector LeftElbowWorld = TorsoCenter - Forward * 32.0f - Right * 42.0f - FVector(0.0f, 0.0f, 22.0f);
		const FVector RightElbowWorld = TorsoCenter - Forward * 32.0f + Right * 42.0f - FVector(0.0f, 0.0f, 22.0f);

		const FQuat CompWorldInv = CompWorldTransform.GetRotation().Inverse();

		if (LeftHandAlpha > KINDA_SMALL_NUMBER)
		{
			if (Body.bHasLeftHandTransform)
			{
				AnimInst->LeftHandEffectorLocation = Body.LeftHandWorldTransform.GetLocation();
			}
			LeftHandEffectorCS = CompWorldTransform.InverseTransformPosition(AnimInst->LeftHandEffectorLocation);
			LeftHandQuatCS = (CompWorldInv * Body.LeftHandWorldTransform.GetRotation()).GetNormalized();
			LeftElbowTargetCS = CompWorldTransform.InverseTransformPosition(LeftElbowWorld);
		}
		if (RightHandAlpha > KINDA_SMALL_NUMBER)
		{
			if (Body.bHasRightHandTransform)
			{
				AnimInst->RightHandEffectorLocation = Body.RightHandWorldTransform.GetLocation();
			}
			RightHandEffectorCS = CompWorldTransform.InverseTransformPosition(AnimInst->RightHandEffectorLocation);
			RightHandQuatCS = (CompWorldInv * Body.RightHandWorldTransform.GetRotation()).GetNormalized();
			RightElbowTargetCS = CompWorldTransform.InverseTransformPosition(RightElbowWorld);
		}
	}
}

void FVRAvatarAnimInstanceProxy::ApplyArmTwoBoneIK(
	FCSPose<FCompactPose>& CSPose,
	const FBoneContainer& BoneContainer,
	const FName& UpperArmBone,
	const FName& ForeArmBone,
	const FName& HandBone,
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

	// Match Epic's exact FAnimNode_TwoBoneIK pipeline: never evaluate child finger bones in CSPose!
	const FTransform EndBoneLocalTransform = CSPose.GetLocalSpaceTransform(HandIdx);
	FTransform UpperLimbCS = CSPose.GetComponentSpaceTransform(UpperIdx);
	FTransform LowerLimbCS = CSPose.GetComponentSpaceTransform(ForeIdx);
	FTransform EndBoneCS = CSPose.GetComponentSpaceTransform(HandIdx);

	const FVector RootPos = UpperLimbCS.GetLocation();
	const double UpperLen = (LowerLimbCS.GetLocation() - RootPos).Size();
	const double LowerLen = (EndBoneCS.GetLocation() - LowerLimbCS.GetLocation()).Size();
	const double SoftMaxReach = (UpperLen + LowerLen) * FMath::Clamp(static_cast<double>(MaxReachRatio), 0.75, 0.99);

	FVector ClampedEffector = EffectorCS;
	const FVector ToEffector = EffectorCS - RootPos;
	const double Dist = ToEffector.Size();
	if (Dist > SoftMaxReach && Dist > DOUBLE_KINDA_SMALL_NUMBER)
	{
		ClampedEffector = RootPos + (ToEffector / Dist) * SoftMaxReach;
	}

	AnimationCore::SolveTwoBoneIK(UpperLimbCS, LowerLimbCS, EndBoneCS, JointTargetCS, ClampedEffector, false, 1.0, 1.0);

	// Lock wrist joint 100% into forearm socket (FAnimNode_TwoBoneIK::bMaintainEffectorRelRot)
	// so the hand and fingers NEVER dislocate, warp, or snap out of the wrist socket!
	EndBoneCS = EndBoneLocalTransform * LowerLimbCS;
	EndBoneCS.NormalizeRotation();

	// Note: BoneIndices must be sorted parent-before-child for LocalBlendCSBoneTransforms.
	TArray<FBoneTransform, TInlineAllocator<3>> ArmTransforms;
	ArmTransforms.Add(FBoneTransform(UpperIdx, UpperLimbCS));
	ArmTransforms.Add(FBoneTransform(ForeIdx, LowerLimbCS));
	ArmTransforms.Add(FBoneTransform(HandIdx, EndBoneCS));
	ArmTransforms.Sort(FCompareBoneTransformIndex());

	CSPose.LocalBlendCSBoneTransforms(ArmTransforms, Alpha);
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

	// 1. Neck & Head: preserve exact local Head-to-Neck socket offset and commit via SafeSetCSBoneTransforms!
	if (HeadAlpha > KINDA_SMALL_NUMBER)
	{
		const FCompactPoseBoneIndex NeckIdx = ResolveBone(TEXT("Neck"));
		const FCompactPoseBoneIndex HeadIdx = ResolveBone(TEXT("Head"));

		if (NeckIdx.IsValid() && HeadIdx.IsValid())
		{
			const FTransform RefNeckCS = CSPose.GetComponentSpaceTransform(NeckIdx);
			const FTransform RefHeadCS = CSPose.GetComponentSpaceTransform(HeadIdx);
			const FTransform HeadLocal = CSPose.GetLocalSpaceTransform(HeadIdx);

			FTransform NewNeckCS = RefNeckCS;
			NewNeckCS.SetRotation((NeckDeltaCS * RefNeckCS.GetRotation()).GetNormalized());

			// Anchor Head translation strictly to the rotated Neck tip so Head can NEVER leave its socket!
			FTransform NewHeadCS = HeadLocal * NewNeckCS;
			NewHeadCS.SetRotation((HeadDeltaCS * RefHeadCS.GetRotation()).GetNormalized());

			TArray<FBoneTransform, TInlineAllocator<2>> HeadChain;
			HeadChain.Add(FBoneTransform(NeckIdx, NewNeckCS));
			HeadChain.Add(FBoneTransform(HeadIdx, NewHeadCS));
			HeadChain.Sort(FCompareBoneTransformIndex());
			CSPose.LocalBlendCSBoneTransforms(HeadChain, HeadAlpha);
		}
	}

	// 2. Independent LeftEye & RightEye rotations (socket-locked to rotated Head via SafeSetCSBoneTransforms)
	if (!EyeDeltaCS.IsIdentity(KINDA_SMALL_NUMBER))
	{
		const FQuat EyeDeltaInRotatedHeadCS = (HeadDeltaCS * EyeDeltaCS * HeadDeltaCS.Inverse()).GetNormalized();
		const FCompactPoseBoneIndex LeftEyeIdx = ResolveBone(TEXT("LeftEye"));
		const FCompactPoseBoneIndex RightEyeIdx = ResolveBone(TEXT("RightEye"));

		TArray<FBoneTransform, TInlineAllocator<2>> EyeTransforms;
		if (LeftEyeIdx.IsValid())
		{
			FTransform LeftEyeCS = CSPose.GetComponentSpaceTransform(LeftEyeIdx);
			LeftEyeCS.SetRotation((EyeDeltaInRotatedHeadCS * LeftEyeCS.GetRotation()).GetNormalized());
			EyeTransforms.Add(FBoneTransform(LeftEyeIdx, LeftEyeCS));
		}
		if (RightEyeIdx.IsValid())
		{
			FTransform RightEyeCS = CSPose.GetComponentSpaceTransform(RightEyeIdx);
			RightEyeCS.SetRotation((EyeDeltaInRotatedHeadCS * RightEyeCS.GetRotation()).GetNormalized());
			EyeTransforms.Add(FBoneTransform(RightEyeIdx, RightEyeCS));
		}
		if (EyeTransforms.Num() > 0)
		{
			EyeTransforms.Sort(FCompareBoneTransformIndex());
			CSPose.SafeSetCSBoneTransforms(EyeTransforms);
		}
	}

	// 3. Left & Right Arm TwoBoneIK using Epic's LocalBlendCSBoneTransforms
	if (LeftHandAlpha > KINDA_SMALL_NUMBER)
	{
		ApplyArmTwoBoneIK(CSPose, BoneContainer, TEXT("LeftArm"), TEXT("LeftForeArm"), TEXT("LeftHand"), LeftHandEffectorCS, LeftHandQuatCS, LeftElbowTargetCS, LeftHandAlpha);
	}
	if (RightHandAlpha > KINDA_SMALL_NUMBER)
	{
		ApplyArmTwoBoneIK(CSPose, BoneContainer, TEXT("RightArm"), TEXT("RightForeArm"), TEXT("RightHand"), RightHandEffectorCS, RightHandQuatCS, RightElbowTargetCS, RightHandAlpha);
	}

	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(CSPose, Output.Pose);
	return true;
}
