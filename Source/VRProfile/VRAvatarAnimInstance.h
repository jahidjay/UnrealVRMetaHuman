#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "VRAvatarAnimInstance.generated.h"

class UVRTrackingComponent;
class UVRAvatarAnimInstance;

/**
 * Thread-safe AnimInstanceProxy using UE's SafeSetCSBoneTransforms / LocalBlendCSBoneTransforms
 * so parent-to-child bone chains (Neck->Head->Eyes and Arm->ForeArm->Hand->Fingers) never
 * dislocate, warp, or snap out of their sockets.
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
		const FQuat& ControllerQuatCS,
		const FVector& JointTargetCS,
		float Alpha) const;

	FTransform CompWorldTransform = FTransform::Identity;
	FQuat NeckDeltaCS = FQuat::Identity;
	FQuat HeadDeltaCS = FQuat::Identity;
	FQuat EyeDeltaCS = FQuat::Identity;

	FVector LeftHandEffectorCS = FVector::ZeroVector;
	FQuat LeftHandQuatCS = FQuat::Identity;
	FVector LeftElbowTargetCS = FVector::ZeroVector;
	FVector RightHandEffectorCS = FVector::ZeroVector;
	FQuat RightHandQuatCS = FQuat::Identity;
	FVector RightElbowTargetCS = FVector::ZeroVector;

	float HeadAlpha = 0.0f;
	float LeftHandAlpha = 0.0f;
	float RightHandAlpha = 0.0f;
	float MaxReachRatio = 0.97f;
};

/**
 * AnimInstance base class for ABP_VRAvatar.
 */
UCLASS()
class VRPROFILE_API UVRAvatarAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	UVRTrackingComponent* ResolveTrackingComponent();

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Head")
	FRotator HeadTargetWorldRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Eyes")
	float EyeGazeYawDeg = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Eyes")
	float EyeGazePitchDeg = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Hands")
	FVector LeftHandEffectorLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Hands")
	FVector RightHandEffectorLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Weights")
	float HeadTrackingAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Weights")
	float LeftHandIKAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Weights")
	float RightHandIKAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Avatar|Weights")
	float HandIKAlpha = 0.0f;

	/** Forward yaw offset of the imported mesh in Component Space (+90 for Mixamo/RPM +Y-forward meshes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Avatar|Config")
	float MeshForwardYawInComponentSpaceDeg = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Avatar|Config", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NeckFollowWeight = 0.40f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Avatar|Config", meta = (ClampMin = "0.75", ClampMax = "1.0"))
	float MaxArmReachRatio = 0.97f;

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
