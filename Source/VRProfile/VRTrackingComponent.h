#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VRTrackingTypes.h"
#include "VRTrackingComponent.generated.h"

class UControlRigComponent;
class USkeletalMeshComponent;
class USceneComponent;
class UTexture;
class UVRTrackingHUDWidget;

/**
 * Owns XR runtime inspection, live/simulated tracking routing, input validation,
 * neutral fallback decay, height calibration, and ARKit/Oculus morph-target mapping.
 *
 * Quest Pro integration note:
 * Live Quest Pro sensors enter through SubmitExternalLiveEyeSample() and
 * SubmitExternalLiveFaceSample() (from MetaXR XR_FB_eye_tracking_social /
 * XR_FB_face_tracking2) or UE's OpenXREyeTracker (XR_EXT_eye_gaze_interaction),
 * sharing the exact same validation, fallback, and avatar mapping path.
 */
UCLASS(ClassGroup = (VRProfile), meta = (BlueprintSpawnableComponent))
class VRPROFILE_API UVRTrackingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UVRTrackingComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- Setup & Binding ---

	/** Bind the avatar skeletal mesh whose morph targets and root alignment this component drives. */
	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Setup")
	void BindAvatarMesh(USkeletalMeshComponent* InAvatarMesh);

	UFUNCTION(BlueprintPure, Category = "VR Tracking|Setup")
	USkeletalMeshComponent* GetAvatarMesh() const { return AvatarMesh; }

	UFUNCTION(BlueprintPure, Category = "VR Tracking|Setup")
	USkeletalMeshComponent* GetFaceMesh() const { return FaceMesh; }

	/** Bind the HMD camera and left/right motion controller scene components for live embodiment. */
	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Setup")
	void BindTrackingComponents(USceneComponent* InHMDComponent, USceneComponent* InLeftHandComponent, USceneComponent* InRightHandComponent);

	/** Automatically discovers HMD camera, Left/Right grip motion controllers, and AvatarMesh on Owner Pawn. */
	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Setup")
	void AutoBindFromOwnerPawn();

	// --- Calibration & Spectator ---

	/** Measure current HMD floor height, scale avatar to match user eye height, and recenter HMD yaw/XY. */
	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Calibration")
	void CalibrateHeightAndRecenter(bool bRecenterYawAndXY = true);

	/** Route a mirror/spectator RenderTarget to the PC desktop window while keeping the HMD first-person. */
	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Spectator")
	void SetDesktopSpectatorTexture(UTexture* SpectatorTexture, bool bEnableSpectatorView);

	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Spectator")
	void ToggleDesktopSpectatorMode();

	// --- Mode & Test Controls (Blueprint + UI) ---

	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Controls")
	void SetEyeInputMode(EVRChannelInputMode NewMode);

	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Controls")
	void SetFaceInputMode(EVRChannelInputMode NewMode);

	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Controls")
	void SetSimulatedEyeInput(float YawDeg, float PitchDeg, float BlinkLeft, float BlinkRight);

	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Controls")
	void SetSimulatedFaceInput(float JawOpen, float Smile, float Pucker, float Funnel, float Frown, float BrowRaise);

	/** Toggle deterministic speaking test sequence (strictly labelled SIMULATED). */
	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Controls")
	void SetSimulatedSpeakingTest(bool bEnabled);

	/** Inject invalid (NaN / zero-confidence) frames to demonstrate validation and neutral fallback. */
	UFUNCTION(BlueprintCallable, Category = "VR Tracking|Controls")
	void SetForceInvalidDataTest(bool bEnabled);

	// --- Quest Pro / External Live Sensor Ingestion Seam ---

	/**
	 * Feed live eye tracking from a vendor plugin (e.g. MetaXR UOculusXREyeTrackingFunctionLibrary
	 * backed by XR_FB_eye_tracking_social on Quest Pro).
	 */
	UFUNCTION(BlueprintCallable, Category = "VR Tracking|LiveIngestion")
	void SubmitExternalLiveEyeSample(const FVRRawEyeSample& InSample);

	/**
	 * Feed live facial expression weights from a vendor plugin (e.g. MetaXR
	 * UOculusXRFaceTrackingFunctionLibrary backed by XR_FB_face_tracking2 on Quest Pro).
	 */
	UFUNCTION(BlueprintCallable, Category = "VR Tracking|LiveIngestion")
	void SubmitExternalLiveFaceSample(const FVRRawFaceSample& InSample);

	// --- Presentation Helpers ---

	UFUNCTION(BlueprintPure, Category = "VR Tracking|UI")
	static FString SourceToDisplayLabel(EVRTrackingSource Source);

	UFUNCTION(BlueprintPure, Category = "VR Tracking|UI")
	static FLinearColor SourceToBadgeColor(EVRTrackingSource Source);

	UFUNCTION(BlueprintPure, Category = "VR Tracking|UI")
	static FString ValidityToDisplayLabel(EVRChannelValidity Validity);

	UFUNCTION(BlueprintPure, Category = "VR Tracking|UI")
	FString BuildStatusSummaryText() const;

	// --- Configuration ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	EVRChannelInputMode EyeInputMode = EVRChannelInputMode::AutoPreferLive;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	EVRChannelInputMode FaceInputMode = EVRChannelInputMode::AutoPreferLive;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	float MaxGazeYawDeg = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	float MaxGazePitchDeg = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	float MinValidConfidence = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	float MaxSampleAgeSec = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	float TrackingInterpSpeed = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	float FallbackDecaySpeed = 8.0f;

	/** Reference eye height (cm) of the MetaHuman archetype at scale 1.0 (head=143.4, eyes=~151.0 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	float AvatarReferenceEyeHeightCm = 151.0f;

	/** Neck bone height (cm) of the MetaHuman body mesh at scale 1.0 (neck_01 = 133.0 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	float AvatarReferenceNeckHeightCm = 133.0f;

	/** Hide the Ready Player Me glasses material slot so eye movement is completely unobstructed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	bool bHideGlassesMaterialSlot = true;

	/** Keep avatar root positioned beneath the HMD XY and matched vertically to HMD eye height (prevents arm stretching when seated). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	bool bAlignAvatarRootToHMD = true;

	/** Lock avatar vertical height so avatar eyes/shoulders stay 1:1 with actual HMD Z (works both standing and seated). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	bool bLockAvatarHeightToHMD = true;

	/** Yaw offset (deg) applied to the avatar mesh root to match UE +X forward (glTF imports often need -90). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	float AvatarRootYawOffsetDeg = -90.0f;

	/** Local horizontal offset (cm) shifting avatar torso slightly behind HMD eyes so neck aligns naturally. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	float AvatarTorsoBackOffsetCm = 8.0f;

	/** Enable built-in keyboard & Touch controller hotkeys for rapid testing/demoing without extra IMC edits. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	bool bEnableDebugHotkeys = true;

	/** Automatically locate Camera, MotionControllers, and AvatarMesh on the owning Pawn at BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	bool bAutoBindFromOwnerPawn = true;

	/** Hide the full-body avatar mesh from the first-person HMD camera (still rendered in Mirror & Spectator). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Config")
	bool bHideAvatarFromHMD = true;

	/** Optional HUD widget class spawned onto the desktop viewport on BeginPlay (defaults to UVRTrackingHUDWidget). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|UI")
	TSubclassOf<UVRTrackingHUDWidget> HUDWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|UI")
	bool bAutoSpawnDesktopHUD = true;

	// --- Simulated Inputs (Read/Write for UMG Sliders & Debug Keys) ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Simulated")
	FVRRawEyeSample SimulatedEyeInput;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Simulated")
	FVRRawFaceSample SimulatedFaceInput;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Simulated")
	bool bSimulatedSpeakingTest = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|Debug")
	bool bForceInvalidDataTest = false;

	// --- Live Read-Only Outputs ---

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|State")
	FVRResolvedEyeState ResolvedEye;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|State")
	FVRResolvedFaceState ResolvedFace;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|State")
	FVRCalibrationState Calibration;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|State")
	FVRBodyTrackingTargets BodyTargets;

	UPROPERTY(BlueprintReadOnly, Category = "VR Tracking|Spectator")
	bool bDesktopSpectatorActive = false;

private:
	void RefreshRuntimeInfo();
	void UpdateBodyAlignment(float DeltaTime);
	bool PollOpenXREyeTracker(FVRRawEyeSample& OutSample) const;
	void ResolveEyeChannel(float DeltaTime, double NowSec);
	void ResolveFaceChannel(float DeltaTime, double NowSec);
	void EvaluateSimulatedSpeakingSequence(double NowSec, FVRRawFaceSample& OutSample) const;
	void ApplyMorphTargetsToMesh() const;
	void UpdateMetaHumanControlRigs(float DeltaTime);
	void ProcessDebugHotkeys(float DeltaTime);
	void HideGlassesIfPresent() const;

	static bool IsFiniteEyeSample(const FVRRawEyeSample& Sample);
	static bool IsFiniteFaceSample(const FVRRawFaceSample& Sample);

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> AvatarMesh = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> FaceMesh = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UControlRigComponent> BodyControlRig = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UControlRigComponent> FaceControlRig = nullptr;

	FTransform InitialHeadCtrlRigSpace = FTransform::Identity;
	FTransform InitialHandLCtrlRigSpace = FTransform::Identity;
	FTransform InitialHandRCtrlRigSpace = FTransform::Identity;
	bool bCachedInitialRigControls = false;
	float SmoothedHandLAlpha = 0.0f;
	float SmoothedHandRAlpha = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> HMDComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> LeftHandComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> RightHandComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UTexture> CachedSpectatorTexture = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UVRTrackingHUDWidget> SpawnedHUDWidget = nullptr;

	FVRRawEyeSample ExternalLiveEyeSample;
	FVRRawFaceSample ExternalLiveFaceSample;
	float SmoothedBodyYawDeg = 0.0f;
	bool bBodyYawInitialized = false;
	int32 VRGazePresetIndex = 0;
	bool bAutoCircleGazeActive = false;
	bool bRightTriggerWasActive = false;
	bool bLeftTriggerWasActive = false;
};
