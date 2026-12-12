#include "VRTrackingHUDWidget.h"

#include "VRTrackingComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void UVRTrackingHUDWidget::SetTrackingComponent(UVRTrackingComponent* InTrackingComponent)
{
	CachedTracking = InTrackingComponent;
}

UVRTrackingComponent* UVRTrackingHUDWidget::GetTracking() const
{
	if (CachedTracking.IsValid())
	{
		return CachedTracking.Get();
	}

	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (Pawn)
	{
		CachedTracking = Pawn->FindComponentByClass<UVRTrackingComponent>();
	}
	return CachedTracking.Get();
}

TSharedRef<SWidget> UVRTrackingHUDWidget::BuildBadgeRow(
	const FString& ChannelLabel,
	TAttribute<FText> StatusText,
	TAttribute<FSlateColor> BadgeColor,
	TAttribute<FText> DetailText)
{
	const FSlateFontInfo BoldFont = FCoreStyle::GetDefaultFontStyle("Bold", 11);
	const FSlateFontInfo RegularFont = FCoreStyle::GetDefaultFontStyle("Regular", 10);

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 2.f, 8.f, 2.f)
		[
			SNew(SBox).WidthOverride(108.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(ChannelLabel))
				.Font(BoldFont)
				.ColorAndOpacity(FLinearColor::White)
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 2.f, 8.f, 2.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(BadgeColor)
			.Padding(FMargin(8.f, 2.f))
			[
				SNew(STextBlock)
				.Text(StatusText)
				.Font(BoldFont)
				.ColorAndOpacity(FLinearColor::Black)
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 2.f)
		[
			SNew(STextBlock)
			.Text(DetailText)
			.Font(RegularFont)
			.ColorAndOpacity(FLinearColor(0.85f, 0.88f, 0.92f, 1.0f))
		];
}

TSharedRef<SWidget> UVRTrackingHUDWidget::BuildSliderRow(
	const FString& Label,
	TAttribute<float> ValueAttr,
	TFunction<void(float)> OnChanged)
{
	const FSlateFontInfo RegularFont = FCoreStyle::GetDefaultFontStyle("Regular", 10);

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 2.f, 8.f, 2.f)
		[
			SNew(SBox).WidthOverride(120.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(RegularFont)
				.ColorAndOpacity(FLinearColor(0.9f, 0.9f, 0.9f, 1.f))
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 2.f)
		[
			SNew(SSlider)
			.Value(ValueAttr)
			.OnValueChanged_Lambda([OnChanged](float Val) { OnChanged(Val); })
		];
}

TSharedRef<SWidget> UVRTrackingHUDWidget::BuildActionButton(
	const FString& Label,
	TFunction<void()> OnClicked,
	TAttribute<FSlateColor> BgColor)
{
	const FSlateFontInfo BoldFont = FCoreStyle::GetDefaultFontStyle("Bold", 10);

	return SNew(SButton)
		.ButtonColorAndOpacity(BgColor)
		.ContentPadding(FMargin(8.f, 4.f))
		.OnClicked_Lambda([OnClicked]() -> FReply
		{
			OnClicked();
			return FReply::Handled();
		})
		[
			SNew(STextBlock)
			.Text(FText::FromString(Label))
			.Font(BoldFont)
			.ColorAndOpacity(FLinearColor::White)
		];
}

