#include "VRTrackingComponent.h"

#include "VRProfile.h"
#include "VRTrackingHUDWidget.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "ControlRigComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "EyeTrackerFunctionLibrary.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "IXRTrackingSystem.h"
#include "MotionControllerComponent.h"

UVRTrackingComponent::UVRTrackingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	HUDWidgetClass = UVRTrackingHUDWidget::StaticClass();
}

void UVRTrackingComponent::BeginPlay()
{
	Super::BeginPlay();

	Calibration.AvatarReferenceEyeHeightCm = AvatarReferenceEyeHeightCm;
	RefreshRuntimeInfo();

	// Configure floor-level tracking origin for standing PCVR embodiment.
	if (UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled())
	{
		UHeadMountedDisplayFunctionLibrary::SetTrackingOrigin(EHMDTrackingOrigin::LocalFloor);
	}

	if (bAutoBindFromOwnerPawn)
	{
		AutoBindFromOwnerPawn();
	}

	if (AvatarMesh)
	{
		AvatarMesh->SetOwnerNoSee(bHideAvatarFromHMD);
		AvatarMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		AvatarMesh->AddTickPrerequisiteComponent(this);
		HideGlassesIfPresent();
	}

	if (FaceMesh)
	{
		FaceMesh->SetOwnerNoSee(bHideAvatarFromHMD);
		FaceMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		FaceMesh->AddTickPrerequisiteComponent(this);
	}

	if (BodyControlRig && AvatarMesh)
	{
		BodyControlRig->AddMappedCompleteSkeletalMesh(AvatarMesh);
		BodyControlRig->AddTickPrerequisiteComponent(this);
	}

	if (FaceControlRig && FaceMesh)
	{
		FaceControlRig->AddMappedCompleteSkeletalMesh(FaceMesh);
		FaceControlRig->AddTickPrerequisiteComponent(this);
	}

	if (bAutoSpawnDesktopHUD && HUDWidgetClass)
	{
		if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		{
			SpawnedHUDWidget = CreateWidget<UVRTrackingHUDWidget>(PC, HUDWidgetClass);
			if (SpawnedHUDWidget)
			{
				SpawnedHUDWidget->SetTrackingComponent(this);
				SpawnedHUDWidget->AddToViewport(10);
				PC->bShowMouseCursor = true;
			}
		}
	}
}

void UVRTrackingComponent::AutoBindFromOwnerPawn()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	if (!HMDComponent)
	{
		HMDComponent = Owner->FindComponentByClass<UCameraComponent>();
	}

	if (!LeftHandComponent || !RightHandComponent)
	{
		TArray<UMotionControllerComponent*> Controllers;
		Owner->GetComponents<UMotionControllerComponent>(Controllers);
		for (UMotionControllerComponent* MC : Controllers)
		{
			if (!MC) { continue; }
			const FString SourceStr = MC->MotionSource.ToString();
			const FString NameStr = MC->GetName();

			const bool bIsLeft = SourceStr.StartsWith(TEXT("Left")) || NameStr.Contains(TEXT("Left"));
			const bool bIsRight = SourceStr.StartsWith(TEXT("Right")) || NameStr.Contains(TEXT("Right"));
			const bool bIsGrip = SourceStr.Equals(TEXT("Left")) || SourceStr.Equals(TEXT("Right"))
				|| SourceStr.Contains(TEXT("Grip")) || NameStr.Contains(TEXT("Grip"));

			if (bIsLeft && (!LeftHandComponent || bIsGrip))
			{
				LeftHandComponent = MC;
			}
			else if (bIsRight && (!RightHandComponent || bIsGrip))
			{
				RightHandComponent = MC;
			}
		}
	}

	if (!AvatarMesh || !FaceMesh)
	{
		TArray<USkeletalMeshComponent*> SkelMeshes;
		Owner->GetComponents<USkeletalMeshComponent>(SkelMeshes);
		for (USkeletalMeshComponent* SM : SkelMeshes)
		{
			if (!SM) { continue; }
			const FString NameStr = SM->GetName();
			if (!FaceMesh && NameStr.Contains(TEXT("Face")))
			{
				FaceMesh = SM;
			}
			else if (!AvatarMesh && (NameStr.Contains(TEXT("Avatar")) || NameStr.Contains(TEXT("Body"))))
			{
				AvatarMesh = SM;
			}
		}
	}

	if (!BodyControlRig || !FaceControlRig)
	{
		TArray<UControlRigComponent*> RigComps;
		Owner->GetComponents<UControlRigComponent>(RigComps);
		for (UControlRigComponent* RC : RigComps)
		{
			if (!RC) { continue; }
			const FString NameStr = RC->GetName();
			if (!FaceControlRig && NameStr.Contains(TEXT("Face")))
			{
				FaceControlRig = RC;
			}
			else if (!BodyControlRig)
			{
				BodyControlRig = RC;
			}
		}
	}

	// Hide BP_XRPawn's first-person floating robot hands from third-person/mirror cameras (still visible in 1st-person HMD).
	TArray<USkeletalMeshComponent*> AllPawnSkelMeshes;
	Owner->GetComponents<USkeletalMeshComponent>(AllPawnSkelMeshes);
	for (USkeletalMeshComponent* SM : AllPawnSkelMeshes)
	{
		if (SM && SM != AvatarMesh && SM != FaceMesh)
		{
			SM->SetOnlyOwnerSee(true);
		}
	}

	UE_LOG(LogVRProfile, Log, TEXT("AutoBindFromOwnerPawn: HMD=%s Left=%s Right=%s Body=%s Face=%s BodyCR=%s FaceCR=%s"),
		HMDComponent ? *HMDComponent->GetName() : TEXT("None"),
		LeftHandComponent ? *LeftHandComponent->GetName() : TEXT("None"),
		RightHandComponent ? *RightHandComponent->GetName() : TEXT("None"),
		AvatarMesh ? *AvatarMesh->GetName() : TEXT("None"),
		FaceMesh ? *FaceMesh->GetName() : TEXT("None"),
		BodyControlRig ? *BodyControlRig->GetName() : TEXT("None"),
		FaceControlRig ? *FaceControlRig->GetName() : TEXT("None"));
}

void UVRTrackingComponent::BindAvatarMesh(USkeletalMeshComponent* InAvatarMesh)
{
	AvatarMesh = InAvatarMesh;
	if (AvatarMesh)
	{
		AvatarMesh->AddTickPrerequisiteComponent(this);
		HideGlassesIfPresent();
	}
}

void UVRTrackingComponent::BindTrackingComponents(
	USceneComponent* InHMDComponent,
	USceneComponent* InLeftHandComponent,
	USceneComponent* InRightHandComponent)
{
	HMDComponent = InHMDComponent;
	LeftHandComponent = InLeftHandComponent;
	RightHandComponent = InRightHandComponent;
}

void UVRTrackingComponent::HideGlassesIfPresent() const
{
	if (!AvatarMesh || !bHideGlassesMaterialSlot)
	{
		return;
	}

	const TArray<FName> SlotNames = AvatarMesh->GetMaterialSlotNames();
	for (int32 SlotIdx = 0; SlotIdx < SlotNames.Num(); ++SlotIdx)
	{
		if (SlotNames[SlotIdx].ToString().Contains(TEXT("Glasses")))
		{
			AvatarMesh->ShowMaterialSection(SlotIdx, 0, false, 0);
		}
	}
}

