#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "VRAvatarAnimInstance.generated.h"

class UVRTrackingComponent;
class UVRAvatarAnimInstance;

/**
 * Thread-safe AnimInstanceProxy evaluating VR Head/Neck rotation, strictly independent
 * LeftEye/RightEye gaze bone rotations, and TwoBoneIK arm chains directly in Component Space
 * using conjugate delta-quaternions (invariant to glTF/Mixamo bone roll offsets).
 */
USTRUCT()
struct FVRAvatarAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FVRAvatarAnimInstanceProxy() = default;
	explicit FVRAvatarAnimInstanceProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	void ApplyArmTwoBoneIK(
		FCSPose<FCompactPose>& CSPose,
		const FBoneContainer& BoneContainer,
		const FName& UpperArmBone,
		const FName& ForeArmBone,
		const FName& HandBone,
		const FVector& EffectorCS,
		const FVector& JointTargetCS) const;

	FTransform CompWorldTransform = FTransform::Identity;
	FQuat HeadDeltaCS = FQuat::Identity;
	FQuat EyeDeltaCS = FQuat::Identity;

	FVector LeftHandEffectorCS = FVector::ZeroVector;
	FVector LeftElbowTargetCS = FVector::ZeroVector;
	FVector RightHandEffectorCS = FVector::ZeroVector;
	FVector RightElbowTargetCS = FVector::ZeroVector;

	float HeadAlpha = 0.0f;
	float HandAlpha = 0.0f;
	float NeckBlendWeight = 0.42f;
};

/**
 * AnimInstance base class for ABP_VRAvatar.
 * Pulls live/simulated tracking data from UVRTrackingComponent on the game thread and
 * exposes inspectable bone targets to Blueprint while evaluating the pose in C++.
 */
UCLASS()
class VRPROFILE_API UVRAvatarAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	// --- AnimGraph / Blueprint Inspectable Read-Only State ---

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Head")
	FRotator HeadTargetWorldRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Head")
	FRotator NeckTargetWorldRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Eyes")
	float EyeGazeYawDeg = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Eyes")
	float EyeGazePitchDeg = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Hands")
	FVector LeftHandEffectorLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Hands")
	FVector LeftElbowJointTarget = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Hands")
	FVector RightHandEffectorLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Hands")
	FVector RightElbowJointTarget = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Weights")
	float HeadTrackingAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Weights")
	float HandIKAlpha = 0.0f;

	// --- Blueprint-Configurable Tuning Parameters ---

	/** Forward yaw offset of the imported mesh in Component Space (+90 for Mixamo/RPM +Y-forward meshes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Avatar|Config")
	float MeshForwardYawInComponentSpaceDeg = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Avatar|Config", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NeckFollowWeight = 0.42f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Avatar|Config")
	float EyeYawScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Avatar|Config")
	float EyePitchScale = 1.0f;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	friend struct FVRAvatarAnimInstanceProxy;

	UPROPERTY(Transient)
	TWeakObjectPtr<UVRTrackingComponent> CachedTrackingComp;
};
