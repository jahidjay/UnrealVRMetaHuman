#pragma once

#include "CoreMinimal.h"
#include "VRTrackingTypes.generated.h"

/** Where a tracking channel's active data originates. */
UENUM(BlueprintType)
enum class EVRTrackingSource : uint8
{
	Live        UMETA(DisplayName = "LIVE"),
	Simulated   UMETA(DisplayName = "SIMULATED"),
	Unavailable UMETA(DisplayName = "UNAVAILABLE")
};

/** Validation outcome for a channel after finite/confidence/staleness checks. */
UENUM(BlueprintType)
enum class EVRChannelValidity : uint8
{
	Valid            UMETA(DisplayName = "VALID"),
	InvalidFallback  UMETA(DisplayName = "INVALID -> NEUTRAL"),
	DisabledFallback UMETA(DisplayName = "DISABLED -> NEUTRAL"),
	StaleFallback    UMETA(DisplayName = "STALE -> NEUTRAL")
};

/** User-selectable input routing for eye or face channels. */
UENUM(BlueprintType)
enum class EVRChannelInputMode : uint8
{
	AutoPreferLive   UMETA(DisplayName = "Auto (Prefer Live)"),
	ForceSimulated   UMETA(DisplayName = "Simulated Controls"),
	DisabledFallback UMETA(DisplayName = "Disabled (Neutral Fallback)")
};

/** Raw eye tracking sample from OpenXR EyeTracker, MetaXR Quest Pro, or test sliders. */
USTRUCT(BlueprintType)
struct FVRRawEyeSample
{
	GENERATED_BODY()

	/** Head-relative horizontal gaze in degrees (-left, +right). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Eye")
	float GazeYawDeg = 0.0f;

	/** Head-relative vertical gaze in degrees (-down, +up). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Eye")
	float GazePitchDeg = 0.0f;

	/** Eyelid closure [0 = open, 1 = closed]. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Eye", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlinkLeft = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Eye", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlinkRight = 0.0f;

	/** Sensor confidence [0..1]. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Eye", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Confidence = 1.0f;

	/** World time seconds when the sample was produced. */
	UPROPERTY(BlueprintReadWrite, Category = "VR Tracking|Eye")
	double TimestampSec = 0.0;

	UPROPERTY(BlueprintReadWrite, Category = "VR Tracking|Eye")
	bool bHasSample = false;
};

/** Raw face/mouth sample from MetaXR FaceTracking2 (Quest Pro) or simulated controls. */
USTRUCT(BlueprintType)
struct FVRRawFaceSample
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Face", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float JawOpen = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Face", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MouthSmile = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Face", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MouthPucker = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Face", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MouthFunnel = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Face", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MouthFrown = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Face", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BrowRaise = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Face", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VisemeAA = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Face", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VisemeOH = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Face", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VisemeOU = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Face", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VisemeEE = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Face", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Confidence = 1.0f;

	UPROPERTY(BlueprintReadWrite, Category = "VR Tracking|Face")
	double TimestampSec = 0.0;

	UPROPERTY(BlueprintReadWrite, Category = "VR Tracking|Face")
	bool bHasSample = false;
};

/** Validated, clamped, and fallback-smoothed eye output applied to bones + morphs. */
USTRUCT(BlueprintType)
struct FVRResolvedEyeState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Eye")
	EVRTrackingSource Source = EVRTrackingSource::Unavailable;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Eye")
	EVRChannelValidity Validity = EVRChannelValidity::DisabledFallback;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Eye")
	float GazeYawDeg = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Eye")
	float GazePitchDeg = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Eye")
	float BlinkLeft = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Eye")
	float BlinkRight = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Eye")
	bool bIsNeutralFallback = true;
};

/** Validated, clamped, and fallback-smoothed face output applied to blendshapes. */
USTRUCT(BlueprintType)
struct FVRResolvedFaceState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	EVRTrackingSource Source = EVRTrackingSource::Unavailable;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	EVRChannelValidity Validity = EVRChannelValidity::DisabledFallback;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	float JawOpen = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	float MouthSmile = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	float MouthPucker = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	float MouthFunnel = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	float MouthFrown = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	float BrowRaise = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	float VisemeAA = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	float VisemeOH = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	float VisemeOU = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	float VisemeEE = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	bool bSpeakingTestActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Face")
	bool bIsNeutralFallback = true;
};

/** Runtime / HMD discovery and height calibration state. */
USTRUCT(BlueprintType)
struct FVRCalibrationState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Calibration")
	FString ActiveRuntimeName = TEXT("None");

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Calibration")
	FString ActiveHMDName = TEXT("None");

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Calibration")
	FString RuntimeVersion = TEXT("Unknown");

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Calibration")
	EVRTrackingSource BodyTrackingSource = EVRTrackingSource::Unavailable;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Calibration")
	bool bEyeHardwareDetected = false;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Calibration")
	bool bFaceHardwareDetected = false;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Calibration")
	float MeasuredEyeHeightCm = 160.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Calibration")
	float AvatarReferenceEyeHeightCm = 158.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Calibration")
	float AppliedHeightScale = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Calibration")
	bool bHasCalibrated = false;
};

/** World-space upper-body targets consumed by UVRAvatarAnimInstance. */
USTRUCT(BlueprintType)
struct FVRBodyTrackingTargets
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Body")
	FTransform HeadWorldTransform = FTransform::Identity;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Body")
	FTransform LeftHandWorldTransform = FTransform::Identity;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Body")
	FTransform RightHandWorldTransform = FTransform::Identity;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Body")
	bool bHasHeadTransform = false;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Body")
	bool bHasLeftHandTransform = false;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Body")
	bool bHasRightHandTransform = false;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Body")
	bool bHasHandTransforms = false;
};