void UVRTrackingComponent::RefreshRuntimeInfo()
{
	const bool bHMDEnabled = UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
	const bool bHMDConnected = UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayConnected();

	if (GEngine && GEngine->XRSystem.IsValid())
	{
		Calibration.ActiveRuntimeName = GEngine->XRSystem->GetSystemName().ToString();
		Calibration.RuntimeVersion = GEngine->XRSystem->GetVersionString();
	}
	else
	{
		Calibration.ActiveRuntimeName = TEXT("Desktop Preview (No XR Runtime)");
		Calibration.RuntimeVersion = TEXT("N/A");
	}

	const FName DeviceName = UHeadMountedDisplayFunctionLibrary::GetHMDDeviceName();
	Calibration.ActiveHMDName = DeviceName.IsNone() ? TEXT("No HMD Active") : DeviceName.ToString();

	Calibration.BodyTrackingSource = (bHMDEnabled && bHMDConnected)
		? EVRTrackingSource::Live
		: EVRTrackingSource::Simulated;

	Calibration.bEyeHardwareDetected = UEyeTrackerFunctionLibrary::IsEyeTrackerConnected();

	// ponytail: MetaXR FaceTracking2 (XR_FB_face_tracking2) is not linked on Quest 2 PCVR;
	// becomes true automatically if an external Quest Pro provider pushes a live sample.
	const double NowSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Calibration.bFaceHardwareDetected = ExternalLiveFaceSample.bHasSample
		&& (NowSec - ExternalLiveFaceSample.TimestampSec) <= MaxSampleAgeSec;
}

void UVRTrackingComponent::CalibrateHeightAndRecenter(bool bRecenterYawAndXY)
{
	Calibration.AvatarReferenceEyeHeightCm = FMath::Max(100.0f, AvatarReferenceEyeHeightCm);

	if (UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled())
	{
		FRotator HmdRot = FRotator::ZeroRotator;
		FVector HmdPos = FVector::ZeroVector;
		UHeadMountedDisplayFunctionLibrary::GetOrientationAndPosition(HmdRot, HmdPos);

		// Prefer LocalFloor HMD Z when standing (>110 cm); when seated or EyeLevel origin, keep 1:1 scale so arms aren't shrunk.
		float RawHeight = HmdPos.Z;
		if (RawHeight <= 40.0f && HMDComponent)
		{
			RawHeight = HMDComponent->GetRelativeLocation().Z;
		}
		const float MeasuredHeight = (RawHeight > 110.0f) ? RawHeight : Calibration.AvatarReferenceEyeHeightCm;
		Calibration.MeasuredEyeHeightCm = (RawHeight > 40.0f) ? RawHeight : Calibration.AvatarReferenceEyeHeightCm;
		Calibration.AppliedHeightScale = FMath::Clamp(
			MeasuredHeight / Calibration.AvatarReferenceEyeHeightCm,
			0.82f,
			1.22f);

		if (bRecenterYawAndXY)
		{
			UHeadMountedDisplayFunctionLibrary::ResetOrientationAndPosition(0.0f, EOrientPositionSelector::OrientationAndPosition);
		}
	}
	else
	{
		// Desktop preview fallback so calibration can still be tested without a headset.
		Calibration.MeasuredEyeHeightCm = Calibration.AvatarReferenceEyeHeightCm;
		Calibration.AppliedHeightScale = 1.0f;
	}

	Calibration.bHasCalibrated = true;

	if (AvatarMesh)
	{
		AvatarMesh->SetWorldScale3D(FVector(Calibration.AppliedHeightScale));
	}

	UE_LOG(LogVRProfile, Log, TEXT("VR Calibrated: MeasuredEyeHeight=%.1f cm, Scale=%.3f, Runtime=%s"),
		Calibration.MeasuredEyeHeightCm,
		Calibration.AppliedHeightScale,
		*Calibration.ActiveRuntimeName);
}

void UVRTrackingComponent::SetDesktopSpectatorTexture(UTexture* SpectatorTexture, bool bEnableSpectatorView)
{
	CachedSpectatorTexture = SpectatorTexture;
	bDesktopSpectatorActive = bEnableSpectatorView && (CachedSpectatorTexture != nullptr);

	if (!UHeadMountedDisplayFunctionLibrary::IsSpectatorScreenModeControllable())
	{
		return;
	}

	if (bDesktopSpectatorActive)
	{
		UHeadMountedDisplayFunctionLibrary::SetSpectatorScreenTexture(CachedSpectatorTexture);
		UHeadMountedDisplayFunctionLibrary::SetSpectatorScreenMode(ESpectatorScreenMode::Texture);
	}
	else
	{
		UHeadMountedDisplayFunctionLibrary::SetSpectatorScreenMode(ESpectatorScreenMode::SingleEyeCroppedToFill);
	}
}

void UVRTrackingComponent::ToggleDesktopSpectatorMode()
{
	SetDesktopSpectatorTexture(CachedSpectatorTexture, !bDesktopSpectatorActive);
}

void UVRTrackingComponent::SetEyeInputMode(EVRChannelInputMode NewMode)
{
	EyeInputMode = NewMode;
}

void UVRTrackingComponent::SetFaceInputMode(EVRChannelInputMode NewMode)
{
	FaceInputMode = NewMode;
}