TSharedRef<SWidget> UVRTrackingHUDWidget::RebuildWidget()
{
	const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", 13);
	const FSlateFontInfo SectionFont = FCoreStyle::GetDefaultFontStyle("Bold", 11);
	const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle("Regular", 9);

	return SNew(SOverlay)
	+ SOverlay::Slot()
	.HAlign(bIsWorldSpacePanel ? HAlign_Fill : HAlign_Right)
	.VAlign(bIsWorldSpacePanel ? VAlign_Fill : VAlign_Top)
	.Padding(bIsWorldSpacePanel ? 0.f : 14.f)
	[
		SNew(SBox)
		.WidthOverride(500.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.04f, 0.06f, 0.10f, 0.92f))
			.Padding(FMargin(14.f, 12.f))
			[
				SNew(SVerticalBox)

				// Title & Runtime Info
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(PanelTitle))
					.Font(TitleFont)
					.ColorAndOpacity(FLinearColor(0.45f, 0.82f, 1.0f, 1.0f))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
				[
					SNew(STextBlock)
					.Font(SmallFont)
					.ColorAndOpacity(FLinearColor(0.75f, 0.80f, 0.86f, 1.0f))
					.Text_Lambda([this]() -> FText
					{
						if (const UVRTrackingComponent* T = GetTracking())
						{
							return FText::FromString(FString::Printf(
								TEXT("Runtime: %s | HMD: %s | Calibrated Height: %.0f cm (%.2fx)"),
								*T->Calibration.ActiveRuntimeName,
								*T->Calibration.ActiveHMDName,
								T->Calibration.MeasuredEyeHeightCm,
								T->Calibration.AppliedHeightScale));
						}
						return FText::FromString(TEXT("Waiting for VRTrackingComponent..."));
					})
				]

				// Per-Channel Status Badges
				+ SVerticalBox::Slot().AutoHeight()
				[
					BuildBadgeRow(
						TEXT("HEAD & HANDS"),
						TAttribute<FText>::CreateLambda([this]() -> FText
						{
							const UVRTrackingComponent* T = GetTracking();
							return FText::FromString(T ? UVRTrackingComponent::SourceToDisplayLabel(T->Calibration.BodyTrackingSource) : TEXT("UNAVAILABLE"));
						}),
						TAttribute<FSlateColor>::CreateLambda([this]() -> FSlateColor
						{
							const UVRTrackingComponent* T = GetTracking();
							return T ? UVRTrackingComponent::SourceToBadgeColor(T->Calibration.BodyTrackingSource) : FLinearColor::Red;
						}),
						TAttribute<FText>::CreateLambda([this]() -> FText
						{
							const UVRTrackingComponent* T = GetTracking();
							return FText::FromString((T && T->Calibration.bHasCalibrated) ? TEXT("Calibrated (OpenXR LocalFloor)") : TEXT("Uncalibrated — press [R] or Calibrate"));
						}))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					BuildBadgeRow(
						TEXT("EYE TRACKING"),
						TAttribute<FText>::CreateLambda([this]() -> FText
						{
							const UVRTrackingComponent* T = GetTracking();
							return FText::FromString(T ? UVRTrackingComponent::SourceToDisplayLabel(T->ResolvedEye.Source) : TEXT("UNAVAILABLE"));
						}),
						TAttribute<FSlateColor>::CreateLambda([this]() -> FSlateColor
						{
							const UVRTrackingComponent* T = GetTracking();
							return T ? UVRTrackingComponent::SourceToBadgeColor(T->ResolvedEye.Source) : FLinearColor::Red;
						}),
						TAttribute<FText>::CreateLambda([this]() -> FText
						{
							if (const UVRTrackingComponent* T = GetTracking())
							{
								return FText::FromString(FString::Printf(
									TEXT("%s | Yaw %.1f° Pitch %.1f° Blink %.2f/%.2f"),
									*UVRTrackingComponent::ValidityToDisplayLabel(T->ResolvedEye.Validity),
									T->ResolvedEye.GazeYawDeg,
									T->ResolvedEye.GazePitchDeg,
									T->ResolvedEye.BlinkLeft,
									T->ResolvedEye.BlinkRight));
							}
							return FText::GetEmpty();
						}))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
				[
					BuildBadgeRow(
						TEXT("FACE / MOUTH"),
						TAttribute<FText>::CreateLambda([this]() -> FText
						{
							const UVRTrackingComponent* T = GetTracking();
							return FText::FromString(T ? UVRTrackingComponent::SourceToDisplayLabel(T->ResolvedFace.Source) : TEXT("UNAVAILABLE"));
						}),
						TAttribute<FSlateColor>::CreateLambda([this]() -> FSlateColor
						{
							const UVRTrackingComponent* T = GetTracking();
							return T ? UVRTrackingComponent::SourceToBadgeColor(T->ResolvedFace.Source) : FLinearColor::Red;
						}),
						TAttribute<FText>::CreateLambda([this]() -> FText
						{
							if (const UVRTrackingComponent* T = GetTracking())
							{
								return FText::FromString(FString::Printf(
									TEXT("%s%s | Jaw %.2f Smile %.2f Pucker %.2f"),
									*UVRTrackingComponent::ValidityToDisplayLabel(T->ResolvedFace.Validity),
									T->ResolvedFace.bSpeakingTestActive ? TEXT(" [SIM SPEAK]") : TEXT(""),
									T->ResolvedFace.JawOpen,
									T->ResolvedFace.MouthSmile,
									T->ResolvedFace.MouthPucker));
							}
							return FText::GetEmpty();
						}))
				]

				// Quick Action Buttons
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 6.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)
					[
						BuildActionButton(TEXT("Calibrate / Recenter [R]"), [this]()
						{
							if (UVRTrackingComponent* T = GetTracking()) { T->CalibrateHeightAndRecenter(true); }
						}, FLinearColor(0.14f, 0.45f, 0.72f, 1.f))
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)
					[
						BuildActionButton(TEXT("Spectator Cam [M]"), [this]()
						{
							if (UVRTrackingComponent* T = GetTracking()) { T->ToggleDesktopSpectatorMode(); }
						})
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						BuildActionButton(TEXT("Force Invalid [F]"), [this]()
						{
							if (UVRTrackingComponent* T = GetTracking()) { T->SetForceInvalidDataTest(!T->bForceInvalidDataTest); }
						}, TAttribute<FSlateColor>::CreateLambda([this]() -> FSlateColor
						{
							const UVRTrackingComponent* T = GetTracking();
							return (T && T->bForceInvalidDataTest)
								? FLinearColor(0.80f, 0.16f, 0.16f, 1.f)
								: FLinearColor(0.32f, 0.20f, 0.20f, 1.f);
						}))
					]
				]

				// Eye Mode & Sliders (SIMULATED TEST INPUTS)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 2.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("EYE CONTROLS (SIMULATED TEST INPUTS)")))
						.Font(SectionFont)
						.ColorAndOpacity(FLinearColor(0.95f, 0.72f, 0.25f, 1.f))
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
					[
						BuildActionButton(TEXT("Auto"), [this]() { if (UVRTrackingComponent* T = GetTracking()) { T->SetEyeInputMode(EVRChannelInputMode::AutoPreferLive); } })
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
					[
						BuildActionButton(TEXT("Sim"), [this]() { if (UVRTrackingComponent* T = GetTracking()) { T->SetEyeInputMode(EVRChannelInputMode::ForceSimulated); } })
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						BuildActionButton(TEXT("Off"), [this]() { if (UVRTrackingComponent* T = GetTracking()) { T->SetEyeInputMode(EVRChannelInputMode::DisabledFallback); } })
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					BuildSliderRow(TEXT("Eye Gaze L / R"),
						TAttribute<float>::CreateLambda([this]() -> float
						{
							const UVRTrackingComponent* T = GetTracking();
							return T ? (T->SimulatedEyeInput.GazeYawDeg / FMath::Max(1.f, T->MaxGazeYawDeg) * 0.5f + 0.5f) : 0.5f;
						}),
						[this](float V)
						{
							if (UVRTrackingComponent* T = GetTracking())
							{
								T->SetEyeInputMode(EVRChannelInputMode::ForceSimulated);
								T->SimulatedEyeInput.GazeYawDeg = (V * 2.f - 1.f) * T->MaxGazeYawDeg;
							}
						})
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					BuildSliderRow(TEXT("Eye Gaze D / U"),
						TAttribute<float>::CreateLambda([this]() -> float
						{
							const UVRTrackingComponent* T = GetTracking();
							return T ? (T->SimulatedEyeInput.GazePitchDeg / FMath::Max(1.f, T->MaxGazePitchDeg) * 0.5f + 0.5f) : 0.5f;
						}),
						[this](float V)
						{
							if (UVRTrackingComponent* T = GetTracking())
							{
								T->SetEyeInputMode(EVRChannelInputMode::ForceSimulated);
								T->SimulatedEyeInput.GazePitchDeg = (V * 2.f - 1.f) * T->MaxGazePitchDeg;
							}
						})
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					BuildSliderRow(TEXT("Blink Left / Right"),
						TAttribute<float>::CreateLambda([this]() -> float
						{
							const UVRTrackingComponent* T = GetTracking();
							return T ? T->SimulatedEyeInput.BlinkLeft : 0.f;
						}),
						[this](float V)
						{
							if (UVRTrackingComponent* T = GetTracking())
							{
								T->SetEyeInputMode(EVRChannelInputMode::ForceSimulated);
								T->SimulatedEyeInput.BlinkLeft = V;
								T->SimulatedEyeInput.BlinkRight = V;
							}
						})
				]

				// Face / Mouth Mode & Sliders (SIMULATED TEST INPUTS)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 2.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("MOUTH / FACE (SIMULATED TEST INPUTS)")))
						.Font(SectionFont)
						.ColorAndOpacity(FLinearColor(0.95f, 0.72f, 0.25f, 1.f))
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
					[
						BuildActionButton(TEXT("Auto"), [this]() { if (UVRTrackingComponent* T = GetTracking()) { T->SetFaceInputMode(EVRChannelInputMode::AutoPreferLive); } })
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
					[
						BuildActionButton(TEXT("Sim"), [this]() { if (UVRTrackingComponent* T = GetTracking()) { T->SetFaceInputMode(EVRChannelInputMode::ForceSimulated); } })
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
					[
						BuildActionButton(TEXT("Speak [V]"), [this]()
						{
							if (UVRTrackingComponent* T = GetTracking()) { T->SetSimulatedSpeakingTest(!T->bSimulatedSpeakingTest); }
						}, TAttribute<FSlateColor>::CreateLambda([this]() -> FSlateColor
						{
							const UVRTrackingComponent* T = GetTracking();
							return (T && T->bSimulatedSpeakingTest)
								? FLinearColor(0.75f, 0.48f, 0.08f, 1.f)
								: FLinearColor(0.18f, 0.22f, 0.30f, 1.f);
						}))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						BuildActionButton(TEXT("Off"), [this]() { if (UVRTrackingComponent* T = GetTracking()) { T->SetFaceInputMode(EVRChannelInputMode::DisabledFallback); } })
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					BuildSliderRow(TEXT("Jaw Open"),
						TAttribute<float>::CreateLambda([this]() -> float { const UVRTrackingComponent* T = GetTracking(); return T ? T->SimulatedFaceInput.JawOpen : 0.f; }),
						[this](float V) { if (UVRTrackingComponent* T = GetTracking()) { T->bSimulatedSpeakingTest = false; T->SetFaceInputMode(EVRChannelInputMode::ForceSimulated); T->SimulatedFaceInput.JawOpen = V; } })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					BuildSliderRow(TEXT("Mouth Smile"),
						TAttribute<float>::CreateLambda([this]() -> float { const UVRTrackingComponent* T = GetTracking(); return T ? T->SimulatedFaceInput.MouthSmile : 0.f; }),
						[this](float V) { if (UVRTrackingComponent* T = GetTracking()) { T->bSimulatedSpeakingTest = false; T->SetFaceInputMode(EVRChannelInputMode::ForceSimulated); T->SimulatedFaceInput.MouthSmile = V; } })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					BuildSliderRow(TEXT("Mouth Pucker"),
						TAttribute<float>::CreateLambda([this]() -> float { const UVRTrackingComponent* T = GetTracking(); return T ? T->SimulatedFaceInput.MouthPucker : 0.f; }),
						[this](float V) { if (UVRTrackingComponent* T = GetTracking()) { T->bSimulatedSpeakingTest = false; T->SetFaceInputMode(EVRChannelInputMode::ForceSimulated); T->SimulatedFaceInput.MouthPucker = V; } })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					BuildSliderRow(TEXT("Mouth Funnel"),
						TAttribute<float>::CreateLambda([this]() -> float { const UVRTrackingComponent* T = GetTracking(); return T ? T->SimulatedFaceInput.MouthFunnel : 0.f; }),
						[this](float V) { if (UVRTrackingComponent* T = GetTracking()) { T->bSimulatedSpeakingTest = false; T->SetFaceInputMode(EVRChannelInputMode::ForceSimulated); T->SimulatedFaceInput.MouthFunnel = V; } })
				]

				// Hotkey Footer (VR Touch + Desktop Keys)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Font(SmallFont)
					.ColorAndOpacity(FLinearColor(0.72f, 0.80f, 0.90f, 1.f))
					.Text(FText::FromString(
						TEXT("VR Touch: [Grip/Trig/Thumb] Hand Gestures | [Right B] Calibrate | [Right A] Gaze Cycle | [Left Y] Speak | [Left X] Invalid\n")
						TEXT("PC Keys:  [R] Calibrate | [Arrows/B] Gaze/Blink | [J/K/L/V] Mouth | [1-6] Modes | [F] Invalid | [M] Spectator | [H] Hide UI")))
				]
			]
		]
	];
}