void UVRTrackingComponent::SetSimulatedEyeInput(float YawDeg, float PitchDeg, float BlinkLeft, float BlinkRight)
{
	SimulatedEyeInput.GazeYawDeg = YawDeg;
	SimulatedEyeInput.GazePitchDeg = PitchDeg;
	SimulatedEyeInput.BlinkLeft = BlinkLeft;
	SimulatedEyeInput.BlinkRight = BlinkRight;
	SimulatedEyeInput.Confidence = 1.0f;
	SimulatedEyeInput.bHasSample = true;
	SimulatedEyeInput.TimestampSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

void UVRTrackingComponent::SetSimulatedFaceInput(float JawOpen, float Smile, float Pucker, float Funnel, float Frown, float BrowRaise)
{
	SimulatedFaceInput.JawOpen = JawOpen;
	SimulatedFaceInput.MouthSmile = Smile;
	SimulatedFaceInput.MouthPucker = Pucker;
	SimulatedFaceInput.MouthFunnel = Funnel;
	SimulatedFaceInput.MouthFrown = Frown;
	SimulatedFaceInput.BrowRaise = BrowRaise;
	SimulatedFaceInput.Confidence = 1.0f;
	SimulatedFaceInput.bHasSample = true;
	SimulatedFaceInput.TimestampSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

void UVRTrackingComponent::SetSimulatedSpeakingTest(bool bEnabled)
{
	bSimulatedSpeakingTest = bEnabled;
	if (bEnabled && FaceInputMode == EVRChannelInputMode::AutoPreferLive && !Calibration.bFaceHardwareDetected)
	{
		FaceInputMode = EVRChannelInputMode::ForceSimulated;
	}
}

void UVRTrackingComponent::SetForceInvalidDataTest(bool bEnabled)
{
	bForceInvalidDataTest = bEnabled;
}

void UVRTrackingComponent::SubmitExternalLiveEyeSample(const FVRRawEyeSample& InSample)
{
	ExternalLiveEyeSample = InSample;
	ExternalLiveEyeSample.bHasSample = true;
	if (ExternalLiveEyeSample.TimestampSec <= 0.0 && GetWorld())
	{
		ExternalLiveEyeSample.TimestampSec = GetWorld()->GetTimeSeconds();
	}
}

void UVRTrackingComponent::SubmitExternalLiveFaceSample(const FVRRawFaceSample& InSample)
{
	ExternalLiveFaceSample = InSample;
	ExternalLiveFaceSample.bHasSample = true;
	if (ExternalLiveFaceSample.TimestampSec <= 0.0 && GetWorld())
	{
		ExternalLiveFaceSample.TimestampSec = GetWorld()->GetTimeSeconds();
	}
}

void UVRTrackingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const double NowSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	RefreshRuntimeInfo();

	if (bEnableDebugHotkeys)
	{
		ProcessDebugHotkeys(DeltaTime);
	}

	UpdateBodyAlignment(DeltaTime);
	ResolveEyeChannel(DeltaTime, NowSec);
	ResolveFaceChannel(DeltaTime, NowSec);
	UpdateMetaHumanControlRigs(DeltaTime);
	ApplyMorphTargetsToMesh();
}

void UVRTrackingComponent::UpdateBodyAlignment(float DeltaTime)
{
	if (HMDComponent)
	{
		BodyTargets.HeadWorldTransform = HMDComponent->GetComponentTransform();
		BodyTargets.bHasHeadTransform = true;
	}

	auto IsHandActivelyTracked = [](const USceneComponent* Comp) -> bool
	{
		if (!Comp) { return false; }
		if (const UMotionControllerComponent* MC = Cast<UMotionControllerComponent>(Comp))
		{
			return MC->IsTracked();
		}
		return true;
	};

	BodyTargets.bHasLeftHandTransform = IsHandActivelyTracked(LeftHandComponent);
	BodyTargets.bHasRightHandTransform = IsHandActivelyTracked(RightHandComponent);
	BodyTargets.bHasHandTransforms = BodyTargets.bHasLeftHandTransform || BodyTargets.bHasRightHandTransform;

	if (BodyTargets.bHasLeftHandTransform)
	{
		FTransform LeftGrip = LeftHandComponent->GetComponentTransform();
		// Shift 6 cm back from palm grip center to anatomical wrist joint so avatar palm overlays real palm.
		LeftGrip.AddToTranslation(-LeftGrip.GetRotation().GetAxisX() * 6.0f);
		BodyTargets.LeftHandWorldTransform = LeftGrip;
	}
	if (BodyTargets.bHasRightHandTransform)
	{
		FTransform RightGrip = RightHandComponent->GetComponentTransform();
		RightGrip.AddToTranslation(-RightGrip.GetRotation().GetAxisX() * 6.0f);
		BodyTargets.RightHandWorldTransform = RightGrip;
	}

	if (!AvatarMesh || !HMDComponent || !bAlignAvatarRootToHMD)
	{
		return;
	}

	const FVector HmdWorldLoc = HMDComponent->GetComponentLocation();
	const FRotator HmdWorldRot = HMDComponent->GetComponentRotation();
	const FQuat HmdWorldQuat = HMDComponent->GetComponentQuat();
	const AActor* OwnerActor = GetOwner();
	const float FloorZ = OwnerActor ? OwnerActor->GetActorLocation().Z : 0.0f;

	if (!bBodyYawInitialized)
	{
		SmoothedBodyYawDeg = HmdWorldRot.Yaw;
		bBodyYawInitialized = true;
	}
	else
	{
		// Keep torso within +-35 deg of HMD yaw so neck never over-twists or snaps.
		const float YawDelta = FMath::FindDeltaAngleDegrees(SmoothedBodyYawDeg, HmdWorldRot.Yaw);
		if (FMath::Abs(YawDelta) > 35.0f)
		{
			const float Excess = YawDelta - FMath::Sign(YawDelta) * 35.0f;
			SmoothedBodyYawDeg = FMath::UnwindDegrees(SmoothedBodyYawDeg + Excess);
		}
		else if (FMath::Abs(YawDelta) > 12.0f)
		{
			SmoothedBodyYawDeg = FMath::FixedTurn(SmoothedBodyYawDeg, HmdWorldRot.Yaw, DeltaTime * 140.0f);
		}
	}

	// Estimate anatomical C7 neck pivot from HMD eye pose (~12 cm down, ~7 cm back in head space)
	// so nodding or tilting your head doesn't slide the entire body sideways/forward!
	const FVector EstNeckWorld = HmdWorldLoc - HmdWorldQuat.GetUpVector() * 12.0f - HmdWorldQuat.GetForwardVector() * 7.0f;

	// SKM_Body neck_01 is at Z = 133.0 cm at scale 1.0 (configurable via AvatarReferenceNeckHeightCm).
	const float ScaledNeckHeight = AvatarReferenceNeckHeightCm * Calibration.AppliedHeightScale;
	const bool bHmdActivelyElevated = (HmdWorldLoc.Z - FloorZ) > 40.0f;
	const float TargetRootZ = (bLockAvatarHeightToHMD && bHmdActivelyElevated)
		? (EstNeckWorld.Z - ScaledNeckHeight)
		: FloorZ;

	const FVector TargetRootLoc(EstNeckWorld.X, EstNeckWorld.Y, TargetRootZ);
	const FRotator TargetRootRot(0.0f, SmoothedBodyYawDeg + AvatarRootYawOffsetDeg, 0.0f);

	AvatarMesh->SetWorldLocationAndRotation(TargetRootLoc, TargetRootRot);
}

bool UVRTrackingComponent::PollOpenXREyeTracker(FVRRawEyeSample& OutSample) const
{
	if (!UEyeTrackerFunctionLibrary::IsEyeTrackerConnected())
	{
		return false;
	}

	FEyeTrackerGazeData GazeData;
	if (!UEyeTrackerFunctionLibrary::GetGazeData(GazeData))
	{
		return false;
	}

	if (GazeData.GazeDirection.IsNearlyZero())
	{
		return false;
	}

	// Convert world gaze ray into HMD-local frame so eye gaze stays strictly separate from head rotation.
	FVector LocalDir = GazeData.GazeDirection.GetSafeNormal();
	if (HMDComponent)
	{
		LocalDir = HMDComponent->GetComponentTransform().InverseTransformVectorNoScale(LocalDir).GetSafeNormal();
	}

	const FRotator LocalGazeRot = LocalDir.Rotation();
	OutSample.GazeYawDeg = FMath::UnwindDegrees(LocalGazeRot.Yaw);
	OutSample.GazePitchDeg = FMath::UnwindDegrees(LocalGazeRot.Pitch);
	OutSample.BlinkLeft = GazeData.bIsLeftEyeBlink ? 1.0f : 0.0f;
	OutSample.BlinkRight = GazeData.bIsRightEyeBlink ? 1.0f : 0.0f;
	OutSample.Confidence = GazeData.ConfidenceValue;
	OutSample.TimestampSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	OutSample.bHasSample = true;
	return true;
}

bool UVRTrackingComponent::IsFiniteEyeSample(const FVRRawEyeSample& Sample)
{
	return FMath::IsFinite(Sample.GazeYawDeg)
		&& FMath::IsFinite(Sample.GazePitchDeg)
		&& FMath::IsFinite(Sample.BlinkLeft)
		&& FMath::IsFinite(Sample.BlinkRight)
		&& FMath::IsFinite(Sample.Confidence);
}

bool UVRTrackingComponent::IsFiniteFaceSample(const FVRRawFaceSample& Sample)
{
	return FMath::IsFinite(Sample.JawOpen)
		&& FMath::IsFinite(Sample.MouthSmile)
		&& FMath::IsFinite(Sample.MouthPucker)
		&& FMath::IsFinite(Sample.MouthFunnel)
		&& FMath::IsFinite(Sample.MouthFrown)
		&& FMath::IsFinite(Sample.BrowRaise)
		&& FMath::IsFinite(Sample.VisemeAA)
		&& FMath::IsFinite(Sample.VisemeOH)
		&& FMath::IsFinite(Sample.VisemeOU)
		&& FMath::IsFinite(Sample.VisemeEE)
		&& FMath::IsFinite(Sample.Confidence);
}

void UVRTrackingComponent::ResolveEyeChannel(float DeltaTime, double NowSec)
{
	FVRRawEyeSample Candidate;
	EVRTrackingSource CandidateSource = EVRTrackingSource::Unavailable;

	if (EyeInputMode == EVRChannelInputMode::DisabledFallback)
	{
		ResolvedEye.Source = EVRTrackingSource::Unavailable;
		ResolvedEye.Validity = EVRChannelValidity::DisabledFallback;
		ResolvedEye.bIsNeutralFallback = true;
	}
	else
	{
		if (EyeInputMode == EVRChannelInputMode::AutoPreferLive)
		{
			if (ExternalLiveEyeSample.bHasSample)
			{
				Candidate = ExternalLiveEyeSample;
				CandidateSource = EVRTrackingSource::Live;
			}
			else if (PollOpenXREyeTracker(Candidate))
			{
				CandidateSource = EVRTrackingSource::Live;
			}
		}
		else if (EyeInputMode == EVRChannelInputMode::ForceSimulated)
		{
			Candidate = SimulatedEyeInput;
			Candidate.bHasSample = true;
			Candidate.TimestampSec = NowSec;
			CandidateSource = EVRTrackingSource::Simulated;
		}

		// Optional fault injection for live fallback verification during assessment demo.
		if (bForceInvalidDataTest)
		{
			Candidate.GazeYawDeg = NAN;
			Candidate.Confidence = 0.0f;
			Candidate.bHasSample = true;
		}

		const bool bHasSource = (CandidateSource != EVRTrackingSource::Unavailable) && Candidate.bHasSample;
		const bool bIsStale = bHasSource && ((NowSec - Candidate.TimestampSec) > MaxSampleAgeSec);
		const bool bIsValid = bHasSource && !bIsStale && IsFiniteEyeSample(Candidate) && (Candidate.Confidence >= MinValidConfidence);

		if (bIsValid)
		{
			const float ClampedYaw = FMath::Clamp(Candidate.GazeYawDeg, -MaxGazeYawDeg, MaxGazeYawDeg);
			const float ClampedPitch = FMath::Clamp(Candidate.GazePitchDeg, -MaxGazePitchDeg, MaxGazePitchDeg);
			const float ClampedBlinkL = FMath::Clamp(Candidate.BlinkLeft, 0.0f, 1.0f);
			const float ClampedBlinkR = FMath::Clamp(Candidate.BlinkRight, 0.0f, 1.0f);

			ResolvedEye.Source = CandidateSource;
			ResolvedEye.Validity = EVRChannelValidity::Valid;
			ResolvedEye.bIsNeutralFallback = false;
			ResolvedEye.GazeYawDeg = FMath::FInterpTo(ResolvedEye.GazeYawDeg, ClampedYaw, DeltaTime, TrackingInterpSpeed);
			ResolvedEye.GazePitchDeg = FMath::FInterpTo(ResolvedEye.GazePitchDeg, ClampedPitch, DeltaTime, TrackingInterpSpeed);
			ResolvedEye.BlinkLeft = FMath::FInterpTo(ResolvedEye.BlinkLeft, ClampedBlinkL, DeltaTime, TrackingInterpSpeed);
			ResolvedEye.BlinkRight = FMath::FInterpTo(ResolvedEye.BlinkRight, ClampedBlinkR, DeltaTime, TrackingInterpSpeed);
			return;
		}

		ResolvedEye.Source = EVRTrackingSource::Unavailable;
		ResolvedEye.Validity = bIsStale
			? EVRChannelValidity::StaleFallback
			: (bForceInvalidDataTest ? EVRChannelValidity::InvalidFallback : EVRChannelValidity::DisabledFallback);
		ResolvedEye.bIsNeutralFallback = true;
	}

	// Smooth neutral fallback decay (centered gaze, open eyelids).
	ResolvedEye.GazeYawDeg = FMath::FInterpTo(ResolvedEye.GazeYawDeg, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedEye.GazePitchDeg = FMath::FInterpTo(ResolvedEye.GazePitchDeg, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedEye.BlinkLeft = FMath::FInterpTo(ResolvedEye.BlinkLeft, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedEye.BlinkRight = FMath::FInterpTo(ResolvedEye.BlinkRight, 0.0f, DeltaTime, FallbackDecaySpeed);
}

void UVRTrackingComponent::EvaluateSimulatedSpeakingSequence(double NowSec, FVRRawFaceSample& OutSample) const
{
	// Deterministic 5-syllable test cadence ("Ah - Oh - Oo - Ee - Mmm") strictly marked SIMULATED.
	const float T = static_cast<float>(FMath::Fmod(NowSec * 2.2, 5.0));
	const int32 Phase = FMath::FloorToInt(T);
	const float Local = FMath::Sin(FMath::Frac(T) * PI); // Smooth 0 -> 1 -> 0 envelope per syllable.

	OutSample = FVRRawFaceSample();
	OutSample.Confidence = 1.0f;
	OutSample.TimestampSec = NowSec;
	OutSample.bHasSample = true;

	switch (Phase)
	{
	case 0: // "Ah"
		OutSample.JawOpen = 0.72f * Local;
		OutSample.VisemeAA = 0.85f * Local;
		OutSample.BrowRaise = 0.25f * Local;
		break;
	case 1: // "Oh"
		OutSample.JawOpen = 0.55f * Local;
		OutSample.MouthFunnel = 0.75f * Local;
		OutSample.VisemeOH = 0.85f * Local;
		break;
	case 2: // "Oo"
		OutSample.JawOpen = 0.25f * Local;
		OutSample.MouthPucker = 0.85f * Local;
		OutSample.VisemeOU = 0.90f * Local;
		break;
	case 3: // "Ee"
		OutSample.JawOpen = 0.35f * Local;
		OutSample.MouthSmile = 0.70f * Local;
		OutSample.VisemeEE = 0.85f * Local;
		break;
	default: // Pause / soft smile
		OutSample.JawOpen = 0.05f * Local;
		OutSample.MouthSmile = 0.20f * Local;
		break;
	}
}

void UVRTrackingComponent::ResolveFaceChannel(float DeltaTime, double NowSec)
{
	FVRRawFaceSample Candidate;
	EVRTrackingSource CandidateSource = EVRTrackingSource::Unavailable;

	if (FaceInputMode == EVRChannelInputMode::DisabledFallback)
	{
		ResolvedFace.Source = EVRTrackingSource::Unavailable;
		ResolvedFace.Validity = EVRChannelValidity::DisabledFallback;
		ResolvedFace.bSpeakingTestActive = false;
		ResolvedFace.bIsNeutralFallback = true;
	}
	else
	{
		if (FaceInputMode == EVRChannelInputMode::AutoPreferLive)
		{
			if (ExternalLiveFaceSample.bHasSample)
			{
				Candidate = ExternalLiveFaceSample;
				CandidateSource = EVRTrackingSource::Live;
			}
		}
		else if (FaceInputMode == EVRChannelInputMode::ForceSimulated)
		{
			if (bSimulatedSpeakingTest)
			{
				EvaluateSimulatedSpeakingSequence(NowSec, Candidate);
			}
			else
			{
				Candidate = SimulatedFaceInput;
				Candidate.bHasSample = true;
				Candidate.TimestampSec = NowSec;
			}
			CandidateSource = EVRTrackingSource::Simulated;
		}

		if (bForceInvalidDataTest)
		{
			Candidate.JawOpen = NAN;
			Candidate.Confidence = 0.0f;
			Candidate.bHasSample = true;
		}

		const bool bHasSource = (CandidateSource != EVRTrackingSource::Unavailable) && Candidate.bHasSample;
		const bool bIsStale = bHasSource && ((NowSec - Candidate.TimestampSec) > MaxSampleAgeSec);
		const bool bIsValid = bHasSource && !bIsStale && IsFiniteFaceSample(Candidate) && (Candidate.Confidence >= MinValidConfidence);

		if (bIsValid)
		{
			ResolvedFace.Source = CandidateSource;
			ResolvedFace.Validity = EVRChannelValidity::Valid;
			ResolvedFace.bSpeakingTestActive = (CandidateSource == EVRTrackingSource::Simulated) && bSimulatedSpeakingTest;
			ResolvedFace.bIsNeutralFallback = false;

			ResolvedFace.JawOpen = FMath::FInterpTo(ResolvedFace.JawOpen, FMath::Clamp(Candidate.JawOpen, 0.0f, 1.0f), DeltaTime, TrackingInterpSpeed);
			ResolvedFace.MouthSmile = FMath::FInterpTo(ResolvedFace.MouthSmile, FMath::Clamp(Candidate.MouthSmile, 0.0f, 1.0f), DeltaTime, TrackingInterpSpeed);
			ResolvedFace.MouthPucker = FMath::FInterpTo(ResolvedFace.MouthPucker, FMath::Clamp(Candidate.MouthPucker, 0.0f, 1.0f), DeltaTime, TrackingInterpSpeed);
			ResolvedFace.MouthFunnel = FMath::FInterpTo(ResolvedFace.MouthFunnel, FMath::Clamp(Candidate.MouthFunnel, 0.0f, 1.0f), DeltaTime, TrackingInterpSpeed);
			ResolvedFace.MouthFrown = FMath::FInterpTo(ResolvedFace.MouthFrown, FMath::Clamp(Candidate.MouthFrown, 0.0f, 1.0f), DeltaTime, TrackingInterpSpeed);
			ResolvedFace.BrowRaise = FMath::FInterpTo(ResolvedFace.BrowRaise, FMath::Clamp(Candidate.BrowRaise, 0.0f, 1.0f), DeltaTime, TrackingInterpSpeed);
			ResolvedFace.VisemeAA = FMath::FInterpTo(ResolvedFace.VisemeAA, FMath::Clamp(Candidate.VisemeAA, 0.0f, 1.0f), DeltaTime, TrackingInterpSpeed);
			ResolvedFace.VisemeOH = FMath::FInterpTo(ResolvedFace.VisemeOH, FMath::Clamp(Candidate.VisemeOH, 0.0f, 1.0f), DeltaTime, TrackingInterpSpeed);
			ResolvedFace.VisemeOU = FMath::FInterpTo(ResolvedFace.VisemeOU, FMath::Clamp(Candidate.VisemeOU, 0.0f, 1.0f), DeltaTime, TrackingInterpSpeed);
			ResolvedFace.VisemeEE = FMath::FInterpTo(ResolvedFace.VisemeEE, FMath::Clamp(Candidate.VisemeEE, 0.0f, 1.0f), DeltaTime, TrackingInterpSpeed);
			return;
		}

		ResolvedFace.Source = EVRTrackingSource::Unavailable;
		ResolvedFace.Validity = bIsStale
			? EVRChannelValidity::StaleFallback
			: (bForceInvalidDataTest ? EVRChannelValidity::InvalidFallback : EVRChannelValidity::DisabledFallback);
		ResolvedFace.bSpeakingTestActive = false;
		ResolvedFace.bIsNeutralFallback = true;
	}

	// Smooth neutral fallback decay (closed relaxed mouth, neutral brows).
	ResolvedFace.JawOpen = FMath::FInterpTo(ResolvedFace.JawOpen, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedFace.MouthSmile = FMath::FInterpTo(ResolvedFace.MouthSmile, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedFace.MouthPucker = FMath::FInterpTo(ResolvedFace.MouthPucker, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedFace.MouthFunnel = FMath::FInterpTo(ResolvedFace.MouthFunnel, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedFace.MouthFrown = FMath::FInterpTo(ResolvedFace.MouthFrown, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedFace.BrowRaise = FMath::FInterpTo(ResolvedFace.BrowRaise, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedFace.VisemeAA = FMath::FInterpTo(ResolvedFace.VisemeAA, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedFace.VisemeOH = FMath::FInterpTo(ResolvedFace.VisemeOH, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedFace.VisemeOU = FMath::FInterpTo(ResolvedFace.VisemeOU, 0.0f, DeltaTime, FallbackDecaySpeed);
	ResolvedFace.VisemeEE = FMath::FInterpTo(ResolvedFace.VisemeEE, 0.0f, DeltaTime, FallbackDecaySpeed);
}

void UVRTrackingComponent::UpdateMetaHumanControlRigs(float DeltaTime)
{
	// 1. Drive MetaHuman Body FullBodyIK (Head tilt + Left/Right Hands + Touch Finger Gestures)
	if (BodyControlRig && AvatarMesh)
	{
		if (!bCachedInitialRigControls)
		{
			InitialHeadCtrlRigSpace = BodyControlRig->GetControlTransform(TEXT("Head_Ctrl"), EControlRigComponentSpace::RigSpace);
			InitialHandLCtrlRigSpace = BodyControlRig->GetControlTransform(TEXT("HandL_Ctrl"), EControlRigComponentSpace::RigSpace);
			InitialHandRCtrlRigSpace = BodyControlRig->GetControlTransform(TEXT("HandR_Ctrl"), EControlRigComponentSpace::RigSpace);
			bCachedInitialRigControls = true;
		}

		const FTransform CompWorld = AvatarMesh->GetComponentTransform();
		const FQuat MeshForwardToCS = FRotator(0.0f, 90.0f, 0.0f).Quaternion();
		const FQuat BodyForwardWorldQuat = CompWorld.GetRotation() * MeshForwardToCS;

		if (BodyTargets.bHasHeadTransform)
		{
			const FQuat RawDeltaWorld = BodyTargets.HeadWorldTransform.GetRotation() * BodyForwardWorldQuat.Inverse();
			FRotator RelRot = RawDeltaWorld.Rotator();
			RelRot.Yaw = FMath::Clamp(FMath::UnwindDegrees(RelRot.Yaw), -60.0f, 60.0f);
			RelRot.Pitch = FMath::Clamp(FMath::UnwindDegrees(RelRot.Pitch), -50.0f, 50.0f);
			RelRot.Roll = FMath::Clamp(FMath::UnwindDegrees(RelRot.Roll), -38.0f, 38.0f);

			const FQuat HeadDeltaCS = (MeshForwardToCS * RelRot.Quaternion() * MeshForwardToCS.Inverse()).GetNormalized();
			const FQuat TargetHeadRotCS = (HeadDeltaCS * InitialHeadCtrlRigSpace.GetRotation()).GetNormalized();

			BodyControlRig->SetControlTransform(
				TEXT("Head_Ctrl"),
				FTransform(TargetHeadRotCS, InitialHeadCtrlRigSpace.GetLocation()),
				EControlRigComponentSpace::RigSpace);
		}

		SmoothedHandLAlpha = FMath::FInterpTo(SmoothedHandLAlpha, BodyTargets.bHasLeftHandTransform ? 1.0f : 0.0f, DeltaTime, 14.0f);
		SmoothedHandRAlpha = FMath::FInterpTo(SmoothedHandRAlpha, BodyTargets.bHasRightHandTransform ? 1.0f : 0.0f, DeltaTime, 14.0f);
		BodyControlRig->SetControlFloat(TEXT("HandL_Alpha"), SmoothedHandLAlpha);
		BodyControlRig->SetControlFloat(TEXT("HandR_Alpha"), SmoothedHandRAlpha);

		const FQuat CompWorldInv = CompWorld.GetRotation().Inverse();

		// Reference finger/thumb directions from SKM_Body rest pose (pure constants, zero CSPose mutation).
		static const FQuat RefHandLBasis = FRotationMatrix::MakeFromXZ(
			FVector(2.9f, 6.7f, -3.6f).GetSafeNormal(),
			FVector(-0.9f, 3.1f, -0.8f).GetSafeNormal()).ToQuat();
		static const FQuat RefHandRBasis = FRotationMatrix::MakeFromXZ(
			FVector(-2.9f, 6.7f, -3.6f).GetSafeNormal(),
			FVector(0.9f, 3.1f, -0.8f).GetSafeNormal()).ToQuat();

		if (BodyTargets.bHasLeftHandTransform)
		{
			const FVector PosCS = CompWorld.InverseTransformPosition(BodyTargets.LeftHandWorldTransform.GetLocation());
			const FQuat CtrlCS = (CompWorldInv * BodyTargets.LeftHandWorldTransform.GetRotation()).GetNormalized();
			const FQuat TargetBasis = FRotationMatrix::MakeFromXZ(CtrlCS.GetAxisX(), CtrlCS.GetAxisZ()).ToQuat();
			const FQuat HandRotCS = ((TargetBasis * RefHandLBasis.Inverse()) * InitialHandLCtrlRigSpace.GetRotation()).GetNormalized();
			BodyControlRig->SetControlTransform(TEXT("HandL_Ctrl"), FTransform(HandRotCS, PosCS), EControlRigComponentSpace::RigSpace);
		}

		if (BodyTargets.bHasRightHandTransform)
		{
			const FVector PosCS = CompWorld.InverseTransformPosition(BodyTargets.RightHandWorldTransform.GetLocation());
			const FQuat CtrlCS = (CompWorldInv * BodyTargets.RightHandWorldTransform.GetRotation()).GetNormalized();
			const FQuat TargetBasis = FRotationMatrix::MakeFromXZ(CtrlCS.GetAxisX(), CtrlCS.GetAxisZ()).ToQuat();
			const FQuat HandRotCS = ((TargetBasis * RefHandRBasis.Inverse()) * InitialHandRCtrlRigSpace.GetRotation()).GetNormalized();
			BodyControlRig->SetControlTransform(TEXT("HandR_Ctrl"), FTransform(HandRotCS, PosCS), EControlRigComponentSpace::RigSpace);
		}

		// Live Meta Quest Touch Hand Gestures (Open, Point, Fist/Grab, Thumbs-Up)
		if (const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		{
			const float LGrip = FMath::Clamp(PC->GetInputAnalogKeyState(EKeys::OculusTouch_Left_Grip_Axis), 0.0f, 1.0f);
			const float LTrig = FMath::Clamp(PC->GetInputAnalogKeyState(EKeys::OculusTouch_Left_Trigger_Axis), 0.0f, 1.0f);
			const float LThumb = PC->IsInputKeyDown(EKeys::OculusTouch_Left_Thumbstick_Touch) ? 0.65f : 0.0f;

			const float RGrip = FMath::Clamp(PC->GetInputAnalogKeyState(EKeys::OculusTouch_Right_Grip_Axis), 0.0f, 1.0f);
			const float RTrig = FMath::Clamp(PC->GetInputAnalogKeyState(EKeys::OculusTouch_Right_Trigger_Axis), 0.0f, 1.0f);
			const float RThumb = PC->IsInputKeyDown(EKeys::OculusTouch_Right_Thumbstick_Touch) ? 0.65f : 0.0f;

			BodyControlRig->SetControlFloat(TEXT("LeftGrasp"), LGrip);
			BodyControlRig->SetControlFloat(TEXT("LeftIndexCurl"), LTrig);
			BodyControlRig->SetControlFloat(TEXT("LeftThumbCurl"), LThumb);

			BodyControlRig->SetControlFloat(TEXT("RightGrasp"), RGrip);
			BodyControlRig->SetControlFloat(TEXT("RightIndexCurl"), RTrig);
			BodyControlRig->SetControlFloat(TEXT("RightThumbCurl"), RThumb);
		}
	}

	// 2. Drive MetaHuman RigLogic Face (Eye Gaze L/R/U/D, Blink, Jaw, Smile, Pucker, Funnel, Brow)
	if (FaceControlRig)
	{
		const float YawNorm = FMath::Clamp(ResolvedEye.GazeYawDeg / FMath::Max(1.0f, MaxGazeYawDeg), -1.0f, 1.0f);
		const float PitchNorm = FMath::Clamp(ResolvedEye.GazePitchDeg / FMath::Max(1.0f, MaxGazePitchDeg), -1.0f, 1.0f);

		FaceControlRig->SetControlVector2D(TEXT("CTRL_C_eye"), FVector2D(YawNorm, PitchNorm));
		FaceControlRig->SetControlFloat(TEXT("CTRL_L_eye_blink"), ResolvedEye.BlinkLeft);
		FaceControlRig->SetControlFloat(TEXT("CTRL_R_eye_blink"), ResolvedEye.BlinkRight);

		FaceControlRig->SetControlVector2D(TEXT("CTRL_C_jaw"), FVector2D(0.0f, ResolvedFace.JawOpen));
		FaceControlRig->SetControlFloat(TEXT("CTRL_L_mouth_cornerPull"), ResolvedFace.MouthSmile);
		FaceControlRig->SetControlFloat(TEXT("CTRL_R_mouth_cornerPull"), ResolvedFace.MouthSmile);
		FaceControlRig->SetControlFloat(TEXT("CTRL_L_mouth_purseU"), ResolvedFace.MouthPucker);
		FaceControlRig->SetControlFloat(TEXT("CTRL_R_mouth_purseU"), ResolvedFace.MouthPucker);
		FaceControlRig->SetControlFloat(TEXT("CTRL_L_mouth_purseD"), ResolvedFace.MouthPucker);
		FaceControlRig->SetControlFloat(TEXT("CTRL_R_mouth_purseD"), ResolvedFace.MouthPucker);
		FaceControlRig->SetControlFloat(TEXT("CTRL_L_mouth_funnelU"), ResolvedFace.MouthFunnel);
		FaceControlRig->SetControlFloat(TEXT("CTRL_R_mouth_funnelU"), ResolvedFace.MouthFunnel);
		FaceControlRig->SetControlFloat(TEXT("CTRL_L_mouth_funnelD"), ResolvedFace.MouthFunnel);
		FaceControlRig->SetControlFloat(TEXT("CTRL_R_mouth_funnelD"), ResolvedFace.MouthFunnel);
		FaceControlRig->SetControlFloat(TEXT("CTRL_L_mouth_cornerDepress"), ResolvedFace.MouthFrown);
		FaceControlRig->SetControlFloat(TEXT("CTRL_R_mouth_cornerDepress"), ResolvedFace.MouthFrown);
		FaceControlRig->SetControlFloat(TEXT("CTRL_L_brow_raiseIn"), ResolvedFace.BrowRaise);
		FaceControlRig->SetControlFloat(TEXT("CTRL_R_brow_raiseIn"), ResolvedFace.BrowRaise);
		FaceControlRig->SetControlFloat(TEXT("CTRL_L_brow_raiseOut"), ResolvedFace.BrowRaise * 0.75f);
		FaceControlRig->SetControlFloat(TEXT("CTRL_R_brow_raiseOut"), ResolvedFace.BrowRaise * 0.75f);
	}
}

void UVRTrackingComponent::ApplyMorphTargetsToMesh() const
{
	if (!AvatarMesh)
	{
		return;
	}

	// Normalized eye gaze ratios [-1..1] for ARKit eyelid & eye-look morph targets.
	const float YawNorm = FMath::Clamp(ResolvedEye.GazeYawDeg / FMath::Max(1.0f, MaxGazeYawDeg), -1.0f, 1.0f);
	const float PitchNorm = FMath::Clamp(ResolvedEye.GazePitchDeg / FMath::Max(1.0f, MaxGazePitchDeg), -1.0f, 1.0f);

	const float LookRight = FMath::Max(0.0f, YawNorm);
	const float LookLeft = FMath::Max(0.0f, -YawNorm);
	const float LookUp = FMath::Max(0.0f, PitchNorm);
	const float LookDown = FMath::Max(0.0f, -PitchNorm);

	// Eye look & eyelid morphs (match Ready Player Me / ARKit naming on brunette.glb).
	AvatarMesh->SetMorphTarget(TEXT("eyeLookOutLeft"), LookLeft);
	AvatarMesh->SetMorphTarget(TEXT("eyeLookInRight"), LookLeft);
	AvatarMesh->SetMorphTarget(TEXT("eyeLookInLeft"), LookRight);
	AvatarMesh->SetMorphTarget(TEXT("eyeLookOutRight"), LookRight);
	AvatarMesh->SetMorphTarget(TEXT("eyeLookUpLeft"), LookUp);
	AvatarMesh->SetMorphTarget(TEXT("eyeLookUpRight"), LookUp);
	AvatarMesh->SetMorphTarget(TEXT("eyeLookDownLeft"), LookDown);
	AvatarMesh->SetMorphTarget(TEXT("eyeLookDownRight"), LookDown);
	AvatarMesh->SetMorphTarget(TEXT("eyesLookUp"), LookUp);
	AvatarMesh->SetMorphTarget(TEXT("eyesLookDown"), LookDown);

	AvatarMesh->SetMorphTarget(TEXT("eyeBlinkLeft"), ResolvedEye.BlinkLeft);
	AvatarMesh->SetMorphTarget(TEXT("eyeBlinkRight"), ResolvedEye.BlinkRight);
	AvatarMesh->SetMorphTarget(TEXT("eyeWideLeft"), LookUp * 0.35f);
	AvatarMesh->SetMorphTarget(TEXT("eyeWideRight"), LookUp * 0.35f);

	// Mouth & facial expression morphs (ARKit + Oculus Visemes).
	AvatarMesh->SetMorphTarget(TEXT("jawOpen"), ResolvedFace.JawOpen);
	AvatarMesh->SetMorphTarget(TEXT("mouthOpen"), ResolvedFace.JawOpen * 0.5f);
	AvatarMesh->SetMorphTarget(TEXT("mouthSmileLeft"), ResolvedFace.MouthSmile);
	AvatarMesh->SetMorphTarget(TEXT("mouthSmileRight"), ResolvedFace.MouthSmile);
	AvatarMesh->SetMorphTarget(TEXT("mouthPucker"), ResolvedFace.MouthPucker);
	AvatarMesh->SetMorphTarget(TEXT("mouthFunnel"), ResolvedFace.MouthFunnel);
	AvatarMesh->SetMorphTarget(TEXT("mouthFrownLeft"), ResolvedFace.MouthFrown);
	AvatarMesh->SetMorphTarget(TEXT("mouthFrownRight"), ResolvedFace.MouthFrown);
	AvatarMesh->SetMorphTarget(TEXT("browInnerUp"), ResolvedFace.BrowRaise);
	AvatarMesh->SetMorphTarget(TEXT("browOuterUpLeft"), ResolvedFace.BrowRaise * 0.75f);
	AvatarMesh->SetMorphTarget(TEXT("browOuterUpRight"), ResolvedFace.BrowRaise * 0.75f);

	AvatarMesh->SetMorphTarget(TEXT("viseme_aa"), ResolvedFace.VisemeAA);
	AvatarMesh->SetMorphTarget(TEXT("viseme_O"), ResolvedFace.VisemeOH);
	AvatarMesh->SetMorphTarget(TEXT("viseme_U"), ResolvedFace.VisemeOU);
	AvatarMesh->SetMorphTarget(TEXT("viseme_E"), ResolvedFace.VisemeEE);
}

void UVRTrackingComponent::ProcessDebugHotkeys(float DeltaTime)
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}

	// Recenter & height calibration (Keyboard R or Quest Touch Right B / Right Thumbstick click)
	if (PC->WasInputKeyJustPressed(EKeys::R) ||
		PC->WasInputKeyJustPressed(EKeys::OculusTouch_Right_B_Click) ||
		PC->WasInputKeyJustPressed(EKeys::OculusTouch_Right_Thumbstick_Click))
	{
		CalibrateHeightAndRecenter(true);
	}

	// Eye mode shortcuts: 1 = Auto, 2 = Simulated, 3 = Disabled Fallback
	if (PC->WasInputKeyJustPressed(EKeys::One))   { SetEyeInputMode(EVRChannelInputMode::AutoPreferLive); }
	if (PC->WasInputKeyJustPressed(EKeys::Two))   { SetEyeInputMode(EVRChannelInputMode::ForceSimulated); }
	if (PC->WasInputKeyJustPressed(EKeys::Three)) { SetEyeInputMode(EVRChannelInputMode::DisabledFallback); }

	// Face mode shortcuts: 4 = Auto, 5 = Simulated, 6 = Disabled Fallback
	if (PC->WasInputKeyJustPressed(EKeys::Four))  { SetFaceInputMode(EVRChannelInputMode::AutoPreferLive); }
	if (PC->WasInputKeyJustPressed(EKeys::Five))  { SetFaceInputMode(EVRChannelInputMode::ForceSimulated); }
	if (PC->WasInputKeyJustPressed(EKeys::Six))   { SetFaceInputMode(EVRChannelInputMode::DisabledFallback); }

	// Fallback fault-injection toggle (F or Left X) & simulated speaking sequence toggle (V or Left Y) & spectator screen toggle (M)
	if (PC->WasInputKeyJustPressed(EKeys::F) || PC->WasInputKeyJustPressed(EKeys::OculusTouch_Left_X_Click))
	{
		SetForceInvalidDataTest(!bForceInvalidDataTest);
	}
	if (PC->WasInputKeyJustPressed(EKeys::V) || PC->WasInputKeyJustPressed(EKeys::OculusTouch_Left_Y_Click))
	{
		SetSimulatedSpeakingTest(!bSimulatedSpeakingTest);
	}
	if (PC->WasInputKeyJustPressed(EKeys::M))
	{
		ToggleDesktopSpectatorMode();
	}
	if (PC->WasInputKeyJustPressed(EKeys::H) && SpawnedHUDWidget)
	{
		const bool bNowVisible = !SpawnedHUDWidget->IsVisible();
		SpawnedHUDWidget->SetVisibility(bNowVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	// VR Touch Right 'A' button cycles Eye Gaze presets hands-free (no Snap-Turn conflict on Right Stick!):
	// 1: Left, 2: Right, 3: Up, 4: Down, 5: Smooth Circular Gaze, 0: Center
	if (PC->WasInputKeyJustPressed(EKeys::OculusTouch_Right_A_Click))
	{
		VRGazePresetIndex = (VRGazePresetIndex + 1) % 6;
		bAutoCircleGazeActive = false;
		switch (VRGazePresetIndex)
		{
		case 1: SimulatedEyeInput.GazeYawDeg = -MaxGazeYawDeg * 0.85f; SimulatedEyeInput.GazePitchDeg = 0.0f; break;
		case 2: SimulatedEyeInput.GazeYawDeg = +MaxGazeYawDeg * 0.85f; SimulatedEyeInput.GazePitchDeg = 0.0f; break;
		case 3: SimulatedEyeInput.GazeYawDeg = 0.0f; SimulatedEyeInput.GazePitchDeg = +MaxGazePitchDeg * 0.85f; break;
		case 4: SimulatedEyeInput.GazeYawDeg = 0.0f; SimulatedEyeInput.GazePitchDeg = -MaxGazePitchDeg * 0.85f; break;
		case 5: bAutoCircleGazeActive = true; break;
		default: SimulatedEyeInput.GazeYawDeg = 0.0f; SimulatedEyeInput.GazePitchDeg = 0.0f; break;
		}
		if (!Calibration.bEyeHardwareDetected)
		{
			EyeInputMode = EVRChannelInputMode::ForceSimulated;
		}
	}

	if (bAutoCircleGazeActive)
	{
		const double T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		SimulatedEyeInput.GazeYawDeg = FMath::Cos(static_cast<float>(T * 2.0)) * (MaxGazeYawDeg * 0.80f);
		SimulatedEyeInput.GazePitchDeg = FMath::Sin(static_cast<float>(T * 2.0)) * (MaxGazePitchDeg * 0.80f);
	}

	// Arrow keys steer simulated eye gaze (auto-switches Eye to Simulated if pressed while unavailable).
	const float GazeStep = 70.0f * DeltaTime;
	bool bSteeredEye = false;
	if (PC->IsInputKeyDown(EKeys::Left))  { bAutoCircleGazeActive = false; SimulatedEyeInput.GazeYawDeg = FMath::Clamp(SimulatedEyeInput.GazeYawDeg - GazeStep, -MaxGazeYawDeg, MaxGazeYawDeg); bSteeredEye = true; }
	if (PC->IsInputKeyDown(EKeys::Right)) { bAutoCircleGazeActive = false; SimulatedEyeInput.GazeYawDeg = FMath::Clamp(SimulatedEyeInput.GazeYawDeg + GazeStep, -MaxGazeYawDeg, MaxGazeYawDeg); bSteeredEye = true; }
	if (PC->IsInputKeyDown(EKeys::Up))    { bAutoCircleGazeActive = false; SimulatedEyeInput.GazePitchDeg = FMath::Clamp(SimulatedEyeInput.GazePitchDeg + GazeStep, -MaxGazePitchDeg, MaxGazePitchDeg); bSteeredEye = true; }
	if (PC->IsInputKeyDown(EKeys::Down))  { bAutoCircleGazeActive = false; SimulatedEyeInput.GazePitchDeg = FMath::Clamp(SimulatedEyeInput.GazePitchDeg - GazeStep, -MaxGazePitchDeg, MaxGazePitchDeg); bSteeredEye = true; }
	if (PC->WasInputKeyJustPressed(EKeys::Zero))
	{
		bAutoCircleGazeActive = false;
		SimulatedEyeInput.GazeYawDeg = 0.0f;
		SimulatedEyeInput.GazePitchDeg = 0.0f;
		bSteeredEye = true;
	}

	// B key = Hold to blink (Touch Triggers now drive live Finger Index Curl gestures on the MetaHuman!)
	const bool bBlinkHeld = PC->IsInputKeyDown(EKeys::B);
	if (bBlinkHeld || PC->WasInputKeyJustReleased(EKeys::B))
	{
		SimulatedEyeInput.BlinkLeft = bBlinkHeld ? 1.0f : 0.0f;
		SimulatedEyeInput.BlinkRight = bBlinkHeld ? 1.0f : 0.0f;
		bSteeredEye = true;
	}

	if (bSteeredEye && EyeInputMode == EVRChannelInputMode::AutoPreferLive && !Calibration.bEyeHardwareDetected)
	{
		EyeInputMode = EVRChannelInputMode::ForceSimulated;
	}

	// J / K / L = Hold to open jaw / smile / pucker (auto-switches Face to Simulated)
	const bool bJawHeld = PC->IsInputKeyDown(EKeys::J);
	const bool bSmileHeld = PC->IsInputKeyDown(EKeys::K);
	const bool bPuckerHeld = PC->IsInputKeyDown(EKeys::L);
	if (bJawHeld || bSmileHeld || bPuckerHeld ||
		PC->WasInputKeyJustReleased(EKeys::J) ||
		PC->WasInputKeyJustReleased(EKeys::K) ||
		PC->WasInputKeyJustReleased(EKeys::L))
	{
		bSimulatedSpeakingTest = false;
		SimulatedFaceInput.JawOpen = bJawHeld ? 0.85f : 0.0f;
		SimulatedFaceInput.MouthSmile = bSmileHeld ? 0.90f : 0.0f;
		SimulatedFaceInput.MouthPucker = bPuckerHeld ? 0.90f : 0.0f;
		if (FaceInputMode == EVRChannelInputMode::AutoPreferLive && !Calibration.bFaceHardwareDetected)
		{
			FaceInputMode = EVRChannelInputMode::ForceSimulated;
		}
	}
}

FString UVRTrackingComponent::SourceToDisplayLabel(EVRTrackingSource Source)
{
	switch (Source)
	{
	case EVRTrackingSource::Live:        return TEXT("LIVE");
	case EVRTrackingSource::Simulated:   return TEXT("SIMULATED");
	default:                             return TEXT("UNAVAILABLE");
	}
}

FLinearColor UVRTrackingComponent::SourceToBadgeColor(EVRTrackingSource Source)
{
	switch (Source)
	{
	case EVRTrackingSource::Live:        return FLinearColor(0.10f, 0.78f, 0.28f, 1.0f); // Green
	case EVRTrackingSource::Simulated:   return FLinearColor(0.95f, 0.65f, 0.08f, 1.0f); // Amber
	default:                             return FLinearColor(0.85f, 0.22f, 0.22f, 1.0f); // Red
	}
}

FString UVRTrackingComponent::ValidityToDisplayLabel(EVRChannelValidity Validity)
{
	switch (Validity)
	{
	case EVRChannelValidity::Valid:            return TEXT("VALID");
	case EVRChannelValidity::InvalidFallback:  return TEXT("INVALID -> NEUTRAL");
	case EVRChannelValidity::StaleFallback:    return TEXT("STALE -> NEUTRAL");
	default:                                   return TEXT("DISABLED -> NEUTRAL");
	}
}

FString UVRTrackingComponent::BuildStatusSummaryText() const
{
	return FString::Printf(
		TEXT("Runtime: %s | HMD: %s\n")
		TEXT("HEAD & HANDS: [%s] | Height: %.0f cm (Scale %.2fx)%s\n")
		TEXT("EYES (Gaze/Blink): [%s] (%s) | Yaw %.1f° Pitch %.1f° Blink L/R %.2f/%.2f\n")
		TEXT("FACE (Mouth/Lips): [%s] (%s)%s | Jaw %.2f Smile %.2f Pucker %.2f\n")
		TEXT("Hotkeys: [R] Calibrate | [Arrows/B] Eye Sim | [J/K/L/V] Mouth Sim | [1-6] Modes | [F] Invalid Fallback | [M] Spectator"),
		*Calibration.ActiveRuntimeName,
		*Calibration.ActiveHMDName,
		*SourceToDisplayLabel(Calibration.BodyTrackingSource),
		Calibration.MeasuredEyeHeightCm,
		Calibration.AppliedHeightScale,
		Calibration.bHasCalibrated ? TEXT(" [CALIBRATED]") : TEXT(" [UNSET]"),
		*SourceToDisplayLabel(ResolvedEye.Source),
		*ValidityToDisplayLabel(ResolvedEye.Validity),
		ResolvedEye.GazeYawDeg,
		ResolvedEye.GazePitchDeg,
		ResolvedEye.BlinkLeft,
		ResolvedEye.BlinkRight,
		*SourceToDisplayLabel(ResolvedFace.Source),
		*ValidityToDisplayLabel(ResolvedFace.Validity),
		ResolvedFace.bSpeakingTestActive ? TEXT(" [SIM SPEAK SEQ]") : TEXT(""),
		ResolvedFace.JawOpen,
		ResolvedFace.MouthSmile,
		ResolvedFace.MouthPucker
	);
}
